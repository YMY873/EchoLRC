// EchoLRC Android JNI 桥接：将 libasrcore 的识别、导出与 MP3 标签能力暴露给 Java
#include "echolrc/echolrc.h"
#include "echolrc/log.hpp"

#include <jni.h>

#include <chrono>
#include <cstdio>
#include <filesystem>
#include <mutex>
#include <memory>
#include <string>
#include <vector>

using namespace echolrc;
namespace fs = std::filesystem;

namespace {

JavaVM *g_vm = nullptr;
jclass g_appLogClass = nullptr;
jmethodID g_appendNative = nullptr;
std::mutex g_sinkInitMutex;

// C++ Logger sink：把核心/FFmpeg/导出日志经 JNI 转发给 AppLog，由 Java 端统一写出到 Download。
void nativeLogSink(LogLevel level, const std::string &category, const std::string &message) {
    if (!g_vm || !g_appLogClass || !g_appendNative) return;
    JNIEnv *env = nullptr;
    bool attached = false;
    jint status = g_vm->GetEnv(reinterpret_cast<void **>(&env), JNI_VERSION_1_6);
    if (status == JNI_EDETACHED) {
        if (g_vm->AttachCurrentThread(&env, nullptr) != JNI_OK) return;
        attached = true;
    } else if (status != JNI_OK) {
        return;
    }
    jstring jcat = env->NewStringUTF(category.c_str());
    jstring jmsg = env->NewStringUTF(message.c_str());
    if (jcat && jmsg) {
        env->CallStaticVoidMethod(g_appLogClass, g_appendNative, static_cast<jint>(level), jcat, jmsg);
    }
    if (jcat) env->DeleteLocalRef(jcat);
    if (jmsg) env->DeleteLocalRef(jmsg);
    if (env->ExceptionCheck()) env->ExceptionClear();
    if (attached) g_vm->DetachCurrentThread();
}

std::string jstringToStd(JNIEnv *env, jstring value) {
    if (!value) return {};
    const char *chars = env->GetStringUTFChars(value, nullptr);
    std::string out = chars ? chars : "";
    if (chars) env->ReleaseStringUTFChars(value, chars);
    return out;
}

jstring stdToJstring(JNIEnv *env, const std::string &value) {
    return env->NewStringUTF(value.c_str());
}

std::string jsonEscape(const std::string &s) {
    std::string out;
    out.reserve(s.size() + 8);
    for (unsigned char c : s) {
        switch (c) {
            case '"': out += "\\\""; break;
            case '\\': out += "\\\\"; break;
            case '\n': out += "\\n"; break;
            case '\r': out += "\\r"; break;
            case '\t': out += "\\t"; break;
            default:
                if (c < 0x20) {
                    char buf[8];
                    std::snprintf(buf, sizeof(buf), "\\u%04x", c);
                    out += buf;
                } else {
                    out.push_back(static_cast<char>(c));
                }
        }
    }
    return out;
}

struct ProgressContext {
    JNIEnv *env = nullptr;
    jobject callback = nullptr;
    jmethodID onProgress = nullptr;
    jmethodID onSegment = nullptr;
};

void emitProgress(JNIEnv *env, jobject callback, jmethodID method, int percent, const std::string &message) {
    if (!callback || !method) return;
    jstring jmsg = stdToJstring(env, message);
    env->CallVoidMethod(callback, method, static_cast<jint>(percent), jmsg);
    env->DeleteLocalRef(jmsg);
    if (env->ExceptionCheck()) env->ExceptionClear();
}

}  // namespace

extern "C" JNIEXPORT jstring JNICALL Java_com_lymemm_echolrc_NativeCore_transcribeWav(
    JNIEnv *env, jclass, jstring jwav, jstring jmodel, jstring jlanguage, jint jthreads, jboolean juseGpu,
    jint jmaxChars, jdouble joffset, jobject callback) {
    const std::string wavPath = jstringToStd(env, jwav);
    const std::string modelPath = jstringToStd(env, jmodel);
    const std::string language = jstringToStd(env, jlanguage);

    TranscribeOptions opt;
    opt.engine = "whisper.cpp";
    opt.modelPath = modelPath;
    opt.language = language.empty() ? "auto" : language;
    opt.threads = static_cast<int>(jthreads);
    opt.useGpu = juseGpu;
    opt.maxSegmentChars = static_cast<int>(jmaxChars);
    opt.offsetSeconds = static_cast<double>(joffset);
    opt.denoise = false;
    opt.normalizeLoudness = false;

    jmethodID onProgress = nullptr;
    if (callback) {
        jclass cls = env->GetObjectClass(callback);
        onProgress = env->GetMethodID(cls, "onProgress", "(ILjava/lang/String;)V");
        env->DeleteLocalRef(cls);
        if (env->ExceptionCheck()) {
            env->ExceptionClear();
            onProgress = nullptr;
        }
    }

    auto started = std::chrono::steady_clock::now();
    TranscribeResult tr = transcribeStandardWav(
        wavPath, opt,
        [&](int percent, const std::string &message) {
            if (callback) emitProgress(env, callback, onProgress, percent, message);
        },
        []() { return false; });
    const double elapsed = std::chrono::duration<double>(std::chrono::steady_clock::now() - started).count();

    std::string json = "{\"ok\":" + std::string(tr.ok ? "true" : "false");
    json += ",\"error\":\"" + jsonEscape(tr.error) + "\"";
    json += ",\"duration\":" + std::to_string(tr.durationSeconds);
    json += ",\"elapsed\":" + std::to_string(elapsed);
    json += ",\"language\":\"" + jsonEscape(tr.language) + "\"";
    json += ",\"engine\":\"" + jsonEscape(tr.engine) + "\"";
    json += ",\"segments\":[";
    bool first = true;
    for (const auto &seg : tr.segments) {
        if (!first) json += ",";
        first = false;
        char buf[128];
        std::snprintf(buf, sizeof(buf), "{\"start\":%.3f,\"end\":%.3f,\"text\":\"", seg.start, seg.end);
        json += buf;
        json += jsonEscape(seg.text);
        json += "\"}";
    }
    json += "]}";
    return stdToJstring(env, json);
}

extern "C" JNIEXPORT jstring JNICALL Java_com_lymemm_echolrc_NativeCore_exportFormats(
    JNIEnv *env, jclass, jstring jlrcText, jstring jaudioName, jstring joutDir, jstring jformatsCsv, jdouble joffset) {
    const std::string lrcText = jstringToStd(env, jlrcText);
    const std::string audioName = jstringToStd(env, jaudioName);
    const std::string outDir = jstringToStd(env, joutDir);
    const std::string csv = jstringToStd(env, jformatsCsv);
    const double offset = static_cast<double>(joffset);

    auto segments = parseLrc(lrcText);
    // 如果传入的是整体偏移后的文本，通常再应用 offset 为 0；此处仅按原样转换（时间轴由 Java 改写过）
    (void)offset;
    ExportOptions eo;
    eo.outputDir = outDir;
    eo.formats = splitFormats(csv);
    if (eo.formats.empty()) eo.formats = {"lrc", "srt", "vtt", "txt"};
    eo.baseName = fs::u8path(audioName).stem().u8string();
    std::string baseTitle = eo.baseName.empty() ? "transcript" : eo.baseName;
    eo.metadata.title = baseTitle;

    std::error_code ec;
    fs::create_directories(fs::u8path(outDir), ec);
    if (segments.empty()) {
        return stdToJstring(env, "{\"ok\":false,\"error\":\"没有可导出的时间轴歌词\",\"files\":[]}");
    }
    ExportResult r = exportOutputs(audioName.empty() ? (fs::u8path(outDir) / "transcript").u8string() : audioName, segments, eo);
    // exportOutputs 以 audioPath 的 stem 为 base（audioName 可能是原始文件名），确保文件写出到 outDir
    std::string json = "{\"ok\":" + std::string(r.ok ? "true" : "false");
    json += ",\"error\":\"" + jsonEscape(r.error) + "\",\"files\":[";
    for (std::size_t i = 0; i < r.files.size(); ++i) {
        if (i) json += ",";
        json += "\"" + jsonEscape(r.files[i]) + "\"";
    }
    json += "]}";
    return stdToJstring(env, json);
}

extern "C" JNIEXPORT jstring JNICALL Java_com_lymemm_echolrc_NativeCore_writeMp3Lyrics(
    JNIEnv *env, jclass, jstring jmp3Path, jstring jlrcText, jboolean jbackup) {
    const std::string mp3 = jstringToStd(env, jmp3Path);
    const std::string lrc = jstringToStd(env, jlrcText);
    auto segments = parseLrc(lrc);
    if (segments.empty()) {
        return stdToJstring(env, "{\"ok\":false,\"error\":\"LRC 中没有可解析的时间轴歌词\"}");
    }
    LrcMetadata meta = parseLrcMetadata(lrc);
    if (meta.title.empty()) meta.title = fs::u8path(mp3).stem().u8string();
    std::string err;
    bool ok = writeMp3Lyrics(mp3, segments, meta, jbackup, &err);
    return stdToJstring(env, std::string("{\"ok\":") + (ok ? "true" : "false") + ",\"error\":\"" + jsonEscape(err) + "\"}");
}

extern "C" JNIEXPORT jstring JNICALL Java_com_lymemm_echolrc_NativeCore_readMp3Lyrics(JNIEnv *env, jclass, jstring jmp3Path) {
    const std::string mp3 = jstringToStd(env, jmp3Path);
    std::string err;
    EmbeddedLyrics lyr = readMp3Lyrics(mp3, &err);
    std::string json = "{\"hasUslt\":" + std::string(lyr.hasUslt ? "true" : "false");
    json += ",\"hasSylt\":" + std::string(lyr.hasSylt ? "true" : "false");
    json += ",\"usltText\":\"" + jsonEscape(lyr.usltText) + "\"";
    json += ",\"syltCount\":" + std::to_string(lyr.syltSegments.size());
    json += ",\"error\":\"" + jsonEscape(err) + "\"}";
    return stdToJstring(env, json);
}

extern "C" JNIEXPORT jstring JNICALL Java_com_lymemm_echolrc_NativeCore_diagnostics(JNIEnv *env, jclass) {
    Diagnostics d = diagnostics();
    std::string json = "{\"version\":\"" + jsonEscape(d.version) + "\"";
    json += ",\"platform\":\"" + jsonEscape(d.platform) + "\"";
    json += ",\"whisperEnabled\":" + std::string(d.whisperEnabled ? "true" : "false");
    json += ",\"taglibEnabled\":" + std::string(d.taglibEnabled ? "true" : "false");
    json += ",\"cpuThreads\":" + std::to_string(d.cpuThreads);
    json += "}";
    return stdToJstring(env, json);
}

extern "C" JNIEXPORT void JNICALL Java_com_lymemm_echolrc_NativeCore_setLogSink(JNIEnv *env, jclass) {
    std::lock_guard<std::mutex> lock(g_sinkInitMutex);
    if (!g_appLogClass || !g_appendNative) {
        // 兜底：JNI_OnLoad 在个别 ROM 上可能找不到应用类；此时再试一次
        jclass cls = env->FindClass("com/lymemm/echolrc/AppLog");
        if (cls) {
            g_appLogClass = static_cast<jclass>(env->NewGlobalRef(cls));
            g_appendNative = env->GetStaticMethodID(cls, "appendNative", "(ILjava/lang/String;Ljava/lang/String;)V");
            env->DeleteLocalRef(cls);
            if (env->ExceptionCheck()) {
                env->ExceptionClear();
                g_appendNative = nullptr;
            }
        }
    }
    Logger::instance().setSink(&nativeLogSink);
}

extern "C" JNIEXPORT jint JNICALL JNI_OnLoad(JavaVM *vm, void *) {
    g_vm = vm;
    JNIEnv *env = nullptr;
    if (vm->GetEnv(reinterpret_cast<void **>(&env), JNI_VERSION_1_6) == JNI_OK) {
        jclass cls = env->FindClass("com/lymemm/echolrc/AppLog");
        if (cls) {
            g_appLogClass = static_cast<jclass>(env->NewGlobalRef(cls));
            g_appendNative = env->GetStaticMethodID(cls, "appendNative", "(ILjava/lang/String;Ljava/lang/String;)V");
            env->DeleteLocalRef(cls);
            if (env->ExceptionCheck()) {
                env->ExceptionClear();
                g_appendNative = nullptr;
            }
        }
    }
    return JNI_VERSION_1_6;
}
