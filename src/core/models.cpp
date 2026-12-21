// 引擎信息、模型分级、设备适配与配置读写
#include "echolrc/echolrc.h"

#include "nlohmann/json.hpp"

#include <algorithm>
#include <cstdlib>
#include <filesystem>
#include <sstream>
#include <thread>

namespace echolrc {

namespace fs = std::filesystem;
using nlohmann::json;

Engine parseEngine(const std::string &id, bool *ok) {
    std::string s = id;
    std::transform(s.begin(), s.end(), s.begin(), [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
    if (ok) *ok = true;
    if (s == "whisper" || s == "whisper.cpp" || s == "whispercpp" || s == "whisper_cpp" || s.empty())
        return Engine::WhisperCpp;
    if (s == "sherpa" || s == "sherpa-onnx" || s == "sherpaonnx" || s == "sensevoice" || s == "paraformer")
        return Engine::SherpaOnnx;
    if (s == "faster-whisper" || s == "fasterwhisper" || s == "faster_whisper" || s == "whisperx")
        return Engine::FasterWhisper;
    if (ok) *ok = false;
    return Engine::WhisperCpp;
}

std::string engineId(Engine engine) {
    switch (engine) {
        case Engine::WhisperCpp: return "whisper.cpp";
        case Engine::SherpaOnnx: return "sherpa-onnx";
        case Engine::FasterWhisper: return "faster-whisper";
    }
    return "whisper.cpp";
}

std::vector<EngineInfo> listEngines() {
    std::vector<EngineInfo> list;
    {
        EngineInfo e;
        e.id = "whisper.cpp";
        e.name = "whisper.cpp（通用引擎）";
        e.description = "MIT 协议，C/C++ 全本地推理，支持 CPU 与 Vulkan/CUDA 加速；Windows / Linux / Android 通用，自带句级时间戳。";
        e.available = true;
        list.push_back(e);
    }
    {
        EngineInfo e;
        e.id = "sherpa-onnx";
        e.name = "sherpa-onnx（中文增强 · 扩展适配器）";
        e.description = "Apache-2.0/MIT，面向 SenseVoiceSmall、Paraformer 等中文模型。当前版本通过本地外部推理进程适配，需用户提供可执行命令与模型。";
        const char *cmd = std::getenv("ECHOLRC_SHERPA_CMD");
        e.available = cmd && *cmd;
        e.unavailableReason = e.available ? "" : "未配置本地 sherpa-onnx 推理程序（环境变量 ECHOLRC_SHERPA_CMD），不会联网下载。";
        list.push_back(e);
    }
    {
        EngineInfo e;
        e.id = "faster-whisper";
        e.name = "faster-whisper / WhisperX（高精度桌面 · 扩展适配器）";
        e.description = "仅 Windows / Linux + NVIDIA GPU，依赖用户本地 Python 环境；通过本地外部进程适配，Android 不可用。";
#ifdef __ANDROID__
        e.desktopOnly = true;
        e.available = false;
        e.unavailableReason = "Android 端不提供 faster-whisper / WhisperX。";
#else
        const char *cmd = std::getenv("ECHOLRC_FASTER_WHISPER_CMD");
        e.available = cmd && *cmd;
        e.unavailableReason = e.available ? "" : "未配置本地 faster-whisper 程序（环境变量 ECHOLRC_FASTER_WHISPER_CMD），不会联网下载。";
#endif
        list.push_back(e);
    }
    return list;
}

ModelInfo classifyModel(const std::string &path) {
    ModelInfo info;
    info.path = path;
    fs::path p(fs::u8path(path));
    info.fileName = p.filename().u8string();
    std::error_code ec;
    info.bytes = fs::exists(p, ec) ? static_cast<long long>(fs::file_size(p, ec)) : 0;
    std::string name = p.filename().u8string();
    std::transform(name.begin(), name.end(), name.begin(), [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
    std::string parentName = p.parent_path().filename().u8string();
    std::string combined = parentName + "/" + name;
    std::transform(combined.begin(), combined.end(), combined.begin(), [](unsigned char c) { return static_cast<char>(std::tolower(c)); });

    if (combined.find("sensevoice") != std::string::npos || combined.find("sense-voice") != std::string::npos || combined.find("paraformer") != std::string::npos) {
        info.family = "sherpa-onnx";
        info.tier = "chinese";
        info.note = "中文专属：SenseVoiceSmall / Paraformer 中文识别增强。";
        info.mobileFriendly = true;
        return info;
    }
    if (name.find(".onnx") != std::string::npos) {
        info.family = "sherpa-onnx";
        info.tier = "balanced";
        info.note = "ONNX 模型，用于 sherpa-onnx 扩展适配器。";
        return info;
    }
    if (name.find("large") != std::string::npos) {
        info.family = "whisper.cpp";
        info.tier = "high";
        info.note = "高精度级：large-v3-turbo 等，桌面高配设备专用，移动端不推荐（易内存不足）。";
        info.mobileFriendly = false;
    } else if (name.find("medium") != std::string::npos) {
        info.family = "whisper.cpp";
        info.tier = "balanced";
        info.note = "均衡级：medium Q5/Q8，全设备通用主力模型，移动端建议 Q5。";
    } else if (name.find("small") != std::string::npos) {
        info.family = "whisper.cpp";
        info.tier = "balanced";
        info.note = "均衡级：small Q5/Q8，识别质量与速度较均衡。";
    } else if (name.find("base") != std::string::npos) {
        info.family = "whisper.cpp";
        info.tier = "light";
        info.note = "轻量级：base，老旧设备可用。";
    } else if (name.find("tiny") != std::string::npos) {
        info.family = "whisper.cpp";
        info.tier = "light";
        info.note = "轻量级：tiny，适合老旧设备与快速预览，精度有限。";
    } else if (name.find(".gguf") != std::string::npos) {
        info.family = "whisper.cpp";
        info.tier = "other";
        info.note = "GGUF 模型文件；请确认与推理引擎兼容。";
    } else {
        info.family = "unknown";
        info.tier = "other";
        info.note = "未识别的模型文件，请确认格式与所选引擎匹配。";
    }
    return info;
}

std::string tierLabel(const std::string &tier) {
    if (tier == "light") return "轻量级";
    if (tier == "balanced") return "均衡级";
    if (tier == "high") return "高精度级";
    if (tier == "chinese") return "中文专属";
    return "其他";
}

std::string tierLabelEn(const std::string &tier) {
    if (tier == "light") return "Light";
    if (tier == "balanced") return "Balanced";
    if (tier == "high") return "High accuracy";
    if (tier == "chinese") return "Chinese-optimised";
    return "Other";
}

std::vector<ModelInfo> scanModels(const std::string &directory) {
    std::vector<ModelInfo> out;
    if (directory.empty()) return out;
    std::error_code ec;
    fs::path dir(fs::u8path(directory));
    if (!fs::exists(dir, ec)) return out;
    for (const auto &entry : fs::directory_iterator(dir, fs::directory_options::skip_permission_denied, ec)) {
        if (ec) break;
        if (!entry.is_regular_file(ec)) continue;
        std::string name = entry.path().filename().u8string();
        std::string lower = name;
        std::transform(lower.begin(), lower.end(), lower.begin(), [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
        if (lower.size() >= 4 && (lower.substr(lower.size() - 4) == ".bin" || lower.substr(lower.size() - 4) == ".onnx" ||
                                  lower.substr(lower.size() - 5) == ".gguf")) {
            if (lower.find("tokenizer") != std::string::npos || lower.find("tokens.txt") != std::string::npos) continue;
            out.push_back(classifyModel(entry.path().u8string()));
        }
    }
    std::sort(out.begin(), out.end(), [](const ModelInfo &a, const ModelInfo &b) { return a.fileName < b.fileName; });
    return out;
}

bool importModel(const std::string &sourcePath, const std::string &modelsDir, ModelInfo *imported, std::string *error) {
    std::error_code ec;
    fs::path src(fs::u8path(sourcePath));
    fs::path dstDir(fs::u8path(modelsDir));
    if (!fs::exists(src, ec)) {
        if (error) *error = "模型路径不存在: " + sourcePath;
        return false;
    }
    fs::create_directories(dstDir, ec);
    if (ec) {
        if (error) *error = "无法创建模型目录: " + modelsDir;
        return false;
    }
    fs::path dst = dstDir / src.filename();
    if (fs::equivalent(src, dst, ec)) {
        // 已在模型库中
    } else {
        if (fs::exists(dst, ec)) {
            // 同名不同内容：避免覆盖用户已有模型
            std::string stem = src.stem().u8string();
            std::string ext = src.extension().u8string();
            int n = 1;
            do {
                dst = dstDir / (stem + "-" + std::to_string(n++) + ext);
            } while (fs::exists(dst, ec));
        }
        if (fs::is_directory(src, ec)) {
            // 递归复制目录（如 sherpa-onnx 模型目录）
            fs::copy(src, dst, fs::copy_options::recursive, ec);
        } else {
            fs::copy_file(src, dst, ec);
        }
        if (ec) {
            if (error) *error = "导入模型失败: " + ec.message();
            return false;
        }
    }
    if (imported) *imported = classifyModel(dst.u8string());
    return true;
}

DeviceRecommendation recommendForDevice() {
    DeviceRecommendation rec;
    unsigned hw = std::thread::hardware_concurrency();
    rec.suggestedTiers = {"light", "balanced"};
    rec.tierHint = "light";
#ifdef __ANDROID__
    rec.deviceSummary = "Android 移动设备（" + std::to_string(hw) + " 线程）";
    rec.tierHint = "均衡级（small Q5/Q8）为上限，推荐先试 tiny/base；不推荐 large 系列，避免内存不足。";
    rec.suggestedTiers = {"light", "balanced"};
#else
    rec.deviceSummary = "桌面设备（" + std::to_string(hw) + " 个逻辑线程）";
    if (hw >= 8) {
        rec.suggestedTiers = {"light", "balanced", "high"};
        rec.tierHint = "可用 tiny/base 快速预览、small/medium 均衡识别；内存 ≥ 8GB 时可尝试 large-v3-turbo。";
    } else {
        rec.suggestedTiers = {"light", "balanced"};
        rec.tierHint = "建议优先 tiny/base 或 small；medium 及以上可能较慢且占用较多内存。";
    }
#endif
    return rec;
}

std::string defaultConfigPath() {
#ifdef _WIN32
    const char *appdata = std::getenv("APPDATA");
    fs::path base = (appdata && *appdata) ? fs::u8path(appdata) / "EchoLRC" : fs::current_path() / ".echolrc";
#elif defined(__ANDROID__)
    fs::path base = fs::temp_directory_path() / "echolrc";  // Android 由 Java 层传入私有目录
#else
    const char *xdg = std::getenv("XDG_CONFIG_HOME");
    const char *home = std::getenv("HOME");
    fs::path base;
    if (xdg && *xdg) base = fs::u8path(xdg) / "echolrc";
    else if (home && *home) base = fs::u8path(home) / ".config" / "echolrc";
    else base = fs::current_path() / ".echolrc";
#endif
    return (base / "config.json").u8string();
}

std::vector<std::string> splitFormats(const std::string &csv) {
    std::vector<std::string> out;
    std::stringstream ss(csv);
    std::string item;
    while (std::getline(ss, item, ',')) {
        item = trim(item);
        std::transform(item.begin(), item.end(), item.begin(), [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
        if (item.empty()) continue;
        if (item == "all") {
            out = {"lrc", "srt", "vtt", "txt"};
            return out;
        }
        if (item == "lrc" || item == "srt" || item == "vtt" || item == "txt") {
            if (std::find(out.begin(), out.end(), item) == out.end()) out.push_back(item);
        }
    }
    return out;
}

Config loadConfig(const std::string &path, std::string *error) {
    Config config;
    std::error_code ec;
    if (!fs::exists(fs::u8path(path), ec)) return config;
    bool ok = false;
    std::string text = readTextFile(path, &ok);
    if (!ok) {
        if (error) *error = "无法读取配置: " + path;
        return config;
    }
    try {
        json j = json::parse(text);
        if (j.contains("engine") && j["engine"].is_string()) config.engine = j["engine"].get<std::string>();
        if (j.contains("language") && j["language"].is_string()) config.language = j["language"].get<std::string>();
        if (j.contains("modelDir") && j["modelDir"].is_string()) config.modelDir = j["modelDir"].get<std::string>();
        if (j.contains("outputDir") && j["outputDir"].is_string()) config.outputDir = j["outputDir"].get<std::string>();
        if (j.contains("formats") && j["formats"].is_array()) {
            config.formats.clear();
            for (const auto &f : j["formats"])
                if (f.is_string()) config.formats.push_back(f.get<std::string>());
        }
        if (j.contains("ffmpegPath") && j["ffmpegPath"].is_string()) config.ffmpegPath = j["ffmpegPath"].get<std::string>();
        if (j.contains("separationCommand") && j["separationCommand"].is_string())
            config.separationCommand = j["separationCommand"].get<std::string>();
        if (j.contains("embedMp3")) config.embedMp3 = j.value("embedMp3", false);
        if (j.contains("backup")) config.backup = j.value("backup", true);
        if (j.contains("denoise")) config.denoise = j.value("denoise", false);
        if (j.contains("normalizeLoudness")) config.normalizeLoudness = j.value("normalizeLoudness", false);
        if (j.contains("translate")) config.translate = j.value("translate", false);
        if (j.contains("useGpu")) config.useGpu = j.value("useGpu", false);
        if (j.contains("threads")) config.threads = j.value("threads", 0);
        if (j.contains("offsetSeconds")) config.offsetSeconds = j.value("offsetSeconds", 0.0);
        if (j.contains("maxSegmentChars")) config.maxSegmentChars = j.value("maxSegmentChars", 0);
    } catch (const std::exception &ex) {
        if (error) *error = std::string("配置文件解析失败: ") + ex.what();
    }
    return config;
}

bool saveConfig(const std::string &path, const Config &config, std::string *error) {
    json j;
    j["engine"] = config.engine;
    j["language"] = config.language;
    j["modelDir"] = config.modelDir;
    j["outputDir"] = config.outputDir;
    j["formats"] = config.formats;
    j["ffmpegPath"] = config.ffmpegPath;
    j["separationCommand"] = config.separationCommand;
    j["embedMp3"] = config.embedMp3;
    j["backup"] = config.backup;
    j["denoise"] = config.denoise;
    j["normalizeLoudness"] = config.normalizeLoudness;
    j["translate"] = config.translate;
    j["useGpu"] = config.useGpu;
    j["threads"] = config.threads;
    j["offsetSeconds"] = config.offsetSeconds;
    j["maxSegmentChars"] = config.maxSegmentChars;
    return writeTextFile(path, j.dump(2) + "\n", error);
}

}  // namespace echolrc
