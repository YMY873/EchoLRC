// EchoLRC 模型库（内置只读目录 + 用户可写目录）与 ZIP 模型包一键导入（miniz，MIT）
#include "echolrc/echolrc.h"

#include "miniz.h"

#include <algorithm>
#include <cstdio>
#include <cstring>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <system_error>
#include <vector>

#ifdef _WIN32
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#else
#include <unistd.h>
#endif

namespace echolrc {
namespace fs = std::filesystem;

namespace {

std::string lowerCopy(std::string s) {
    std::transform(s.begin(), s.end(), s.begin(), [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
    return s;
}

std::string exeDir() {
#ifdef _WIN32
    std::vector<wchar_t> buf(32768);
    DWORD n = GetModuleFileNameW(nullptr, buf.data(), static_cast<DWORD>(buf.size()));
    if (n > 0 && n < buf.size()) return fs::path(std::wstring(buf.data(), n)).parent_path().u8string();
    return fs::current_path().u8string();
#else
    std::error_code ec;
    fs::path self = fs::read_symlink("/proc/self/exe", ec);
    if (!ec) return self.parent_path().u8string();
    return fs::current_path().u8string();
#endif
}

bool isModelFile(const std::string &name) {
    const std::string l = lowerCopy(name);
    if (l.find("tokenizer") != std::string::npos || l == "tokens.txt" || l.find("-tokens.txt") != std::string::npos) return false;
    return l.size() > 4 && (l.compare(l.size() - 4, 4, ".bin") == 0 || l.compare(l.size() - 4, 4, ".onnx") == 0 ||
                            l.compare(l.size() - 5, 5, ".gguf") == 0);
}

}  // namespace

// 用户可写的模型库：大模型包解压/导入到这里（不需要管理员权限）
std::string defaultUserModelsDir() {
    std::error_code ec;
    fs::path dir;
#ifdef _WIN32
    const char *local = std::getenv("LOCALAPPDATA");
    if (local && *local) dir = fs::u8path(local) / "EchoLRC" / "models";
    else {
        const char *appdata = std::getenv("APPDATA");
        dir = (appdata && *appdata) ? fs::u8path(appdata) / "EchoLRC" / "models" : fs::current_path() / "models";
    }
#elif defined(__ANDROID__)
    dir = fs::temp_directory_path(ec) / "echolrc-download-models";
#else
    const char *xdg = std::getenv("XDG_DATA_HOME");
    const char *home = std::getenv("HOME");
    if (xdg && *xdg) dir = fs::u8path(xdg) / "echolrc" / "models";
    else if (home && *home) dir = fs::u8path(home) / ".local" / "share" / "echolrc" / "models";
    else dir = fs::current_path() / "models";
#endif
    fs::create_directories(dir, ec);
    return dir.u8string();
}

// 内置只读模型目录（随安装包/APK 分发，通常仅含 tiny 等小模型）
std::string defaultBundledModelsDir() {
    std::error_code ec;
#ifdef _WIN32
    const fs::path base = fs::u8path(exeDir());
    for (const fs::path &p : {base / "models", base / "resources" / "models", base / ".." / "share" / "echolrc" / "models"}) {
        if (fs::exists(p, ec)) return fs::weakly_canonical(p, ec).u8string();
    }
    return (base / "models").u8string();
#else
    const fs::path base = fs::u8path(exeDir());
    for (const fs::path &p : {base / "models", base / ".." / "share" / "echolrc" / "models", fs::u8path("/usr/share/echolrc/models"),
                              fs::u8path("/usr/local/share/echolrc/models")}) {
        if (fs::is_directory(p, ec)) return fs::weakly_canonical(p, ec).u8string();
    }
    return (base / "models").u8string();
#endif
}

// 模型入参解析：绝对/相对已存在路径优先；否则按引擎在用户模型库、内置目录中查找同名文件/目录或短名
std::string resolveModelPath(const std::string &modelPath, const std::string &engine) {
    if (modelPath.empty()) return {};
    std::error_code ec;
    fs::path p = fs::u8path(modelPath);
    if (fs::exists(p, ec)) return p.u8string();
    fs::path mdir = fs::u8path(modelPath);
    if (!mdir.is_absolute() && mdir.has_parent_path()) {
        for (const fs::path &root : {fs::u8path(defaultUserModelsDir()), fs::u8path(defaultBundledModelsDir())}) {
            fs::path cand = root / mdir;
            if (fs::exists(cand, ec)) return cand.u8string();
        }
    }
    const std::string name = mdir.filename().u8string();
    const std::string id = lowerCopy(engine);
    const std::string lname = lowerCopy(name);
    std::vector<fs::path> roots = {fs::u8path(defaultUserModelsDir()), fs::u8path(defaultBundledModelsDir())};
#ifdef _WIN32
    // 开发/便携环境：仓库 resources/models 与 build-win/models
    const fs::path base = fs::u8path(exeDir());
    roots.push_back(base / ".." / "resources" / "models");
#endif
    if (id == "sherpa-onnx" || id == "sherpa" || id == "sensevoice" || id == "paraformer") {
        for (const fs::path &root : roots) {
            for (const fs::path &cand : {root / "sherpa" / mdir, root / mdir, root / "sherpa" / name, root / name}) {
                if (fs::is_directory(cand, ec)) return cand.u8string();
            }
        }
        // 兼容仓库/开发模型名
        if (id == "sensevoice" || lname == "sense-voice" || lname == "sensevoice") {
            for (const fs::path &root : roots) {
                for (const fs::path &cand : {root / "sherpa" / "sense-voice", root / "sense-voice"}) {
                    if (fs::is_directory(cand, ec)) return cand.u8string();
                }
            }
        }
        return {};
    }
    if (id == "faster-whisper" || id == "faster_whisper" || id == "fasterwhisper") {
        for (const fs::path &root : roots) {
            for (const fs::path &cand : {root / "faster-whisper" / mdir, root / "faster-whisper" / name, root / "faster-whisper" / ("faster-whisper-" + name),
                                         root / mdir, root / name}) {
                if (fs::is_directory(cand, ec)) return cand.u8string();
                if (lname == "model.bin" && fs::is_regular_file(cand, ec) && fs::exists(cand.parent_path() / "config.json", ec))
                    return cand.parent_path().u8string();
            }
            // 官方仓库原始目录名（如 faster-whisper-base、faster-whisper-large-v3-turbo）
            const fs::path fam = root / "faster-whisper";
            for (const auto &entry : fs::directory_iterator(fam, fs::directory_options::skip_permission_denied, ec)) {
                if (!entry.is_directory(ec)) continue;
                const std::string dn = lowerCopy(entry.path().filename().u8string());
                if (dn == "faster-whisper-" + lname || dn.find(lname) != std::string::npos) {
                    if (fs::is_regular_file(entry.path() / "model.bin", ec)) return entry.path().u8string();
                }
            }
        }
        return {};
    }
    // whisper.cpp：按文件名在用户目录、内置目录中查找
    for (const fs::path &root : roots) {
        for (const fs::path &cand : {root / name, root / ("ggml-" + name + ".bin"), root / mdir}) {
            if (fs::is_regular_file(cand, ec)) return cand.u8string();
        }
        // 短名 tiny/base/small/medium/large-v1/large-v2/large-v3/large-v3-turbo
        for (const auto &entry : fs::directory_iterator(root, fs::directory_options::skip_permission_denied, ec)) {
            if (!entry.is_regular_file(ec)) continue;
            const std::string fn = lowerCopy(entry.path().filename().u8string());
            if (fn.rfind("ggml-", 0) != 0) continue;
            if (fn.find(lname) != std::string::npos) return entry.path().u8string();
        }
    }
    return {};
}

// 带目录安全校验的解压：只允许提取到 modelsDir 之内；包内路径使用 / 分隔
bool importModelPack(const std::string &packPath, const std::string &modelsDir, std::vector<ModelInfo> *imported,
                     std::string *error) {
    auto fail = [&](const std::string &msg) {
        if (error) *error = msg;
        return false;
    };
    std::error_code ec;
    fs::path pack = fs::u8path(packPath);
    if (!fs::is_regular_file(pack, ec)) return fail("模型包不存在: " + packPath);
    if (!fs::is_directory(pack) && !fs::is_regular_file(pack, ec)) return fail("模型包不可读: " + packPath);
    fs::path destRoot = fs::u8path(modelsDir);
    if (!fs::exists(destRoot, ec)) {
        fs::create_directories(destRoot, ec);
        if (ec) return fail("无法创建模型库目录: " + modelsDir + "（" + ec.message() + "）");
    }
#ifdef _WIN32
    FILE *fp = _wfopen(pack.wstring().c_str(), L"rb");
#else
    FILE *fp = std::fopen(pack.string().c_str(), "rb");
#endif
    if (!fp) return fail("无法打开模型包: " + packPath);
    mz_zip_archive zip;
    std::memset(&zip, 0, sizeof(zip));
    if (!mz_zip_reader_init_cfile(&zip, fp, 0, 0)) {
        std::fclose(fp);
        return fail("不是有效的 ZIP 模型包: " + packPath);
    }
    bool ok = true;
    std::vector<std::string> extracted;
    const mz_uint count = mz_zip_reader_get_num_files(&zip);
    for (mz_uint i = 0; i < count && ok; ++i) {
        mz_zip_archive_file_stat st;
        if (!mz_zip_reader_file_stat(&zip, i, &st)) { ok = false; if (error) *error = "读取模型包目录失败"; break; }
        std::string rel = st.m_filename ? st.m_filename : "";
        std::string norm;
        for (char c : rel) norm.push_back(c == '\\' ? '/' : c);
        // 去掉前导 "./" 与 "/"，拒绝绝对路径与 ".." 路径段
        while (norm.rfind("./", 0) == 0) norm.erase(0, 2);
        while (!norm.empty() && norm.front() == '/') norm.erase(0, 1);
        if (norm.empty()) continue;
        const bool unsafe = norm.find("..") != std::string::npos || norm.find(':') != std::string::npos;
        if (unsafe) { ok = false; if (error) *error = "模型包包含不安全路径: " + rel; break; }
        fs::path target = destRoot / fs::u8path(norm);
        if (st.m_is_directory || (!norm.empty() && norm.back() == '/')) {
            fs::create_directories(target, ec);
            if (ec) { ok = false; if (error) *error = "创建目录失败: " + target.u8string() + "（" + ec.message() + "）"; }
            continue;
        }
        fs::create_directories(target.parent_path(), ec);
        if (ec) { ok = false; if (error) *error = "创建目录失败: " + target.parent_path().u8string() + "（" + ec.message() + "）"; break; }
        // 流式解压；先写入同目录临时文件，成功后再改名，避免中断留下半截模型
#ifdef _WIN32
        FILE *out = _wfopen((target.wstring() + L".part").c_str(), L"wb");
#else
        FILE *out = std::fopen((target.string() + ".part").c_str(), "wb");
#endif
        if (!out) { ok = false; if (error) *error = "无法写入: " + target.u8string() + "（请检查磁盘空间与目录权限）"; break; }
        mz_zip_reader_extract_iter_state *iter = mz_zip_reader_extract_iter_new(&zip, i, 0);
        if (!iter) { std::fclose(out); ok = false; if (error) *error = "解压失败: " + rel; break; }
        std::vector<unsigned char> buf(4 * 1024 * 1024);
        for (;;) {
            const size_t n = mz_zip_reader_extract_iter_read(iter, buf.data(), buf.size());
            if (n == 0) break;
            if (std::fwrite(buf.data(), 1, n, out) != n) {
                ok = false; if (error) *error = "写入失败（磁盘空间不足？）: " + target.u8string(); break;
            }
        }
        const mz_bool iterOk = mz_zip_reader_extract_iter_free(iter);
        if (std::fclose(out) != 0 || !iterOk) { ok = false; if (error) *error = "解压失败（CRC 校验错误）: " + rel; }
        if (ok) {
            const fs::path part = fs::u8path((target.u8string() + ".part"));
            fs::rename(part, target, ec);
            if (ec) { ok = false; if (error) *error = "无法完成文件写入: " + target.u8string() + "（" + ec.message() + "）"; }
        }
        if (!ok) {
            fs::remove(fs::u8path((target.u8string() + ".part")), ec);
            break;
        }
        extracted.push_back(norm);
    }
    mz_zip_reader_end(&zip);
    std::fclose(fp);  // miniz 使用外部 FILE* 时不负责关闭
    if (!ok) return false;
    (void)extracted;
    if (imported) *imported = scanModels(modelsDir);
    return true;
}

std::vector<ModelInfo> scanModelLibraries(const std::string &extraDir) {
    std::vector<ModelInfo> out;
    std::vector<std::string> seen;
    auto addDir = [&](const std::string &dir) {
        if (dir.empty()) return;
        std::error_code ec;
        if (!fs::is_directory(fs::u8path(dir), ec)) return;
        std::string canon = fs::weakly_canonical(fs::u8path(dir), ec).u8string();
        if (std::find(seen.begin(), seen.end(), canon) != seen.end()) return;
        seen.push_back(canon);
        for (auto &m : scanModels(dir)) out.push_back(std::move(m));
    };
    // 额外目录优先（例如 GUI 当前选择的目录 / CLI --dir）
    addDir(extraDir);
    addDir(defaultUserModelsDir());
    addDir(defaultBundledModelsDir());
    // 按 path 去重（同名不同目录均保留）
    std::vector<ModelInfo> unique;
    for (auto &m : out) {
        bool dup = false;
        for (const auto &u : unique) if (u.path == m.path) { dup = true; break; }
        if (!dup) unique.push_back(std::move(m));
    }
    return unique;
}

}  // namespace echolrc
