// EchoLRC 三端本地日志组件实现（桌面写文件；Android 经 sink 转发到 Java）
#include "echolrc/log.hpp"

#include "echolrc/echolrc.h"

#include <algorithm>
#include <chrono>
#include <cctype>
#include <cstdio>
#include <cstdlib>
#include <ctime>
#include <filesystem>
#include <fstream>
#include <mutex>
#include <sstream>
#include <vector>

#ifdef _WIN32
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <shlobj.h>
#else
#include <unistd.h>
#endif

namespace echolrc {
namespace fs = std::filesystem;

namespace {

std::string lowerCopy(std::string text) {
    std::transform(text.begin(), text.end(), text.begin(),
                   [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
    return text;
}

std::string localDate(std::time_t value) {
    std::tm tm{};
#ifdef _WIN32
    localtime_s(&tm, &value);
#else
    localtime_r(&value, &tm);
#endif
    char buffer[32];
    std::strftime(buffer, sizeof(buffer), "%Y-%m-%d", &tm);
    return buffer;
}

std::string timestamp() {
    const auto now = std::chrono::system_clock::now();
    const auto ms = std::chrono::duration_cast<std::chrono::milliseconds>(now.time_since_epoch()) % 1000;
    const std::time_t value = std::chrono::system_clock::to_time_t(now);
    std::tm tm{};
#ifdef _WIN32
    localtime_s(&tm, &value);
#else
    localtime_r(&value, &tm);
#endif
    char buffer[48];
    std::strftime(buffer, sizeof(buffer), "%Y-%m-%d %H:%M:%S", &tm);
    char result[64];
    std::snprintf(result, sizeof(result), "%s.%03d", buffer, static_cast<int>(ms.count()));
    return result;
}

long long processId() {
#ifdef _WIN32
    return static_cast<long long>(GetCurrentProcessId());
#else
    return static_cast<long long>(getpid());
#endif
}

// 识别本组件生成的文件：echolrc-YYYYMMDD.log（不碰用户其它文件）
bool isManagedLogName(const std::string &name) {
    if (name.size() != 20 || name.rfind("echolrc-", 0) != 0 || name.substr(16) != ".log") return false;
    for (std::size_t i = 8; i < 16; ++i) {
        if (!std::isdigit(static_cast<unsigned char>(name[i]))) return false;
    }
    return true;
}

std::vector<std::string> splitLines(const std::string &text) {
    std::string normalized = text;
    normalized.erase(std::remove(normalized.begin(), normalized.end(), '\r'), normalized.end());
    while (!normalized.empty() && normalized.back() == '\n') normalized.pop_back();
    std::vector<std::string> lines;
    std::size_t begin = 0;
    while (begin <= normalized.size()) {
        std::size_t end = normalized.find('\n', begin);
        if (end == std::string::npos) end = normalized.size();
        lines.push_back(normalized.substr(begin, end - begin));
        if (end == normalized.size()) break;
        begin = end + 1;
    }
    return lines;
}

}  // namespace

const char *logLevelName(LogLevel level) {
    switch (level) {
        case LogLevel::Debug: return "DEBUG";
        case LogLevel::Info: return "INFO";
        case LogLevel::Warn: return "WARN";
        case LogLevel::Error: return "ERROR";
    }
    return "INFO";
}

bool parseLogLevel(const std::string &text, LogLevel *level) {
    const std::string value = lowerCopy(text);
    LogLevel parsed;
    if (value == "debug" || value == "d") parsed = LogLevel::Debug;
    else if (value == "info" || value == "i") parsed = LogLevel::Info;
    else if (value == "warn" || value == "warning" || value == "w") parsed = LogLevel::Warn;
    else if (value == "error" || value == "err" || value == "e") parsed = LogLevel::Error;
    else return false;
    if (level) *level = parsed;
    return true;
}

std::string defaultLogDirectory() {
#ifdef __ANDROID__
    return {};
#else
    if (const char *overrideDir = std::getenv("ECHOLRC_LOG_DIR"); overrideDir && *overrideDir) {
        return fs::u8path(overrideDir).u8string();
    }
#ifdef _WIN32
    fs::path desktop;
    PWSTR knownPath = nullptr;
    if (SUCCEEDED(SHGetKnownFolderPath(FOLDERID_Desktop, 0, nullptr, &knownPath)) && knownPath) {
        desktop = fs::path(knownPath);
        CoTaskMemFree(knownPath);
    } else if (const char *profile = std::getenv("USERPROFILE"); profile && *profile) {
        desktop = fs::u8path(profile) / "Desktop";
    }
    if (desktop.empty()) desktop = fs::current_path();
    return (desktop / "EchoLRC-Logs").u8string();
#else
    const char *homeEnv = std::getenv("HOME");
    fs::path homePath = (homeEnv && *homeEnv) ? fs::u8path(homeEnv) : fs::current_path();
    fs::path desktop;
    const char *xdgConfig = std::getenv("XDG_CONFIG_HOME");
    fs::path configDir = (xdgConfig && *xdgConfig) ? fs::u8path(xdgConfig) : homePath / ".config";
    std::ifstream dirs(configDir / "user-dirs.dirs");
    std::string line;
    while (std::getline(dirs, line)) {
        if (line.rfind("XDG_DESKTOP_DIR=", 0) != 0) continue;
        std::string value = line.substr(16);
        if (value.size() >= 2 && value.front() == '"' && value.back() == '"') value = value.substr(1, value.size() - 2);
        if (value.rfind("$HOME", 0) == 0) value = homePath.u8string() + value.substr(5);
        if (!value.empty()) desktop = fs::u8path(value);
        break;
    }
    std::error_code ec;
    if (desktop.empty() || !fs::is_directory(desktop, ec)) {
        fs::path candidate = homePath / "Desktop";
        desktop = fs::is_directory(candidate, ec) ? candidate : homePath;
    }
    return (desktop / "EchoLRC-Logs").u8string();
#endif
#endif
}

namespace {

// 当前进程可执行文件所在目录（为空表示无法确定）
std::string executableDirectory() {
#ifdef _WIN32
    std::vector<wchar_t> buffer(32768);
    DWORD n = GetModuleFileNameW(nullptr, buffer.data(), static_cast<DWORD>(buffer.size()));
    if (n == 0 || n >= buffer.size()) return {};
    return fs::path(std::wstring(buffer.data(), n)).parent_path().u8string();
#elif defined(__linux__)
    std::error_code ec;
    fs::path exe = fs::read_symlink("/proc/self/exe", ec);
    if (ec) return {};
    return exe.parent_path().u8string();
#else
    return {};
#endif
}

}  // namespace

std::string openDefaultLog(const std::string &channel) {
    Logger &logger = Logger::instance();
    const char *levelEnv = std::getenv("ECHOLRC_LOG_LEVEL");
    LogLevel level = LogLevel::Info;
    if (levelEnv && *levelEnv && parseLogLevel(levelEnv, &level)) logger.setLevel(level);

#ifdef __ANDROID__
    // Android 统一由 Java 层 AppLog 通过 MediaStore 写入 Download/EchoLRC-Logs，C++ 侧不直接写文件
    return {};
#else
    std::vector<std::string> candidates;
    const std::string preferred = defaultLogDirectory();
    if (!preferred.empty()) candidates.push_back(preferred);
    const char *overrideDir = std::getenv("ECHOLRC_LOG_DIR");
    const bool explicitDir = overrideDir && *overrideDir;
    if (!explicitDir) {
        const std::string exeDir = executableDirectory();
        if (!exeDir.empty()) candidates.push_back((fs::u8path(exeDir) / "EchoLRC-Logs").u8string());
        std::error_code ec;
        const fs::path tmp = fs::temp_directory_path(ec);
        if (!ec) candidates.push_back((tmp / "EchoLRC-Logs").u8string());
    }
    if (candidates.empty()) {
        // 没有可用候选（例如 Android）：保留上一次错误
        return {};
    }
    for (const auto &dir : candidates) {
        if (logger.open(dir, channel)) return logger.filePath();
    }
    return {};
#endif
}

struct Logger::Impl {
    mutable std::mutex mutex;
    LogLevel level = LogLevel::Info;
    std::string directory;
    std::string channel = "desktop";
    std::string filePath;
    std::string lastError;
    std::string currentDate;
    std::ofstream stream;
    Sink sink;
    static constexpr int kKeepFiles = 14;

    void prune() {
        std::error_code ec;
        fs::path dir(fs::u8path(directory));
        if (directory.empty()) return;
        std::vector<std::string> names;
        for (const auto &entry : fs::directory_iterator(dir, fs::directory_options::skip_permission_denied, ec)) {
            if (ec) break;
            if (!entry.is_regular_file(ec)) continue;
            const std::string name = entry.path().filename().u8string();
            if (isManagedLogName(name)) names.push_back(name);
        }
        if (names.size() <= static_cast<std::size_t>(kKeepFiles)) return;
        std::sort(names.begin(), names.end());
        const std::size_t removeCount = names.size() - static_cast<std::size_t>(kKeepFiles);
        for (std::size_t i = 0; i < removeCount; ++i) {
            std::error_code ignore;
            fs::remove(dir / fs::u8path(names[i]), ignore);
        }
    }

    bool openForDate(const std::string &date) {
        stream.close();
        currentDate.clear();
        filePath.clear();
        std::error_code ec;
        fs::path dir(fs::u8path(directory));
        fs::create_directories(dir, ec);
        if (!fs::is_directory(dir, ec)) {
            lastError = "无法创建日志目录: " + directory + (ec ? "（" + ec.message() + "）" : std::string());
            return false;
        }
        fs::path path = dir / fs::u8path("echolrc-" + date + ".log");
        bool existed = fs::exists(path, ec) && fs::file_size(path, ec) > 0;
        stream.open(path, std::ios::binary | std::ios::out | std::ios::app);
        if (!stream.is_open()) {
            lastError = "无法打开日志文件: " + path.u8string();
            return false;
        }
        currentDate = date;
        filePath = path.u8string();
        lastError.clear();
        if (!existed) {
            stream << "# EchoLRC " << kVersion << " log | channel=" << channel << " | pid=" << processId()
                   << " | file=" << filePath << "\n";
            stream.flush();
        }
        return true;
    }
};

Logger::Logger() : impl_(new Impl()) {}
Logger::~Logger() { close(); }
Logger &Logger::instance() {
    static Logger logger;
    return logger;
}

bool Logger::open(const std::string &directory, const std::string &channel) {
    auto &d = *impl_;
    std::lock_guard<std::mutex> lock(d.mutex);
    d.stream.close();
    d.filePath.clear();
    d.lastError.clear();
    d.currentDate.clear();
    d.directory = directory;
    d.channel = channel.empty() ? "desktop" : channel;
    if (directory.empty()) {
        d.lastError = "日志目录为空";
        return false;
    }
    bool ok = d.openForDate(localDate(std::time(nullptr)));
    if (ok) d.prune();
    return ok;
}

void Logger::close() {
    auto &d = *impl_;
    std::lock_guard<std::mutex> lock(d.mutex);
    if (d.stream.is_open()) {
        d.stream.flush();
        d.stream.close();
    }
    d.filePath.clear();
    d.currentDate.clear();
}

bool Logger::isOpen() const {
    auto &d = *impl_;
    std::lock_guard<std::mutex> lock(d.mutex);
    return d.stream.is_open();
}

std::string Logger::filePath() const {
    auto &d = *impl_;
    std::lock_guard<std::mutex> lock(d.mutex);
    return d.filePath;
}

std::string Logger::directory() const {
    auto &d = *impl_;
    std::lock_guard<std::mutex> lock(d.mutex);
    return d.directory;
}

std::string Logger::lastError() const {
    auto &d = *impl_;
    std::lock_guard<std::mutex> lock(d.mutex);
    return d.lastError;
}

void Logger::setLevel(LogLevel level) {
    auto &d = *impl_;
    std::lock_guard<std::mutex> lock(d.mutex);
    d.level = level;
}

LogLevel Logger::level() const {
    auto &d = *impl_;
    std::lock_guard<std::mutex> lock(d.mutex);
    return d.level;
}

bool Logger::isEnabled(LogLevel level) const {
    auto &d = *impl_;
    std::lock_guard<std::mutex> lock(d.mutex);
    if (level < d.level) return false;
    return d.stream.is_open() || static_cast<bool>(d.sink);
}

void Logger::setSink(Sink sink) {
    auto &d = *impl_;
    std::lock_guard<std::mutex> lock(d.mutex);
    d.sink = std::move(sink);
}

void Logger::write(LogLevel level, const std::string &category, const std::string &message) {
    auto &d = *impl_;
    Sink sinkCopy;
    {
        std::lock_guard<std::mutex> lock(d.mutex);
        if (level < d.level) return;
        sinkCopy = d.sink;
        if (d.stream.is_open()) {
            const std::string date = localDate(std::time(nullptr));
            if (date != d.currentDate) d.openForDate(date);
            if (d.stream.is_open()) {
                const std::string prefix = timestamp() + " [pid " + std::to_string(processId()) + "] [" + d.channel +
                                           "] [" + logLevelName(level) + "] [" + category + "] ";
                const std::vector<std::string> lines = splitLines(message);
                for (std::size_t i = 0; i < lines.size(); ++i) {
                    if (i == 0) d.stream << prefix << lines[i] << "\n";
                    else d.stream << std::string(prefix.size(), ' ') << lines[i] << "\n";
                }
                d.stream.flush();
                if (!d.stream.good()) {
                    d.lastError = "写入日志失败: " + d.filePath;
                    d.stream.clear();
                }
            }
        }
    }
    // 回调在释放锁后执行，避免 JNI/Java 回调重入 logger 造成死锁。
    if (sinkCopy) {
        try {
            sinkCopy(level, category, message);
        } catch (...) {
            // 日志 sink 失败不得影响业务线程。
        }
    }
}

void Logger::flush() {
    auto &d = *impl_;
    std::lock_guard<std::mutex> lock(d.mutex);
    if (d.stream.is_open()) d.stream.flush();
}

void logDebug(const std::string &category, const std::string &message) {
    Logger::instance().write(LogLevel::Debug, category, message);
}
void logInfo(const std::string &category, const std::string &message) {
    Logger::instance().write(LogLevel::Info, category, message);
}
void logWarn(const std::string &category, const std::string &message) {
    Logger::instance().write(LogLevel::Warn, category, message);
}
void logError(const std::string &category, const std::string &message) {
    Logger::instance().write(LogLevel::Error, category, message);
}

}  // namespace echolrc
