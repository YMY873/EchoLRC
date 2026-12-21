// 外部引擎适配器（sherpa-onnx / faster-whisper），协议见 docs/ENGINES.md
#include "transcribe_internal.h"
#include "nlohmann/json.hpp"
#include <cstdlib>
#include <filesystem>
#include <chrono>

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
    const char *envName = engine == Engine::SherpaOnnx ? "ECHOLRC_SHERPA_CMD" : "ECHOLRC_FASTER_WHISPER_CMD";
    const char *cmdValue = std::getenv(envName);
    if (!cmdValue || !*cmdValue) {
        result.error = std::string(engineId(engine)) + " 适配器未配置。请设置环境变量 " + envName +
                       " 指向本地推理程序（协议见 docs/ENGINES.md），程序不会自动联网下载。";
        return result;
    }
    const std::string cmd = cmdValue;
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
    std::string args = " --input " + quote(wavPath) + " --model " + quote(options.modelPath) + " --language " +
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
