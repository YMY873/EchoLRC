// EchoLRC 三端本地日志组件（libasrcore 的独立模块）
// 桌面端直接写入「桌面/EchoLRC-Logs/echolrc-YYYYMMDD.log」；
// Android 通过 Logger::setSink 将同一套日志事件转发给 Java 的 AppLog（Download/EchoLRC-Logs）。
#pragma once

#include <functional>
#include <memory>
#include <string>

namespace echolrc {

enum class LogLevel { Debug = 0, Info = 1, Warn = 2, Error = 3 };

const char *logLevelName(LogLevel level);
// 接受 debug/info/warn/error（不区分大小写，也接受 d/i/w/e）。成功返回 true。
bool parseLogLevel(const std::string &text, LogLevel *level);

// 默认日志目录（Windows/Linux 桌面下的 EchoLRC-Logs；ECHOLRC_LOG_DIR 可覆盖为绝对目录）。
// Android 不直接写文件（由 Java 层经 MediaStore 写入 Download），此函数返回空字符串。
std::string defaultLogDirectory();

// 按“桌面 → 可执行文件目录/EchoLRC-Logs → 系统临时目录/EchoLRC-Logs”依次尝试打开日志
// （显式设置 ECHOLRC_LOG_DIR 时只尝试该目录）。ECHOLRC_LOG_LEVEL 可设为 debug/info/warn/error。
// 成功时返回实际日志文件路径并更新 Logger；全部失败时返回空字符串，错误原因在 Logger::lastError()。
std::string openDefaultLog(const std::string &channel);

class Logger {
public:
    // Android JNI 使用：将日志事件转发给 Java 层（不写本地文件）。
    using Sink = std::function<void(LogLevel, const std::string &category, const std::string &message)>;

    static Logger &instance();

    // 打开按天分割的日志文件。directory 不存在时自动创建；channel 为 gui / cli / desktop 等。
    bool open(const std::string &directory, const std::string &channel = "desktop");
    void close();
    bool isOpen() const;
    std::string filePath() const;
    std::string directory() const;
    // 最近一次 open/write 失败的原因；成功时为空。
    std::string lastError() const;

    void setLevel(LogLevel level);
    LogLevel level() const;
    bool isEnabled(LogLevel level) const;

    // 可用 sink 的日志源（Android 通过 JNI 转发）；设置后即使没有打开文件也可以记录。
    void setSink(Sink sink);

    // 线程安全。category 为模块名（如 transcribe / ffmpeg / gui / net）；message 为 UTF-8。
    void write(LogLevel level, const std::string &category, const std::string &message);
    void flush();

private:
    Logger();
    ~Logger();
    Logger(const Logger &) = delete;
    Logger &operator=(const Logger &) = delete;

    struct Impl;
    std::unique_ptr<Impl> impl_;
};

void logDebug(const std::string &category, const std::string &message);
void logInfo(const std::string &category, const std::string &message);
void logWarn(const std::string &category, const std::string &message);
void logError(const std::string &category, const std::string &message);

}  // namespace echolrc
