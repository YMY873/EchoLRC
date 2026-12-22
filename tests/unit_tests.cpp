// EchoLRC 核心单元测试（无第三方测试框架，返回非零表示失败）
#include "echolrc/echolrc.h"

#include <cmath>
#include <filesystem>
#include <iostream>
#include <string>
#include <vector>

using namespace echolrc;
namespace fs = std::filesystem;

namespace {

int g_failures = 0;

#define CHECK(cond)                                                                                  \
    do {                                                                                             \
        if (!(cond)) {                                                                               \
            std::cerr << "[FAIL] " << __FILE__ << ":" << __LINE__ << "  " << #cond << "\n";          \
            ++g_failures;                                                                            \
        }                                                                                            \
    } while (0)

#define CHECK_NEAR(a, b, eps) CHECK(std::fabs((a) - (b)) <= (eps))

std::vector<Segment> sample() {
    return {{0.0, 1.86, "今天天氣很好"}, {1.86, 4.34, "我們一起去公園散步吧"}, {4.34, 6.0, "Hello <world> & friends"}};
}

void testTimeFormats() {
    auto segs = sample();
    LrcMetadata meta{"Title", "Artist", "Album", "Tester"};
    std::string lrc = toLrc(segs, meta);
    CHECK(lrc.find("[ti:Title]") != std::string::npos);
    CHECK(lrc.find("[ar:Artist]") != std::string::npos);
    CHECK(lrc.find("[al:Album]") != std::string::npos);
    CHECK(lrc.find("[00:00.00]今天天氣很好") != std::string::npos);
    CHECK(lrc.find("[00:01.86]我們一起去公園散步吧") != std::string::npos);
    CHECK(lrc.find("[00:04.34]Hello <world> & friends") != std::string::npos);

    std::string srt = toSrt(segs);
    CHECK(srt.find("1\n00:00:00,000 --> 00:00:01,860\n今天天氣很好") != std::string::npos);
    CHECK(srt.find("3\n00:00:04,340 --> 00:00:06,000\nHello <world> & friends") != std::string::npos);

    std::string vtt = toVtt(segs);
    CHECK(vtt.rfind("WEBVTT\n\n", 0) == 0);
    CHECK(vtt.find("00:00:01.860 --> 00:00:04.340") != std::string::npos);
    CHECK(vtt.find("Hello &lt;world&gt; &amp; friends") != std::string::npos);

    std::string txt = toTxt(segs);
    CHECK(txt.find("今天天氣很好\n我們一起去公園散步吧\nHello <world> & friends\n") != std::string::npos);

    // 偏移（LRC [offset:] 与显式偏移）
    std::string shiftedLrc = toLrc(segs, meta, true, 0.5);
    CHECK(shiftedLrc.find("[offset:500]") != std::string::npos);
    CHECK(shiftedLrc.find("[00:00.50]") != std::string::npos);
    // 负偏移不产生负时间码
    auto neg = shiftSegments(segs, -10.0);
    CHECK(neg.front().start < 0);
    std::string negLrc = toLrc(neg);
    CHECK(negLrc.find("[-") == std::string::npos);
    CHECK(negLrc.find("[00:00.00]") != std::string::npos);
    // 超过 1 小时
    std::vector<Segment> longSeg = {{3725.4, 3727.0, "late"}};
    CHECK(toLrc(longSeg).find("[62:05.40]late") != std::string::npos);
    CHECK(toSrt(longSeg).find("01:02:05,400 --> 01:02:07,000") != std::string::npos);
}

void testLrcParse() {
    // 标准 LRC、一行多标签、CRLF、元信息、无时间轴文本应忽略
    std::string text =
        "[ti:Test Song]\r\n[ar:Someone]\r\n[al:Demo]\r\n[by:me]\r\n"
        "[00:01.20]第一句\r\n"
        "[00:03.50][00:05.00]副歌\r\n"
        "[00:07.5]第三句\r\n"
        "普通文本行被忽略\r\n"
        "[01:00.123]精确毫秒\r\n"
        "[00:09:50]毫秒冒号格式\r\n";
    auto segs = parseLrc(text);
    auto meta = parseLrcMetadata(text);
    CHECK(meta.title == "Test Song");
    CHECK(meta.artist == "Someone");
    CHECK(meta.album == "Demo");
    CHECK(meta.by == "me");
    CHECK(segs.size() == 6);
    if (segs.size() == 6) {
        CHECK_NEAR(segs[0].start, 1.20, 1e-6);
        CHECK(segs[0].text == "第一句");
        CHECK(segs[0].end > segs[0].start);
        CHECK(segs[0].end <= segs[1].start + 1e-6);
        CHECK_NEAR(segs[1].start, 3.50, 1e-6);
        CHECK_NEAR(segs[2].start, 5.00, 1e-6);
        CHECK(segs[2].text == "副歌");
        CHECK_NEAR(segs[3].start, 7.5, 1e-6);
        CHECK_NEAR(segs[4].start, 9.50, 1e-6);
        CHECK_NEAR(segs[5].start, 60.123, 1e-6);
    }
    // LRC 往返：解析后再生成，时间码保持
    auto again = parseLrc(toLrc(sample()));
    CHECK(again.size() == 3);
    if (again.size() == 3) {
        CHECK_NEAR(again[0].start, 0.0, 0.01);
        CHECK_NEAR(again[1].start, 1.86, 0.011);
        CHECK_NEAR(again[2].start, 4.34, 0.011);
        CHECK(again[2].text == "Hello <world> & friends");
    }
    CHECK(parseLrc("").empty());
    CHECK(parseLrc("no timestamps at all").empty());
}

void testEditing() {
    auto segs = sample();
    auto out = shiftSegments(segs, 1.5);
    CHECK_NEAR(out[0].start, 1.5, 1e-9);
    CHECK_NEAR(out[0].end, 3.36, 1e-9);

    auto merged = segs;
    CHECK(mergeSegments(merged, 0));
    CHECK(merged.size() == 2);
    CHECK(merged[0].text == "今天天氣很好我們一起去公園散步吧");
    CHECK_NEAR(merged[0].end, 4.34, 1e-9);
    CHECK(!mergeSegments(merged, 1));  // 已是最后一句
    auto en = std::vector<Segment>{{0, 1, "Hello"}, {1, 2, "world"}};
    CHECK(mergeSegments(en, 0));
    CHECK(en[0].text == "Hello world");

    auto split = segs;
    CHECK(splitSegment(split, 0, 0.93));
    CHECK(split.size() == 4);
    CHECK_NEAR(split[0].end, 0.93, 1e-9);
    CHECK_NEAR(split[1].start, 0.93, 1e-9);
    CHECK_NEAR(split[1].end, 1.86, 1e-9);
    CHECK(split[0].text + split[1].text == "今天天氣很好");
    auto singleChar = std::vector<Segment>{{0, 1, "好"}};
    CHECK(!splitSegment(singleChar, 0, 0.5));  // 只有 1 个字符无法拆分

    auto splitText = std::vector<Segment>{{0, 4, "一二三四"}};
    CHECK(splitSegmentByText(splitText, 0, 2));
    CHECK(splitText.size() == 2);
    CHECK(splitText[0].text == "一二" && splitText[1].text == "三四");
    CHECK_NEAR(splitText[0].end, 2.0, 1e-9);
    CHECK_NEAR(splitText[1].start, 2.0, 1e-9);

    auto messy = std::vector<Segment>{{-1, 2, " a "}, {2, 2, "b"}, {5, 3, "  "}, {9, 12, "c"}, {10, 11, "d"}, {1, 1.2, "early"}};
    normalizeSegments(messy, 20.0);
    CHECK(messy.size() == 3);  // early 被前句包含、d 被 c 包含、空文本丢弃
    for (const auto &s : messy) {
        CHECK(!s.text.empty());
        CHECK(s.start >= 0.0);
        CHECK(s.end > s.start);
    }
    for (std::size_t i = 1; i < messy.size(); ++i) CHECK(messy[i].start >= messy[i - 1].start);
    // 切分超长句子
    auto longSeg = std::vector<Segment>{{10.0, 20.0, "第一句话在这里。第二句话也在这里。第三句话还在这里。"}};
    auto parts = splitLongSegments(longSeg, 10);
    CHECK(parts.size() >= 2);
    double prevEnd = 10.0;
    for (const auto &p : parts) {
        CHECK_NEAR(p.start, prevEnd, 1e-6);
        CHECK(p.end > p.start);
        CHECK(p.text.size() <= 10 * 3);  // 最多 10 个 UTF-8 汉字
        prevEnd = p.end;
    }
    CHECK_NEAR(prevEnd, 20.0, 1e-6);
}

void testModels() {
    ModelInfo tiny = classifyModel("ggml-tiny-q5_1.bin");
    CHECK(tiny.tier == "light");
    CHECK(tiny.mobileFriendly);
    CHECK(classifyModel("ggml-small-q5_0.bin").tier == "balanced");
    CHECK(classifyModel("ggml-large-v3-turbo-q5_0.bin").tier == "high");
    CHECK(!classifyModel("ggml-large-v3-turbo-q5_0.bin").mobileFriendly);
    ModelInfo cn = classifyModel("models/sherpa-onnx-sense-voice-zh-en-ja-ko-yue-2024-07-17/model.int8.onnx");
    CHECK(cn.tier == "chinese");
    CHECK(cn.family == "sherpa-onnx");
    CHECK(classifyModel("ggml-base.bin").tier == "light");
    CHECK(tierLabel("balanced") == "均衡主力");
    CHECK(tierLabel("high") == "高精度");
    CHECK(tierLabel("chinese") == "中文优化");
    CHECK(tierLabel("light") == "轻量级");
    auto rec = recommendForDevice();
    CHECK(!rec.suggestedTiers.empty());
    CHECK(!rec.tierHint.empty());

    bool ok = false;
    CHECK(parseEngine("whisper.cpp", &ok) == Engine::WhisperCpp && ok);
    CHECK(parseEngine("sherpa-onnx", &ok) == Engine::SherpaOnnx && ok);
    CHECK(parseEngine("faster-whisper", &ok) == Engine::FasterWhisper && ok);
    CHECK(parseEngine("unknown-engine", &ok) == Engine::WhisperCpp && !ok);
    CHECK(engineId(Engine::WhisperCpp) == "whisper.cpp");
    auto engines = listEngines();
    CHECK(engines.size() == 3);
    CHECK(engines[0].available);

    // 配置读写往返
    fs::path dir = fs::current_path() / "test-tmp-models";
    fs::create_directories(dir);
    Config c;
    c.engine = "sherpa-onnx";
    c.language = "zh";
    c.formats = {"lrc", "txt"};
    c.embedMp3 = true;
    c.backup = false;
    c.denoise = true;
    c.normalizeLoudness = true;
    c.threads = 4;
    c.offsetSeconds = 0.25;
    c.maxSegmentChars = 24;
    c.separationCommand = "my-sep {input} {output}";
    std::string path = (dir / "config.json").u8string();
    std::string err;
    CHECK(saveConfig(path, c, &err));
    Config loaded = loadConfig(path, &err);
    CHECK(loaded.engine == "sherpa-onnx");
    CHECK(loaded.language == "zh");
    CHECK(loaded.formats.size() == 2 && loaded.formats[1] == "txt");
    CHECK(loaded.embedMp3 && !loaded.backup && loaded.denoise && loaded.normalizeLoudness);
    CHECK(loaded.threads == 4);
    CHECK_NEAR(loaded.offsetSeconds, 0.25, 1e-9);
    CHECK(loaded.maxSegmentChars == 24);
    CHECK(loaded.separationCommand == "my-sep {input} {output}");
    auto missing = loadConfig((dir / "nope.json").u8string(), &err);
    CHECK(missing.engine == "whisper.cpp");

    // 模型导入与扫描
    fs::path fakeModel = dir / "ggml-base.bin";
    writeTextFile(fakeModel.u8string(), std::string(1024, 'x'));
    fs::path modelsDir = dir / "library";
    ModelInfo imported;
    CHECK(importModel(fakeModel.u8string(), modelsDir.u8string(), &imported, &err));
    CHECK(imported.fileName == "ggml-base.bin");
    CHECK(fs::exists(modelsDir / "ggml-base.bin"));
    auto list = scanModels(modelsDir.u8string());
    CHECK(list.size() == 1);
    // 同名不同路径不覆盖
    fs::path otherDir = dir / "other";
    fs::create_directories(otherDir);
    fs::path otherModel = otherDir / "ggml-base.bin";
    writeTextFile(otherModel.u8string(), std::string(2048, 'y'));
    ModelInfo second;
    CHECK(importModel(otherModel.u8string(), modelsDir.u8string(), &second, &err));
    CHECK(second.fileName != "ggml-base.bin");
    auto list2 = scanModels(modelsDir.u8string());
    CHECK(list2.size() == 2);
    CHECK(!importModel((dir / "missing.bin").u8string(), modelsDir.u8string(), &second, &err));

    CHECK(splitFormats("lrc, srt").size() == 2);
    CHECK(splitFormats("all").size() == 4);
    CHECK(splitFormats("bogus,lrc,lrc").size() == 1);

    std::error_code ec;
    fs::remove_all(dir, ec);
}

void testExport() {
    fs::path dir = fs::current_path() / "test-tmp-export";
    fs::create_directories(dir);
    fs::path wav = dir / "sample.wav";
    writeTextFile(wav.u8string(), "fake audio");
    ExportOptions eo;
    eo.outputDir = (dir / "out").u8string();
    eo.formats = {"lrc", "srt", "vtt", "txt"};
    eo.metadata.title = "测试歌曲";
    auto r = exportOutputs(wav.u8string(), sample(), eo);
    CHECK(r.ok);
    CHECK(r.files.size() == 4);
    for (const auto &f : r.files) CHECK(fs::exists(fs::u8path(f)));
    bool ok = false;
    std::string lrc = readTextFile((fs::path(eo.outputDir) / "sample.lrc").u8string(), &ok);
    CHECK(ok);
    CHECK(lrc.find("[ti:测试歌曲]") != std::string::npos);
    CHECK(lrc.find("今天天氣很好") != std::string::npos);
    CHECK(toTxt(sample()).substr(0, 3) == "\xEF\xBB\xBF");  // TXT 带 UTF-8 BOM，便于 Windows 记事本

    // 非 MP3 要求内嵌歌词应报错
    ExportOptions embedOpts = eo;
    embedOpts.embedMp3 = true;
    auto bad = exportOutputs(wav.u8string(), sample(), embedOpts);
    CHECK(!bad.ok);
    CHECK(bad.error.find("MP3") != std::string::npos);

    std::error_code ec;
    fs::remove_all(dir, ec);
}

void testDiagnostics() {
    auto d = diagnostics();
    CHECK(d.version == std::string(kVersion));
    CHECK(d.cpuThreads > 0);
    CHECK(d.taglibEnabled);
    CHECK(d.whisperEnabled);
    CHECK(!d.platform.empty());
}

}  // namespace

int main() {
    testTimeFormats();
    testLrcParse();
    testEditing();
    testModels();
    testExport();
    testDiagnostics();
    if (g_failures == 0) {
        std::cout << "全部单元测试通过\n";
        return 0;
    }
    std::cerr << g_failures << " 个断言失败\n";
    return 1;
}
