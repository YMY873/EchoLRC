// 内置 sherpa-onnx 离线识别引擎实现：动态加载 C API（Windows / Linux / Android），
// 支持 SenseVoice、Paraformer 与 Whisper ONNX 模型（优先 INT8 量化版本）。
#include "echolrc/sherpa_engine.h"

#include <algorithm>
#include <cctype>
#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <mutex>
#include <string>
#include <vector>

#ifdef _WIN32
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#else
#include <dlfcn.h>
#include <unistd.h>
#endif

namespace echolrc {
namespace fs = std::filesystem;

namespace {

// ---- sherpa-onnx C API 结构体（与官方 c-api.h 1.10.x 对齐，仅用 C 兼容字段） ----
struct SherpaOnnxFeatureConfig {
    int32_t sample_rate;
    int32_t feature_dim;
};
struct SherpaOnnxOfflineTransducerModelConfig { const char *encoder, *decoder, *joiner; };
struct SherpaOnnxOfflineParaformerModelConfig { const char *model; };
struct SherpaOnnxOfflineNemoEncDecCtcModelConfig { const char *model; };
struct SherpaOnnxOfflineWhisperModelConfig { const char *encoder, *decoder, *language, *task; int32_t tail_paddings; };
struct SherpaOnnxOfflineTdnnModelConfig { const char *model; };
struct SherpaOnnxOfflineSenseVoiceModelConfig { const char *model, *language; int32_t use_itn; };
struct SherpaOnnxOfflineFireRedAsrModelConfig { const char *encoder, *decoder; };
struct SherpaOnnxOfflineMoonshineModelConfig { const char *preprocessor, *encoder, *uncached_decoder, *cached_decoder; };
struct SherpaOnnxOfflineModelConfig {
    SherpaOnnxOfflineTransducerModelConfig transducer{};
    SherpaOnnxOfflineParaformerModelConfig paraformer{};
    SherpaOnnxOfflineNemoEncDecCtcModelConfig nemo_ctc{};
    SherpaOnnxOfflineWhisperModelConfig whisper{};
    SherpaOnnxOfflineTdnnModelConfig tdnn{};
    const char *tokens = nullptr;
    int32_t num_threads = 1;
    int32_t debug = 0;
    const char *provider = "cpu";
    const char *model_type = nullptr;
    const char *modeling_unit = nullptr;
    const char *bpe_vocab = nullptr;
    const char *telespeech_ctc = nullptr;
    SherpaOnnxOfflineSenseVoiceModelConfig sense_voice{};
    SherpaOnnxOfflineMoonshineModelConfig moonshine{};
    SherpaOnnxOfflineFireRedAsrModelConfig fire_red_asr{};
};
struct SherpaOnnxOfflineLMConfig { const char *model; float scale; };
struct SherpaOnnxOfflineRecognizerConfig {
    SherpaOnnxFeatureConfig feat_config{};
    SherpaOnnxOfflineModelConfig model_config{};
    SherpaOnnxOfflineLMConfig lm_config{};
    const char *decoding_method = nullptr;
    int32_t max_active_paths = 4;
    const char *hotwords_file = nullptr;
    float hotwords_score = 1.5f;
    const char *rule_fsts = nullptr;
    const char *rule_fars = nullptr;
    float blank_penalty = 0.0f;
};
struct SherpaOnnxOfflineRecognizerResult {
    const char *text;
    float *timestamps;
    int32_t count;
    const char *tokens;
    const char *const *tokens_arr;
    const char *json;
    const char *lang;
    const char *emotion;
    const char *event;
};
struct SherpaOnnxOfflineRecognizer;
struct SherpaOnnxOfflineStream;

using FnCreate = const SherpaOnnxOfflineRecognizer *(*)(const SherpaOnnxOfflineRecognizerConfig *);
using FnDestroy = void (*)(const SherpaOnnxOfflineRecognizer *);
using FnCreateStream = const SherpaOnnxOfflineStream *(*)(const SherpaOnnxOfflineRecognizer *);
using FnDestroyStream = void (*)(const SherpaOnnxOfflineStream *);
using FnAccept = void (*)(const SherpaOnnxOfflineStream *, int32_t, const float *, int32_t);
using FnDecode = void (*)(const SherpaOnnxOfflineRecognizer *, const SherpaOnnxOfflineStream *);
using FnResult = const SherpaOnnxOfflineRecognizerResult *(*)(const SherpaOnnxOfflineStream *);
using FnDestroyResult = void (*)(const SherpaOnnxOfflineRecognizerResult *);

#ifdef _WIN32
using LibHandle = HMODULE;
LibHandle openLib(const std::wstring &path, std::string *error) {
    HMODULE h = LoadLibraryExW(path.c_str(), nullptr, LOAD_WITH_ALTERED_SEARCH_PATH);
    if (!h) *error = "LoadLibrary 失败（错误码 " + std::to_string(GetLastError()) + "）: " + fs::path(path).u8string();
    return h;
}
template <typename T>
T getSym(HMODULE lib, const char *name, std::string *error) {
    FARPROC p = GetProcAddress(lib, name);
    if (!p) *error = std::string("缺少符号 ") + name;
    return reinterpret_cast<T>(p);
}
#else
using LibHandle = void *;
LibHandle openLib(const std::string &path, std::string *error) {
#ifdef __ANDROID__
    // Android：sherpa 库由 NativeCore 的 System.loadLibrary 预加载，优先复用已加载的库句柄（裸库名在应用私有 nativeLibraryDir 下普通 dlopen 可能找不到）。
    void *loaded = dlopen(path.c_str(), RTLD_NOW | RTLD_NOLOAD);
    if (loaded) return loaded;
#endif
    void *h = dlopen(path.c_str(), RTLD_NOW | RTLD_LOCAL);
    if (!h) {
        const char *e = dlerror();
        *error = std::string("dlopen 失败: ") + (e ? e : "?") + " (" + path + ")";
    }
    return h;
}
template <typename T>
T getSym(void *lib, const char *name, std::string *error) {
    void *p = dlsym(lib, name);
    if (!p) *error = std::string("缺少符号 ") + name;
    return reinterpret_cast<T>(p);
}
#endif

struct Api {
    LibHandle lib = nullptr;
    FnCreate create = nullptr;
    FnDestroy destroy = nullptr;
    FnCreateStream createStream = nullptr;
    FnDestroyStream destroyStream = nullptr;
    FnAccept accept = nullptr;
    FnDecode decode = nullptr;
    FnResult result = nullptr;
    FnDestroyResult destroyResult = nullptr;
};

Api g_api;
std::once_flag g_init;
std::string g_loadError;

std::string lower(std::string s) {
    std::transform(s.begin(), s.end(), s.begin(), [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
    return s;
}

bool endsWith(const std::string &s, const std::string &suffix) {
    return s.size() >= suffix.size() && s.compare(s.size() - suffix.size(), suffix.size(), suffix) == 0;
}

fs::path exeDir() {
#ifdef _WIN32
    std::vector<wchar_t> buf(32768);
    DWORD n = GetModuleFileNameW(nullptr, buf.data(), static_cast<DWORD>(buf.size()));
    if (n > 0 && n < buf.size()) return fs::path(std::wstring(buf.data(), n)).parent_path();
#elif defined(__ANDROID__)
    // Android 由 Java 传入模型到应用私有目录；运行库由 JNI 进程的 loader namespace 提供
    return {};
#else
    std::error_code ec;
    fs::path p = fs::read_symlink("/proc/self/exe", ec);
    if (!ec) return p.parent_path();
#endif
    return fs::current_path();
}

std::string findSherpaLib(std::string *error) {
    std::vector<std::string> candidates;
    if (const char *explicitPath = std::getenv("ECHOLRC_SHERPA_LIB"); explicitPath && *explicitPath) {
        candidates.push_back(explicitPath);
    }
#ifdef _WIN32
    const fs::path base = exeDir();
    const fs::path dirs[] = {base / "engines" / "sherpa-onnx" / "lib", base / "engines" / "sherpa" / "lib",
                             base / "engines" / "sherpa-onnx", base / "models" / "sherpa"};
    for (const auto &d : dirs) {
        candidates.push_back((d / "sherpa-onnx-c-api.dll").u8string());
        candidates.push_back((d / "libsherpa-onnx-c-api.dll").u8string());
    }
    for (const auto &c : candidates) {
        std::error_code ec;
        if (fs::exists(fs::u8path(c), ec)) return c;
    }
    if (error) {
        for (const auto &c : candidates) *error += c + " ";
    }
    return {};
#else
    // Android 与 Linux：可执行文件旁的 engines 目录 + 系统库名 dlopen 兜底
    const fs::path base = exeDir();
    const fs::path rels[] = {base / "engines" / "sherpa-onnx" / "lib", base / "engines" / "sherpa" / "lib",
                             base / "engines" / "sherpa-onnx", base / "../lib/echolrc/sherpa-onnx",
                             fs::u8path("/usr/lib/echolrc/sherpa-onnx")};
    for (const auto &d : rels) {
        if (d.empty()) continue;
        candidates.push_back((d / "libsherpa-onnx-c-api.so").u8string());
    }
    candidates.push_back("libsherpa-onnx-c-api.so");  // 依赖链接器搜索路径（Android nativeLibraryDir 等）
    for (const auto &c : candidates) {
        fs::path p = fs::u8path(c);
        if (p.is_absolute()) {
            std::error_code ec;
            if (fs::exists(p, ec)) return c;
        }
    }
    // 绝对路径都未命中：返回裸库名让 dlopen 走系统/应用搜索路径
    return "libsherpa-onnx-c-api.so";
#endif
}

bool initApi(std::string *error) {
    std::call_once(g_init, []() {
        std::string e;
        std::string libPath = findSherpaLib(&e);
        if (libPath.empty()) {
            g_loadError = "未找到 sherpa-onnx 运行库（libsherpa-onnx-c-api）；已查找: " + e;
            return;
        }
#ifdef _WIN32
        g_api.lib = openLib(fs::u8path(libPath).wstring(), &e);
#else
        // 先以 RTLD_GLOBAL 预加载 onnxruntime，避免部分环境缺失 RPATH 时找不到依赖
        {
            const fs::path libDir = fs::u8path(libPath).has_parent_path()
                                        ? fs::u8path(libPath).parent_path()
                                        : fs::path();
            std::string ortErr;
#ifdef __ANDROID__
            LibHandle ort = openLib(libDir.empty() ? std::string("libonnxruntime.so")
                                                   : (libDir / "libonnxruntime.so").u8string(), &ortErr);
#else
            if (!libDir.empty()) {
                // 仅在同一目录存在时预加载；不存在则交给系统搜索路径
                LibHandle ort = openLib((libDir / "libonnxruntime.so").u8string(), &ortErr);
                (void)ort;
            }
#endif
            (void)ortErr;
        }
        g_api.lib = openLib(libPath, &e);
#endif
        if (!g_api.lib) {
            g_loadError = e;
            return;
        }
        g_api.create = getSym<FnCreate>(g_api.lib, "SherpaOnnxCreateOfflineRecognizer", &e);
        if (!g_api.create) { g_loadError = e; return; }
        g_api.destroy = getSym<FnDestroy>(g_api.lib, "SherpaOnnxDestroyOfflineRecognizer", &e);
        g_api.createStream = getSym<FnCreateStream>(g_api.lib, "SherpaOnnxCreateOfflineStream", &e);
        g_api.destroyStream = getSym<FnDestroyStream>(g_api.lib, "SherpaOnnxDestroyOfflineStream", &e);
        g_api.accept = getSym<FnAccept>(g_api.lib, "SherpaOnnxAcceptWaveformOffline", &e);
        g_api.decode = getSym<FnDecode>(g_api.lib, "SherpaOnnxDecodeOfflineStream", &e);
        g_api.result = getSym<FnResult>(g_api.lib, "SherpaOnnxGetOfflineStreamResult", &e);
        g_api.destroyResult = getSym<FnDestroyResult>(g_api.lib, "SherpaOnnxDestroyOfflineRecognizerResult", &e);
    });
    if (!g_loadError.empty()) {
        if (error) *error = g_loadError;
        return false;
    }
    return true;
}

std::string sherpaModelsRoot() {
    const fs::path base = exeDir();
#ifdef _WIN32
    return (base / "models" / "sherpa").u8string();
#else
    for (const fs::path &p : {base / "models" / "sherpa", base / "resources" / "models" / "sherpa",
                              base / "../share/echolrc/models/sherpa"}) {
        std::error_code ec;
        if (fs::is_directory(p, ec)) return p.u8string();
    }
    return "/usr/share/echolrc/models/sherpa";
#endif
}

struct ModelLayout {
    enum Kind { Unknown, SenseVoice, Paraformer, Whisper } kind = Unknown;
    fs::path dir;
    std::string model;
    std::string encoder;
    std::string decoder;
    std::string tokens;
    bool int8 = false;
};

ModelLayout resolveLayout(const std::string &modelPath) {
    ModelLayout layout;
    std::error_code ec;
    if (modelPath.empty()) return layout;
    fs::path p = fs::u8path(modelPath);
    if (!fs::exists(p, ec)) {
        // 允许传内置模型短名（sense-voice / paraformer-zh / whisper-base）或相对名
        const fs::path root = fs::u8path(sherpaModelsRoot());
        const std::string name = fs::u8path(modelPath).filename().u8string();
        for (const fs::path &cand : {p, root / fs::u8path(modelPath), root / fs::u8path(name),
                                     fs::path("resources") / "models" / "sherpa" / fs::u8path(name)}) {
            if (fs::exists(cand, ec)) { p = cand; break; }
        }
    }
    if (!fs::exists(p, ec)) return layout;
    if (fs::is_regular_file(p, ec)) p = p.parent_path();
    layout.dir = p;
    const std::string dirName = lower(p.filename().u8string());
    if (const fs::path tokens = p / "tokens.txt"; fs::exists(tokens, ec)) layout.tokens = tokens.u8string();
    for (const auto &name : {std::string("model.int8.onnx"), std::string("model.onnx")}) {
        const fs::path q = p / fs::u8path(name);
        if (fs::is_regular_file(q, ec) && !layout.tokens.empty()) {
            layout.model = q.u8string();
            layout.int8 = name.find("int8") != std::string::npos;
            if (dirName.find("paraformer") != std::string::npos) layout.kind = ModelLayout::Paraformer;
            else layout.kind = ModelLayout::SenseVoice;
            return layout;
        }
    }
    for (const auto &suffix : {std::string(".int8.onnx"), std::string(".onnx")}) {
        for (const auto &entry : fs::directory_iterator(p, ec)) {
            if (!entry.is_regular_file(ec)) continue;
            const std::string name = entry.path().filename().u8string();
            if (!endsWith(name, "-encoder" + suffix)) continue;
            const std::string prefix = name.substr(0, name.size() - std::strlen("-encoder") - suffix.size());
            const fs::path decoder = p / fs::u8path(prefix + "-decoder" + suffix);
            const fs::path tok = p / fs::u8path(prefix + "-tokens.txt");
            if (fs::exists(decoder, ec) && fs::exists(tok, ec)) {
                layout.kind = ModelLayout::Whisper;
                layout.encoder = entry.path().u8string();
                layout.decoder = decoder.u8string();
                layout.tokens = tok.u8string();
                layout.int8 = suffix == ".int8.onnx";
                return layout;
            }
        }
    }
    return layout;
}

// SenseVoice/Paraformer 输出整段文本，没有逐句时间戳：按标点与长度切分，并按字符数比例分配时间。
std::vector<Segment> splitTextToSegments(const std::string &rawText, double durationSeconds) {
    std::vector<Segment> out;
    std::string cleaned;
    for (unsigned char c : rawText) cleaned.push_back((c == '\r' || c == '\n' || c == '\t') ? ' ' : static_cast<char>(c));
    cleaned = trim(cleaned);
    if (cleaned.empty()) return out;
    std::vector<std::string> parts;
    std::string current;
    auto flush = [&]() {
        std::string t = trim(current);
        if (!t.empty()) parts.push_back(t);
        current.clear();
    };
    const std::string hardDelims = "。！？!?；;";
    const std::string softDelims = "，,";
    for (std::size_t i = 0; i < cleaned.size();) {
        const unsigned char c = static_cast<unsigned char>(cleaned[i]);
        const std::size_t len = c < 0x80 ? 1 : (c >> 5) == 0x6 ? 2 : (c >> 4) == 0xE ? 3 : 4;
        const std::size_t step = std::min(len, cleaned.size() - i);
        current.append(cleaned, i, step);
        const std::string piece = cleaned.substr(i, step);
        i += step;
        if (hardDelims.find(piece) != std::string::npos) { flush(); continue; }
        if (softDelims.find(piece) != std::string::npos && current.size() >= 24) { flush(); continue; }
        if (current.size() >= 72) flush();
    }
    flush();
    if (parts.empty()) parts.push_back(cleaned);
    const double totalChars = static_cast<double>(std::max<std::size_t>(1, cleaned.size()));
    const double total = durationSeconds > 0.5 ? durationSeconds : 0.0;
    double cursor = 0.0;
    for (const auto &part : parts) {
        Segment s;
        s.text = part;
        if (total > 0.0) {
            s.start = cursor;
            s.end = std::min(total, cursor + std::max(0.2, total * static_cast<double>(part.size()) / totalChars));
            if (s.end <= s.start) s.end = s.start + 0.2;
            cursor = s.end;
        } else {
            s.start = cursor;
            s.end = cursor + std::max(0.6, static_cast<double>(part.size()) * 0.18);
            cursor = s.end;
        }
        out.push_back(std::move(s));
    }
    return out;
}

}  // namespace

std::string resolveSherpaModelDir(const std::string &modelPath) { return resolveLayout(modelPath).dir.u8string(); }

TranscribeResult runSherpaEngine(const std::string &wavPath, const std::string &modelPath,
                                 const TranscribeOptions &options, ProgressFn progress, CancelFn cancel) {
    TranscribeResult result;
    result.engine = "sherpa-onnx";
    result.modelPath = modelPath;
    result.language = options.language.empty() ? "auto" : options.language;
    if (cancel && cancel()) {
        result.error = "已取消";
        result.cancelled = true;
        return result;
    }
    if (progress) progress(5, "加载内置 sherpa-onnx 引擎…");
    std::string error;
    if (!initApi(&error)) {
        result.error = "sherpa-onnx 引擎不可用：" + error;
        return result;
    }
    const ModelLayout layout = resolveLayout(modelPath);
    if (layout.kind == ModelLayout::Unknown) {
        result.error = "未找到有效的 sherpa-onnx 离线模型目录: " + modelPath +
                       "（需要 model.onnx/model.int8.onnx + tokens.txt，或 *-encoder.onnx/*-decoder.onnx/*-tokens.txt）";
        return result;
    }
    const int threads = options.threads > 0 ? options.threads : 4;
    const std::string langOption = (options.language.empty() || options.language == "auto") ? "" : options.language;
    const std::string task = options.translate ? "translate" : "transcribe";
    SherpaOnnxOfflineRecognizerConfig config;
    config.feat_config.sample_rate = 16000;
    config.feat_config.feature_dim = 80;
    config.model_config.num_threads = threads;
    config.model_config.debug = 0;
    config.model_config.provider = "cpu";
    config.model_config.tokens = layout.tokens.c_str();
    if (layout.kind == ModelLayout::SenseVoice) {
        config.model_config.sense_voice.model = layout.model.c_str();
        config.model_config.sense_voice.language = langOption.empty() ? "auto" : langOption.c_str();
        config.model_config.sense_voice.use_itn = 1;
    } else if (layout.kind == ModelLayout::Paraformer) {
        config.model_config.paraformer.model = layout.model.c_str();
    } else {
        config.model_config.whisper.encoder = layout.encoder.c_str();
        config.model_config.whisper.decoder = layout.decoder.c_str();
        config.model_config.whisper.language = langOption.empty() ? "en" : langOption.c_str();
        config.model_config.whisper.task = task.c_str();
        config.model_config.whisper.tail_paddings = 0;
    }
    if (progress) progress(12, "创建 sherpa-onnx 识别器…");
    const SherpaOnnxOfflineRecognizer *recognizer = g_api.create(&config);
    if (!recognizer) {
        result.error = "sherpa-onnx 创建识别器失败（模型文件或运行库不匹配）: " + layout.dir.u8string();
        return result;
    }
    std::vector<float> samples;
    {
        std::ifstream wf(fs::u8path(wavPath), std::ios::binary);
        if (wf) {
            char riff[12];
            wf.read(riff, 12);
            if (wf && std::memcmp(riff, "RIFF", 4) == 0) {
                while (wf) {
                    char id[4];
                    std::uint32_t sz = 0;
                    wf.read(id, 4);
                    wf.read(reinterpret_cast<char *>(&sz), 4);
                    if (!wf) break;
                    if (std::memcmp(id, "data", 4) == 0) {
                        std::vector<std::int16_t> pcm16(sz / 2);
                        wf.read(reinterpret_cast<char *>(pcm16.data()), static_cast<std::streamsize>(pcm16.size() * 2));
                        samples.reserve(pcm16.size());
                        for (std::int16_t v : pcm16) samples.push_back(static_cast<float>(v) / 32768.0f);
                        break;
                    }
                    wf.seekg(static_cast<std::streamoff>(sz + (sz & 1)), std::ios::cur);
                }
            }
        }
    }
    if (samples.size() < 1600) {
        g_api.destroy(recognizer);
        result.error = "音频有效采样不足 0.1 秒，无法识别: " + wavPath;
        return result;
    }
    if (cancel && cancel()) {
        g_api.destroy(recognizer);
        result.error = "已取消";
        result.cancelled = true;
        return result;
    }
    const char *kindText = layout.kind == ModelLayout::SenseVoice ? "SenseVoice" : layout.kind == ModelLayout::Paraformer ? "Paraformer" : "Whisper";
    if (progress) progress(25, std::string("sherpa-onnx ") + kindText + " 推理中…");
    const SherpaOnnxOfflineStream *stream = g_api.createStream(recognizer);
    if (!stream) {
        g_api.destroy(recognizer);
        result.error = "sherpa-onnx 创建识别流失败";
        return result;
    }
    g_api.accept(stream, 16000, samples.data(), static_cast<int32_t>(samples.size()));
    g_api.decode(recognizer, stream);
    const SherpaOnnxOfflineRecognizerResult *res = g_api.result(stream);
    const std::string text = res && res->text ? std::string(res->text) : std::string();
    if (res && res->lang && *res->lang) result.language = res->lang;
    else if (!langOption.empty()) result.language = langOption;
    else if (layout.kind == ModelLayout::SenseVoice) result.language = "auto";
    const std::vector<Segment> segments = splitTextToSegments(text, static_cast<double>(samples.size()) / 16000.0);
    if (res) g_api.destroyResult(res);
    g_api.destroyStream(stream);
    g_api.destroy(recognizer);
    if (cancel && cancel()) {
        result.error = "已取消";
        result.cancelled = true;
        return result;
    }
    result.segments = segments;
    result.ok = !result.segments.empty();
    result.durationSeconds = static_cast<double>(samples.size()) / 16000.0;
    result.chunkCount = 1;
    if (!result.ok) result.error = "sherpa-onnx 未识别到语音内容";
    if (progress) progress(100, "识别完成");
    return result;
}

}  // namespace echolrc
