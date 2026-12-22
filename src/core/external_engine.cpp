// 外部引擎适配器（sherpa-onnx / faster-whisper），协议见 docs/ENGINES.md
#include "transcribe_internal.h"
#include "nlohmann/json.hpp"
#include <cstdlib>
#include <filesystem>
#include <chrono>
#include <vector>
#ifdef _WIN32
#include <windows.h>
#endif

namespace echolrc {

namespace fs = std::filesystem;


// ------------------------------------------------------------------ 外部引擎适配器（sherpa-onnx / faster-whisper）
// 约定的外部命令协议（供扩展引擎脚本实现）：
//   <cmd> --input <16k.wav> --model <modelPath> --language <lang> --output-json <path> [--translate]
// 脚本把识别结果写为 JSON 数组：[{"start":1.0,"end":2.5,"text":"..."}]。
// 这样引擎无需链接进来，完全由用户本地提供可执行程序，符合“零联网、引擎解耦”。
TranscribeResult runExternalEngine(const std::string &wavPath, const TranscribeOptions &options, Engine engine,
                                   ProgressFn progress, CancelFn cancel) {
    TranscribeResult result;
    // 解析模型短名/相对路径到用户模型库或内置模型目录（找不到时保留原值，交由适配器给出清晰错误）
    std::string resolvedModel = options.modelPath;
    {
        const std::string rp = resolveModelPath(options.modelPath, engineId(engine));
        if (!rp.empty() && rp != resolvedModel) resolvedModel = rp;
    }
#ifdef _WIN32
    // Windows：直接 CreateProcessW 运行内置适配器，避免 cmd.exe /s /c 剥离首尾引号导致“不是内部或外部命令”。
    // 用户显式设置环境变量时仍使用 shell 前缀命令（与 docs/ENGINES.md 协议一致）。
    if (!std::getenv(engine == Engine::SherpaOnnx ? "ECHOLRC_SHERPA_CMD" : "ECHOLRC_FASTER_WHISPER_CMD")) {
        std::error_code bec;
        wchar_t modulePath[32768];
        DWORD moduleLen = GetModuleFileNameW(nullptr, modulePath, static_cast<DWORD>(sizeof(modulePath) / sizeof(modulePath[0])));
        fs::path base;
        if (moduleLen > 0 && moduleLen < sizeof(modulePath) / sizeof(modulePath[0]))
            base = fs::path(std::wstring(modulePath, moduleLen)).parent_path();
        for (const auto &root : {base, base / ".." / "share" / "echolrc", base / "resources"}) {
            if (base.empty()) break;
            const fs::path script = (root / "engines" / "adapters" /
                                     fs::u8path(engine == Engine::SherpaOnnx ? "sherpa_adapter.py" : "faster_whisper_adapter.py"))
                                        .lexically_normal();
            const fs::path py = (base / "engines" / "python" / "python.exe").lexically_normal();
            if (!fs::is_regular_file(script, bec) || !fs::is_regular_file(py, bec)) continue;
            fs::path tmpDir = fs::temp_directory_path(bec) /
                              ("echolrc-ext-" + std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()));
            fs::create_directories(tmpDir, bec);
            const fs::path outJson = tmpDir / "result.json";
            if (progress) progress(15, std::string(engineId(engine)) + " 内置适配器推理中…");
            std::vector<std::string> args = {py.u8string(), script.u8string(), "--input", wavPath, "--model",
                                             resolvedModel.empty()
                                                 ? (engine == Engine::SherpaOnnx ? std::string("sense-voice") : std::string("base"))
                                                 : resolvedModel,
                                             "--language", options.language.empty() ? "auto" : options.language,
                                             "--output-json", outJson.u8string()};
            if (engine == Engine::SherpaOnnx) {
                args.push_back("--threads");
                args.push_back(std::to_string(options.threads > 0 ? options.threads : 4));
            }
            if (options.translate && engine == Engine::FasterWhisper) args.push_back("--translate");
            ProcessResult r = runProcessArgs(args);
            if (r.exitCode != 0) {
                fs::remove_all(tmpDir, bec);
                result.error = std::string(engineId(engine)) + " 内置适配器执行失败：" + r.output;
                return result;
            }
            bool ok = false;
            std::string jsonText = readTextFile(outJson.u8string(), &ok);
            fs::remove_all(tmpDir, bec);
            if (!ok) {
                result.error = std::string(engineId(engine)) + " 内置适配器未生成结果文件: " + outJson.u8string();
                return result;
            }
            try {
                auto j = nlohmann::json::parse(jsonText);
                if (j.is_object() && j.contains("segments")) j = j["segments"];
                if (!j.is_array()) { result.error = std::string(engineId(engine)) + " 内置适配器输出 JSON 需为数组"; return result; }
                for (const auto &item : j) {
                    Segment seg;
                    seg.start = item.value("start", 0.0);
                    seg.end = item.value("end", 0.0);
                    seg.text = item.value("text", std::string());
                    if (!seg.text.empty()) result.segments.push_back(std::move(seg));
                }
            } catch (const std::exception &ex) {
                result.error = std::string("解析内置适配器输出失败: ") + ex.what();
                return result;
            }
            result.ok = true;
            result.engine = engineId(engine);
            if (progress) progress(100, "识别完成");
            return result;
        }
    }
#endif
    const char *envName = engine == Engine::SherpaOnnx ? "ECHOLRC_SHERPA_CMD" : "ECHOLRC_FASTER_WHISPER_CMD";
    const char *cmdValue = std::getenv(envName);
#ifndef __ANDROID__
    // 安装包内置的引擎适配器：未显式配置环境变量时，自动使用可执行文件旁的 engines/ 目录（Python 适配器优先）
    std::string bundledCmd;
    if (!cmdValue || !*cmdValue) {
        std::error_code bec;
        fs::path base;
#ifdef _WIN32
        std::vector<wchar_t> modulePath(32768);
        DWORD moduleLen = GetModuleFileNameW(nullptr, modulePath.data(), static_cast<DWORD>(modulePath.size()));
        if (moduleLen > 0 && moduleLen < modulePath.size()) base = fs::path(std::wstring(modulePath.data(), moduleLen)).parent_path();
#else
        fs::path self = fs::read_symlink("/proc/self/exe", bec);
        if (!bec) base = self.parent_path();
#endif
        if (!base.empty()) {
            const fs::path scriptRel = fs::u8path(engine == Engine::SherpaOnnx ? "engines/adapters/sherpa_adapter.py"
                                                                               : "engines/adapters/faster_whisper_adapter.py");
            auto quoteArg = [](const std::string &s) {
#ifdef _WIN32
                return "\"" + s + "\"";
#else
                std::string out = "'";
                for (char c : s) { if (c == '\'') out += "'\\''"; else out.push_back(c); }
                return out + "'";
#endif
            };
            for (const auto &root : {base, base / ".." / "share" / "echolrc", base / "resources"}) {
                fs::path script = (root / scriptRel).lexically_normal();
                if (!fs::is_regular_file(script, bec)) continue;
                std::vector<fs::path> pythons;
#ifdef _WIN32
                pythons.push_back(base / "engines" / "python" / "python.exe");
#else
                pythons.push_back(fs::u8path("/usr/lib/echolrc/python/bin/python3"));
                pythons.push_back(base / "engines" / "python" / "bin" / "python3");
                pythons.push_back("/usr/bin/python3");
#endif
                for (const auto &py : pythons) {
                    if (!fs::is_regular_file(py, bec)) continue;
                    bundledCmd = quoteArg(py.u8string()) + " " + quoteArg(script.u8string());
                    break;
                }
                if (!bundledCmd.empty()) break;
            }
        }
    }
    const std::string effectiveCmd = (cmdValue && *cmdValue) ? std::string(cmdValue) : bundledCmd;
    if (effectiveCmd.empty()) {
        result.error = std::string(engineId(engine)) + " 适配器未配置，且安装包内置适配器不存在。请设置环境变量 " + envName +
                       " 指向本地推理程序（协议见 docs/ENGINES.md），程序不会自动联网下载。";
        return result;
    }
    const std::string &cmd = effectiveCmd;
#else
    if (!cmdValue || !*cmdValue) {
        result.error = std::string(engineId(engine)) + " 适配器未配置。请设置环境变量 " + envName +
                       " 指向本地推理程序（协议见 docs/ENGINES.md），程序不会自动联网下载。";
        return result;
    }
    const std::string cmd = cmdValue;
#endif
    std::error_code ec;
    fs::path tmpDir = fs::temp_directory_path(ec) /
                      ("echolrc-ext-" + std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()));
    fs::create_directories(tmpDir, ec);
    const std::string outJson = (tmpDir / "result.json").u8string();

    // 支持命令带参数前缀：通过 shell 执行，路径用引号包裹
    auto quote = [](const std::string &s) {
#ifdef _WIN32
        std::string out = "\"";
        for (char c : s) {
            if (c == '"') out += "\\\"";
            else out.push_back(c);
        }
        return out + "\"";
#else
        std::string out = "'";
        for (char c : s) {
            if (c == '\'') out += "'\\''";
            else out.push_back(c);
        }
        return out + "'";
#endif
    };
    std::string args = " --input " + quote(wavPath) + " --model " + quote(resolvedModel) + " --language " +
                       quote(options.language.empty() ? "auto" : options.language) + " --output-json " + quote(outJson);
    if (options.translate) args += " --translate";
    std::string fullCmd = cmd + args;
    if (progress) progress(15, std::string(engineId(engine)) + " 外部推理进程中…");
#ifdef _WIN32
    ProcessResult r = runProcessArgs({"cmd.exe", "/d", "/s", "/c", fullCmd});
#else
    ProcessResult r = runProcessArgs({"/bin/sh", "-c", fullCmd});
#endif
    std::error_code ignore;
    if (r.exitCode != 0) {
        fs::remove_all(tmpDir, ignore);
        result.error = std::string(engineId(engine)) + " 适配器执行失败：" + r.output;
        return result;
    }
    bool ok = false;
    std::string jsonText = readTextFile(outJson, &ok);
    fs::remove_all(tmpDir, ignore);
    if (!ok) {
        result.error = std::string(engineId(engine)) + " 适配器未生成结果文件: " + outJson;
        return result;
    }
    try {
        auto j = nlohmann::json::parse(jsonText);
        if (j.is_object() && j.contains("segments")) j = j["segments"];
        if (!j.is_array()) {
            result.error = "适配器输出 JSON 需为数组或 {segments: [...]}";
            return result;
        }
        for (const auto &item : j) {
            Segment seg;
            seg.start = item.value("start", 0.0);
            seg.end = item.value("end", 0.0);
            seg.text = item.value("text", std::string());
            if (!seg.text.empty()) result.segments.push_back(std::move(seg));
        }
    } catch (const std::exception &ex) {
        result.error = std::string("解析适配器输出失败: ") + ex.what();
        return result;
    }
    result.ok = true;
    result.engine = engineId(engine);
    if (progress) progress(100, "识别完成");
    return result;
}

}  // namespace echolrc
