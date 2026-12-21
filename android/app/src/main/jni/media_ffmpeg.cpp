// FFmpeg 媒体信息 JNI 桥：用 libavformat 读取本地音频时长、流信息并解码重采样为 16kHz 单声道 16bit PCM WAV
#include <jni.h>

#include <cstdio>
#include <cstdint>
#include <string>
#include <vector>

extern "C" {
#include <libavformat/avformat.h>
#include <libavcodec/avcodec.h>
#include <libavutil/channel_layout.h>
#include <libavutil/opt.h>
#include <libavutil/samplefmt.h>
#include <libswresample/swresample.h>
}

namespace {

std::string jstr(JNIEnv *env, jstring s) {
    if (!s) return {};
    const char *c = env->GetStringUTFChars(s, nullptr);
    std::string r = c ? c : "";
    if (c) env->ReleaseStringUTFChars(s, c);
    return r;
}

}  // namespace

extern "C" JNIEXPORT jstring JNICALL Java_com_lymemm_echolrc_MediaBridge_convertToWav(JNIEnv *env, jclass, jstring jinput, jstring joutput) {
    const std::string input = jstr(env, jinput);
    const std::string output = jstr(env, joutput);

    AVFormatContext *fmt = nullptr;
    if (avformat_open_input(&fmt, input.c_str(), nullptr, nullptr) < 0) {
        return env->NewStringUTF("无法打开音频文件（格式不受支持或没有访问权限）");
    }
    if (avformat_find_stream_info(fmt, nullptr) < 0) {
        avformat_close_input(&fmt);
        return env->NewStringUTF("无法解析音频流信息");
    }
    const int audioIndex = av_find_best_stream(fmt, AVMEDIA_TYPE_AUDIO, -1, -1, nullptr, 0);
    if (audioIndex < 0) {
        avformat_close_input(&fmt);
        return env->NewStringUTF("文件中没有音频流");
    }
    AVStream *stream = fmt->streams[audioIndex];
    const AVCodec *decoder = avcodec_find_decoder(stream->codecpar->codec_id);
    if (!decoder) {
        avformat_close_input(&fmt);
        return env->NewStringUTF("找不到对应的音频解码器");
    }
    AVCodecContext *codec = avcodec_alloc_context3(decoder);
    if (!codec) {
        avformat_close_input(&fmt);
        return env->NewStringUTF("内存不足");
    }
    avcodec_parameters_to_context(codec, stream->codecpar);
    if (avcodec_open2(codec, decoder, nullptr) < 0) {
        avcodec_free_context(&codec);
        avformat_close_input(&fmt);
        return env->NewStringUTF("无法打开音频解码器");
    }

    SwrContext *swr = nullptr;
    AVChannelLayout outLayout = AV_CHANNEL_LAYOUT_MONO;
    AVChannelLayout inLayout = codec->ch_layout;
    if (inLayout.nb_channels == 0) av_channel_layout_default(&inLayout, 2);
    int swrRet = swr_alloc_set_opts2(&swr, &outLayout, AV_SAMPLE_FMT_S16, 16000, &inLayout, codec->sample_fmt, codec->sample_rate, 0, nullptr);
    if (swrRet < 0 || swr_init(swr) < 0) {
        if (swr) swr_free(&swr);
        avcodec_free_context(&codec);
        avformat_close_input(&fmt);
        return env->NewStringUTF("无法初始化音频重采样（16kHz 单声道）");
    }

    // 先写 WAV 头，边解码边写入 PCM，最后回填长度
    std::vector<int16_t> pcm;
    AVPacket *pkt = av_packet_alloc();
    AVFrame *frame = av_frame_alloc();
    uint8_t *outBuf[1] = {nullptr};
    int outCap = 0;
    auto drainFrame = [&](AVFrame *f) {
        const int maxOut = swr_get_out_samples(swr, f->nb_samples);
        if (maxOut <= 0) return;
        if (maxOut > outCap) {
            av_freep(&outBuf[0]);
            outCap = maxOut;
            av_samples_alloc(outBuf, nullptr, 1, outCap, AV_SAMPLE_FMT_S16, 0);
        }
        const int converted = swr_convert(swr, outBuf, outCap, const_cast<const uint8_t **>(f->extended_data), f->nb_samples);
        if (converted > 0) {
            const int16_t *samples = reinterpret_cast<const int16_t *>(outBuf[0]);
            pcm.insert(pcm.end(), samples, samples + converted);
        }
    };

    bool ok = true;
    while (av_read_frame(fmt, pkt) >= 0) {
        if (pkt->stream_index == audioIndex) {
            if (avcodec_send_packet(codec, pkt) >= 0) {
                while (avcodec_receive_frame(codec, frame) == 0) drainFrame(frame);
            }
        }
        av_packet_unref(pkt);
    }
    avcodec_send_packet(codec, nullptr);
    while (avcodec_receive_frame(codec, frame) == 0) drainFrame(frame);
    // flush 重采样缓冲
    {
        int converted = 0;
        while ((converted = swr_convert(swr, outBuf, outCap > 0 ? outCap : 4096, nullptr, 0)) > 0) {
            const int16_t *samples = reinterpret_cast<const int16_t *>(outBuf[0]);
            pcm.insert(pcm.end(), samples, samples + converted);
        }
    }
    if (pcm.empty()) ok = false;

    if (ok) {
        FILE *f = std::fopen(output.c_str(), "wb");
        if (!f) {
            ok = false;
        } else {
            const uint32_t dataBytes = static_cast<uint32_t>(pcm.size() * 2);
            const uint32_t riffSize = 36 + dataBytes;
            auto u32 = [&](uint32_t v) { std::fwrite(&v, 4, 1, f); };
            auto u16 = [&](uint16_t v) { std::fwrite(&v, 2, 1, f); };
            std::fwrite("RIFF", 1, 4, f); u32(riffSize); std::fwrite("WAVE", 1, 4, f);
            std::fwrite("fmt ", 1, 4, f); u32(16); u16(1); u16(1); u32(16000); u32(32000); u16(2); u16(16);
            std::fwrite("data", 1, 4, f); u32(dataBytes);
            std::fwrite(pcm.data(), 2, pcm.size(), f);
            std::fclose(f);
        }
    }

    if (outBuf[0]) av_freep(&outBuf[0]);
    av_frame_free(&frame);
    av_packet_free(&pkt);
    swr_free(&swr);
    av_channel_layout_uninit(&inLayout);
    avcodec_free_context(&codec);
    avformat_close_input(&fmt);
    return env->NewStringUTF(ok ? "" : "音频解码失败（文件可能损坏或为空）");
}
