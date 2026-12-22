// 语音识别管线：FFmpeg 标准化 → 可选人声分离/降噪 → 分块 → whisper.cpp → 时间轴校正
#include "echolrc/echolrc.h"
#include "echolrc/log.hpp"

#include "transcribe_internal.h"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdlib>
#include <filesystem>
#include <mutex>
#include <sstream>
#include <thread>
#include <atomic>
#include <fstream>
#include <cstring>
#include <cstdint>
#include <cstdio>

#ifdef ECHOLRC_HAVE_JSON
#include "nlohmann/json.hpp"
#endif

#ifdef _WIN32
#include <windows.h>
#else
#include <unistd.h>
#endif

#ifdef ECHOLRC_HAVE_WHISPER
#include "whisper.h"
#endif

namespace echolrc {

namespace fs = std::filesystem;

bool hasWhisperSupport() {
#ifdef ECHOLRC_HAVE_WHISPER
    return true;
#else
    return false;
#endif
}

namespace {

// 全局互斥：whisper.cpp 同一模型的并发上下文初始化成本高，任务队列已串行，这里仅保护回调状态
std::mutex g_whisperMutex;

constexpr double kChunkSeconds = 300.0;  // 5 分钟分块，避免长音频漂移与内存膨胀

std::string formatTimestamp(double seconds) {
    char buf[64];
    int total = static_cast<int>(std::floor(seconds));
    std::snprintf(buf, sizeof(buf), "%02d:%02d:%02d", total / 3600, (total / 60) % 60, total % 60);
    return buf;
}

}  // namespace

double wavDurationSeconds(const std::string &wavPath);

// ------------------------------------------------------------------ FFmpeg 预处理
namespace {

struct PreparedAudio {
    std::string wavPath;
    double duration = 0.0;
    bool ok = false;
    std::string error;
    bool tempDir = false;
};

bool runFfmpegToWav(const std::string &ffmpeg, const std::string &input, const std::string &output,
                    const TranscribeOptions &options, double start = -1.0, double length = -1.0) {
    std::vector<std::string> args = {ffmpeg, "-hide_banner", "-nostdin", "-loglevel", "error", "-y"};
    if (start >= 0.0) args.insert(args.end(), {"-ss", std::to_string(start)});
    args.insert(args.end(), {"-i", input});
    if (length > 0.0) args.insert(args.end(), {"-t", std::to_string(length)});
    if (options.denoise) args.insert(args.end(), {"-af", "afftdn=nf=-25"});
    if (options.normalizeLoudness) args.insert(args.end(), {"-af", "loudnorm=I=-16:TP=-1.5:LRA=11"});
    args.insert(args.end(), {"-vn", "-map_metadata", "-1", "-ac", "1", "-ar", "16000", "-sample_fmt", "s16", "-c:a",
                             "pcm_s16le", "-f", "wav", output});
    ProcessResult r = runProcessArgs(args);
    std::string command;
    for (const auto &s : args) command += (command.empty() ? "" : " ") + s;
    logDebug("ffmpeg", "执行: " + command);
    if (r.exitCode != 0) {
        logError("ffmpeg", "退出码 " + std::to_string(r.exitCode) + "，输出: " + r.output);
    } else {
        logDebug("ffmpeg", "退出码 0");
    }
    return r.exitCode == 0;
}

PreparedAudio prepareAudio(const std::string &audioPath, const TranscribeOptions &options, ProgressFn &progress, CancelFn &cancel) {
    PreparedAudio prep;
    std::error_code ec;
    if (!fs::exists(fs::u8path(audioPath), ec)) {
        prep.error = "音频文件不存在: " + audioPath;
        logError("transcribe", prep.error);
        return prep;
    }
    const std::string ffmpeg = options.ffmpegPath.empty() ? findFfmpeg() : options.ffmpegPath;
    if (ffmpeg.empty()) {
        prep.error = "未找到 FFmpeg。请安装 FFmpeg 并加入 PATH，或在配置中设置 ffmpegPath。";
        logError("transcribe", prep.error);
        return prep;
    }
    // 临时目录：系统临时目录下的 echolrc-<pid>-<time>
    fs::path baseTmp = fs::temp_directory_path(ec);
    fs::path tmpRoot = baseTmp / ("echolrc-" + std::to_string(static_cast<long long>(
#ifdef _WIN32
        GetCurrentProcessId()
#else
        getpid()
#endif
        )) + "-" + std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()));
    fs::create_directories(tmpRoot, ec);
    if (!fs::exists(tmpRoot)) {
        // 某些沙箱环境禁止在系统 TEMP 建目录：退回工作目录
        std::error_code ec2;
        tmpRoot = fs::current_path(ec2) / ("echolrc-tmp-" + std::to_string(static_cast<long long>(
#ifdef _WIN32
            GetCurrentProcessId()
#else
            getpid()
#endif
            )));
        fs::create_directories(tmpRoot, ec2);
        ec = ec2;
    }
    prep.tempDir = true;
    logDebug("transcribe", "临时目录: " + tmpRoot.u8string() + "；FFmpeg: " + ffmpeg);

    std::string sourceForAsr = audioPath;

    // 可选高级模块：人声分离（用户自定义本地命令，{input}/{output} 占位符）
    if (!options.separationCommand.empty()) {
        if (progress) progress(4, "正在执行本地人声分离…");
        std::string sepOut = (tmpRoot / "separated.wav").u8string();
        std::string cmd = options.separationCommand;
        auto replaceAll = [](std::string &s, const std::string &from, const std::string &to) {
            std::size_t pos = 0;
            while ((pos = s.find(from, pos)) != std::string::npos) {
                s.replace(pos, from.size(), to);
                pos += to.size();
            }
        };
        replaceAll(cmd, "{input}", audioPath);
        replaceAll(cmd, "{output}", sepOut);
#ifdef _WIN32
        ProcessResult r = runProcessArgs({"cmd.exe", "/d", "/s", "/c", cmd});
#else
        ProcessResult r = runProcessArgs({"/bin/sh", "-c", cmd});
#endif
        if (r.exitCode == 0 && fs::exists(fs::u8path(sepOut), ec)) {
            sourceForAsr = sepOut;
        } else {
            logWarn("transcribe", "人声分离命令失败（退出码 " + std::to_string(r.exitCode) + "），改为直接使用原音频");
            if (progress) progress(5, "人声分离命令失败，改为直接使用原音频");
        }
        if (cancel && cancel()) {
            prep.error = "已取消";
            return prep;
        }
    }

    std::string fullWav = (tmpRoot / "full.wav").u8string();
    if (progress) progress(8, "正在用 FFmpeg 标准化音频（16kHz 单声道 16bit PCM）…");
    if (!runFfmpegToWav(ffmpeg, sourceForAsr, fullWav, options)) {
        prep.error = "FFmpeg 音频解码失败（文件可能损坏或格式不受支持）";
        logError("transcribe", prep.error + "；输入: " + audioPath);
        return prep;
    }
    prep.wavPath = fullWav;
    prep.duration = wavDurationSeconds(fullWav);
    prep.ok = true;
    logInfo("transcribe", "音频标准化完成，时长 " + std::to_string(prep.duration) + "s；输入: " + audioPath);
    return prep;
}

// 在运行 whisper 前将 WAV 裁剪为分块 WAV，避免长音频单次解码内存过大，并实现全局时间戳校准
TranscribeResult transcribePrepared(const PreparedAudio &prep, const TranscribeOptions &options, ProgressFn progress,
                                    CancelFn cancel) {
    TranscribeResult result;
    result.engine = options.engine.empty() ? "whisper.cpp" : options.engine;
    result.modelPath = options.modelPath;
    result.language = options.language.empty() ? "auto" : options.language;
    result.durationSeconds = prep.duration;
    logInfo("transcribe", "开始识别：engine=" + result.engine + "，language=" + result.language +
                              "，model=" + options.modelPath + "，useGpu=" + (options.useGpu ? "true" : "false"));
    auto started = std::chrono::steady_clock::now();

    bool engineOk = true;
    Engine engineType = parseEngine(options.engine, &engineOk);
    if (!engineOk) {
        result.error = "未知的识别引擎: " + options.engine;
        logError("transcribe", result.error);
        return result;
    }

    std::vector<Segment> allSegments;

    if (engineType == Engine::WhisperCpp) {
        if (!hasWhisperSupport()) {
            result.error = "构建时未启用 whisper.cpp（ECHOLRC_WITH_WHISPER=OFF）";
            logError("transcribe", result.error);
            return result;
        }
        if (options.modelPath.empty() || !fs::exists(fs::u8path(options.modelPath))) {
            result.error = "模型文件不存在: " + options.modelPath + "。请导入 ggml-*.bin 模型。";
            logError("transcribe", result.error);
            return result;
        }
        const double total = prep.duration > 0.0 ? prep.duration : 1.0;
        const int chunks = std::max(1, static_cast<int>(std::ceil(total / kChunkSeconds)));
        result.chunkCount = chunks;
        const std::string ffmpeg = options.ffmpegPath.empty() ? findFfmpeg() : options.ffmpegPath;

        for (int chunk = 0; chunk < chunks; ++chunk) {
            if (cancel && cancel()) {
                result.error = "已取消";
                result.cancelled = true;
                return result;
            }
            const double chunkStart = chunk * kChunkSeconds;
            const double chunkLength = std::min(kChunkSeconds, total - chunkStart);
            std::string chunkWav;
            if (chunks == 1) {
                chunkWav = prep.wavPath;
            } else {
                fs::path tmp = fs::path(prep.wavPath).parent_path() / ("chunk_" + std::to_string(chunk) + ".wav");
                TranscribeOptions chunkOpts = options;
                chunkOpts.denoise = false;  // 已在整段预处理时应用
                chunkOpts.normalizeLoudness = false;
                if (!runFfmpegToWav(ffmpeg, prep.wavPath, tmp.u8string(), chunkOpts, chunkStart, chunkLength)) {
                    result.error = "分块裁剪失败（FFmpeg）";
                    logError("transcribe", result.error + "；分块 " + std::to_string(chunk) + "/" + std::to_string(chunks));
                    return result;
                }
                // 切块 WAV 的时长
                chunkWav = tmp.u8string();
            }
            if (cancel && cancel()) {
                result.error = "已取消";
                result.cancelled = true;
                return result;
            }
            auto chunkProgress = [&](int percent, const std::string &message) {
                if (!progress) return;
                const double overall = (static_cast<double>(chunk) + std::max(0, std::min(100, percent)) / 100.0) /
                                       static_cast<double>(chunks) * 100.0;
                progress(std::max(10, std::min(99, static_cast<int>(overall))), message);
            };
            TranscribeResult partial = runWhisperEngine(chunkWav, options.modelPath, options, chunkProgress, cancel);
            if (!partial.ok) {
                if (partial.cancelled) {
                    result.cancelled = true;
                    result.error = "已取消";
                    return result;
                }
                result.error = partial.error;
                logError("transcribe", "whisper.cpp 识别失败：" + result.error);
                return result;
            }
            for (auto seg : partial.segments) {
                seg.start += chunkStart;
                seg.end += chunkStart;
                allSegments.push_back(seg);
            }
        }
    } else {
        result.chunkCount = 1;
        TranscribeResult partial = runExternalEngine(prep.wavPath, options, engineType, progress, cancel);
        if (!partial.ok) {
            result.error = partial.error;
            result.cancelled = partial.cancelled;
            logError("transcribe", "外部引擎识别失败：" + result.error);
            return result;
        }
        allSegments = partial.segments;
    }

    // 时间轴校正
    for (auto &seg : allSegments) {
        seg.start += options.offsetSeconds;
        seg.end += options.offsetSeconds;
    }
    if (options.maxSegmentChars > 0) allSegments = splitLongSegments(allSegments, static_cast<std::size_t>(options.maxSegmentChars));
    normalizeSegments(allSegments, result.durationSeconds > 0 ? result.durationSeconds + std::max(0.0, options.offsetSeconds) : 0.0);
    result.segments = std::move(allSegments);
    result.ok = true;
    result.elapsedSeconds = std::chrono::duration<double>(std::chrono::steady_clock::now() - started).count();
    logInfo("transcribe", "识别完成：engine=" + (result.engine.empty() ? options.engine : result.engine) +
                              "，language=" + result.language + "，分块=" + std::to_string(result.chunkCount) +
                              "，分段=" + std::to_string(result.segments.size()) + "，耗时=" +
                              std::to_string(result.elapsedSeconds) + "s");
    if (progress) progress(100, "识别完成");
    return result;
}

}  // namespace

TranscribeResult transcribeStandardWav(const std::string &wavPath, const TranscribeOptions &options, ProgressFn progress,
                                       CancelFn cancel) {
    PreparedAudio prep;
    std::error_code ec;
    if (!fs::exists(fs::u8path(wavPath), ec)) {
        TranscribeResult r;
        r.error = "WAV 文件不存在: " + wavPath;
        logError("transcribe", r.error);
        return r;
    }
    prep.wavPath = wavPath;
    prep.duration = wavDurationSeconds(wavPath);
    prep.ok = true;
    return transcribePrepared(prep, options, progress, cancel);
}

TranscribeResult transcribeFile(const std::string &audioPath, const TranscribeOptions &options, ProgressFn progress,
                                CancelFn cancel) {
    if (cancel && cancel()) {
        TranscribeResult r;
        r.error = "已取消";
        r.cancelled = true;
        return r;
    }
    if (progress) progress(2, "准备音频…");
    PreparedAudio prep = prepareAudio(audioPath, options, progress, cancel);
    TranscribeResult result;
    if (!prep.ok) {
        result.error = prep.error;
        result.cancelled = (prep.error == "已取消");
        if (result.cancelled) logInfo("transcribe", "识别已取消");
        return result;
    }
    result = transcribePrepared(prep, options, progress, cancel);
    if (prep.tempDir) {
        std::error_code ignore;
        fs::remove_all(fs::path(prep.wavPath).parent_path(), ignore);
    }
    return result;
}

// ------------------------------------------------------------------ whisper.cpp
#ifdef ECHOLRC_HAVE_WHISPER
namespace {

struct WhisperProgressState {
    ProgressFn *progress = nullptr;
    std::mutex mutex;
};

void onWhisperProgress(struct whisper_context * /*ctx*/, struct whisper_state * /*state*/, int progress, void *userData) {
    auto *st = static_cast<WhisperProgressState *>(userData);
    if (!st || !st->progress || !*st->progress) return;
    // whisper.cpp 的进度按编码器位置给出（0~100），映射到 10~97 区间
    int mapped = 10 + static_cast<int>(progress * 0.87);
    std::lock_guard<std::mutex> lock(st->mutex);
    (*st->progress)(std::max(10, std::min(97, mapped)), "whisper.cpp 推理中…");
}

struct CancelState {
    CancelFn *cancel = nullptr;
};

bool onWhisperAbort(void *userData) {
    auto *st = static_cast<CancelState *>(userData);
    // BUGFIX: 这里必须真正调用取消回调函数；写成 *st->cancel 只是 std::function::operator bool，
    // 对任何非空回调恒为 true，导致 whisper 的 abort_callback 总是请求中止（单文件 CLI
    // 传空 CancelFn 时侥幸正常，而 GUI/批量队列传入非空回调后 encoder 立即返回失败 -6）。
    if (st && st->cancel && *st->cancel && (*st->cancel)()) return true;
    return false;
}

}  // namespace

TranscribeResult runWhisperEngine(const std::string &wavPath, const std::string &modelPath,
                                  const TranscribeOptions &options, ProgressFn progress, CancelFn cancel) {
    TranscribeResult result;
    result.modelPath = modelPath;
    std::lock_guard<std::mutex> lock(g_whisperMutex);

    whisper_context_params cparams = whisper_context_default_params();
    cparams.use_gpu = options.useGpu;
    logInfo("whisper", "加载模型: " + modelPath);
    whisper_context *ctx = whisper_init_from_file_with_params(modelPath.c_str(), cparams);
    if (!ctx) {
        result.error = "无法加载 whisper 模型: " + modelPath + "（请确认是 ggml-*.bin 格式）";
        logError("whisper", result.error);
        return result;
    }

    whisper_full_params params = whisper_full_default_params(WHISPER_SAMPLING_BEAM_SEARCH);
    params.print_realtime = false;
    params.print_progress = false;
    params.print_timestamps = false;
    params.print_special = false;
    params.translate = options.translate;
    params.n_threads = options.threads > 0 ? options.threads : std::max(1, static_cast<int>(std::thread::hardware_concurrency()));
    params.language = (options.language.empty() || options.language == "auto") ? "auto" : options.language.c_str();
    // whisper.cpp: language="auto" enables auto detection; detect_language=true means detect-only (no transcription).
    params.detect_language = false;
    params.no_timestamps = false;
    params.token_timestamps = true;
    params.beam_search.beam_size = 5;
    params.max_len = 0;
    params.split_on_word = false;
    params.suppress_nst = true;
    logDebug("whisper", "推理参数：threads=" + std::to_string(params.n_threads) + "，language=" +
                            std::string(params.language ? params.language : "") + "，beam=5");
    if (!options.initialPrompt.empty()) params.initial_prompt = options.initialPrompt.c_str();

    WhisperProgressState progressState;
    progressState.progress = &progress;
    params.progress_callback = &onWhisperProgress;
    params.progress_callback_user_data = &progressState;
    CancelState cancelState;
    cancelState.cancel = &cancel;
    params.abort_callback = &onWhisperAbort;
    params.abort_callback_user_data = &cancelState;

    if (cancel && cancel()) {
        whisper_free(ctx);
        result.error = "已取消";
        result.cancelled = true;
        return result;
    }

    // 读取标准 WAV 的 16-bit PCM 为 float32 [-1, 1]
    std::vector<float> pcm;
    {
        std::ifstream wf(fs::u8path(wavPath), std::ios::binary);
        if (wf) {
            char riff[12]; wf.read(riff, 12);
            if (wf && std::memcmp(riff, "RIFF", 4) == 0) {
                while (wf) {
                    char id[4]; std::uint32_t sz = 0;
                    wf.read(id, 4); wf.read(reinterpret_cast<char *>(&sz), 4);
                    if (!wf) break;
                    if (std::memcmp(id, "data", 4) == 0) {
                        std::vector<std::int16_t> pcm16(sz / 2);
                        wf.read(reinterpret_cast<char *>(pcm16.data()), static_cast<std::streamsize>(pcm16.size() * 2));
                        pcm.reserve(pcm16.size());
                        for (std::int16_t v : pcm16) pcm.push_back(static_cast<float>(v) / 32768.0f);
                        break;
                    }
                    wf.seekg(static_cast<std::streamoff>(sz + (sz & 1)), std::ios::cur);
                }
            }
        }
    }
    if (pcm.size() < 1600) {
        whisper_free(ctx);
        result.error = "音频有效采样不足 0.1 秒，无法识别: " + wavPath;
        logError("whisper", result.error);
        return result;
    }

    int ret = whisper_full(ctx, params, pcm.data(), static_cast<int>(pcm.size()));
    bool zhFallback = false;
    if (ret != 0 && (options.language.empty() || options.language == "auto") && !(cancel && cancel())) {
        // whisper.cpp 自动语言检测在部分平台/短音频上可能失败（本机 Linux 实测 -3/-6）。
        // 不更换引擎：彻底丢弃失败后的 context（其内部状态可能已被破坏），重新加载同一模型，
        // 以中文（常见使用场景）显式解码。仅当用户语言为 auto 时触发。
        logWarn("whisper", "自动语言检测/解码失败（错误码 " + std::to_string(ret) + "），重新加载模型并以 zh 重试");
        whisper_free(ctx);
        params.detect_language = false;
        params.language = "zh";
        ctx = whisper_init_from_file_with_params(modelPath.c_str(), cparams);
        if (!ctx) {
            result.error = "自动语言检测失败，重新加载模型也失败: " + modelPath;
            logError("whisper", result.error);
            return result;
        }
        ret = whisper_full(ctx, params, pcm.data(), static_cast<int>(pcm.size()));
        zhFallback = (ret == 0);
    }
    if (ret != 0) {
        whisper_free(ctx);
        if (cancel && cancel()) {
            result.error = "已取消";
            result.cancelled = true;
        } else {
            result.error = "whisper.cpp 推理失败（错误码 " + std::to_string(ret) + "）。可尝试在界面上把识别语言从 auto 改为具体语言（如 zh 或 en）。";
            logError("whisper", "推理失败（错误码 " + std::to_string(ret) + "）");
        }
        return result;
    }

    const int n = whisper_full_n_segments(ctx);
    for (int i = 0; i < n; ++i) {
        const char *text = whisper_full_get_segment_text(ctx, i);
        if (!text) continue;
        Segment seg;
        seg.start = static_cast<double>(whisper_full_get_segment_t0(ctx, i)) * 0.01;  // whisper.cpp 时间单位 10ms
        seg.end = static_cast<double>(whisper_full_get_segment_t1(ctx, i)) * 0.01;
        seg.text = trim(std::string(text));
        if (!seg.text.empty()) result.segments.push_back(std::move(seg));
    }
    if (zhFallback) {
        result.language = "zh";
    } else {
        const int langId = whisper_full_lang_id(ctx);
        const char *lang = langId >= 0 ? whisper_lang_str(langId) : nullptr;
        if (lang) result.language = lang;
    }
    whisper_free(ctx);
    result.ok = true;
    logInfo("whisper", "推理完成：语言=" + result.language + "，分段=" + std::to_string(result.segments.size()));
    return result;
}
#else
TranscribeResult runWhisperEngine(const std::string &, const std::string &, const TranscribeOptions &,
                                  ProgressFn, CancelFn) {
    TranscribeResult r;
    r.error = "构建时未启用 whisper.cpp";
    return r;
}
#endif

}  // namespace echolrc
