# ASR 引擎接入协议（sherpa-onnx / faster-whisper / WhisperX）

> **v0.4.0 更新**：EchoLRC 现已**内置全部引擎与运行时**：`whisper.cpp`（静态链接）、`sherpa-onnx`（C API 动态库，Windows/Linux/Android）、`faster-whisper`（嵌入式 Python 3.12 + CTranslate2，Windows/Linux）。下文的外部进程协议保留为**可选覆盖**：仅当用户显式设置 `ECHOLRC_SHERPA_CMD` / `ECHOLRC_FASTER_WHISPER_CMD` 时生效。大型模型从官方直链下载后一键导入（见 [MODEL_DOWNLOADS.md](MODEL_DOWNLOADS.md)），安装包不内置大模型权重。

EchoLRC 内置 **whisper.cpp** 真实推理。其它引擎通过「本地外部进程适配器」接入：核心库不链接这些推理框架的 SDK，也不下载任何二进制或模型。

## 1. 工作方式

- 核心库完成 FFmpeg 预处理，得到标准 WAV：**16 kHz、单声道、16-bit PCM、RIFF/WAVE**。
- 选择 `sherpa-onnx` 或 `faster-whisper` 引擎时，读取环境变量：

| 引擎 id | 环境变量 | 平台 |
|---|---|---|
| `sherpa-onnx` | `ECHOLRC_SHERPA_CMD` | 全部；Android 端暂不调用外部进程 |
| `faster-whisper`（含 WhisperX） | `ECHOLRC_FASTER_WHISPER_CMD` | Windows/Linux 桌面；`listEngines()` 在 `__ANDROID__` 下标记不可用 |

- 环境变量值是「命令前缀」（可带解释器或脚本路径，例如 `python D:/tools/sherpa_adapter.py` 或 `D:/tools/sherpa-onnx-cli/bin/sherpa-onnx-offline.exe`）。核心库会用 `cmd.exe /d /s /c`（Windows）或 `/bin/sh -c`（Linux）运行它，并在后面追加如下参数：

```text
--input "<标准WAV路径>"
--model "<模型路径/目录>"
--language "<zh|en|yue|ja|ko|auto…>"
--output-json "<结果JSON临时路径>"
[--translate]
```

- 适配器需要把识别结果写到 `--output-json` 指定的文件：

```json
[
  {"start": 0.00, "end": 1.86, "text": "今天天气很好"},
  {"start": 1.86, "end": 4.34, "text": "我们一起去公园散步吧"}
]
```

也接受 `{"segments":[...]}`。`start`/`end` 单位为秒；`text` 为 UTF-8。没有时间戳的引擎应在适配器内按句切分并估算时间（或使用模型自带的时间戳功能）。退出码必须为 0；标准错误/输出会在失败时附在 `result.error` 中返回。

- 之后核心库照常执行 `offsetSeconds`、`--max-chars` 切分与 `normalizeSegments`，再导出 LRC/SRT/VTT/TXT/MP3。

## 2. sherpa-onnx 适配器示例

前提：用户在本地已安装 sherpa-onnx 的 Python 包和模型（例如 SenseVoiceSmall、Paraformer、Whisper base）。程序**不负责安装/下载**；模型通过 `echolrc-cli import <模型目录或onxx文件>` 或手动放模型目录，`--model` 指向它。

```python
# sherpa_adapter.py  —— 示例骨架（需按你的安装路径与模型文件调整）
import argparse, json, os, sys
import numpy as np
import sherpa_onnx

p = argparse.ArgumentParser()
p.add_argument("--input", required=True)
p.add_argument("--model", required=True)
p.add_argument("--language", default="auto")
p.add_argument("--output-json", required=True)
p.add_argument("--translate", action="store_true")
a = p.parse_args()

# 读取 16k mono s16 WAV 为 float32 [-1,1]
import wave
with wave.open(a.input, "rb") as w:
    assert w.getframerate() == 16000 and w.getnchannels() == 1 and w.getsampwidth() == 2
    samples = np.frombuffer(w.readframes(w.getnframes()), dtype=np.int16).astype(np.float32) / 32768.0

# 示例仅演示 SenseVoice 的事实识别器构造；不同模型目录/文件不同，请以 sherpa-onnx 官方文档为准
rec = sherpa_onnx.OfflineRecognizer.from_sense_voice(
    model=os.path.join(a.model, "model.int8.onnx"),
    tokens=os.path.join(a.model, "tokens.txt"),
    num_threads=4,
    use_itn=True,
    language=a.language if a.language in ("auto", "zh", "en", "ja", "ko", "yue") else "auto",
)
stream = rec.create_stream()
stream.accept_waveform(16000, samples)
rec.decode_stream(stream)
# 若模型不提供时间戳，用固定窗口或文本长度估算；有 result.timestamps 时优先使用
text = stream.result.text.strip()
dur = len(samples) / 16000.0
segs = [{"start": 0.0, "end": dur, "text": text}] if text else []
json.dump(segs, open(a.output_json, "w", encoding="utf-8"), ensure_ascii=False)
```

Windows 下设置（示例路径请换成你的真实安装位置）：

```powershell
$env:ECHOLRC_SHERPA_CMD = "python D:\tools\sherpa_adapter.py"
.\echolrc-cli.exe transcribe song.mp3 --engine sherpa-onnx --model D:\models\sherpa-onnx-sense-voice --language zh
```

Linux：

```bash
export ECHOLRC_SHERPA_CMD="$HOME/venvs/sherpa/bin/python $HOME/tools/sherpa_adapter.py"
echolrc transcribe song.mp3 --engine sherpa-onnx --model ~/models/sensevoice
```

GUI 中在引擎下拉框选择「sherpa-onnx（中文增强 · 扩展适配器）」；`listEngines()` 通过同样的环境变量检测可用性，未设置时显示原因。GUI 不会加载适配器脚本本身的参数；命令前缀在环境变量中配置。

## 3. faster-whisper / WhisperX 适配器示例

仅 Windows/Linux 桌面，NVIDIA GPU 可选（CPU 也可运行但慢）。

```python
# faster_adapter.py —— 示例骨架
import argparse, json
from faster_whisper import WhisperModel

p = argparse.ArgumentParser()
p.add_argument("--input", required=True)
p.add_argument("--model", required=True)
p.add_argument("--language", default="auto")
p.add_argument("--output-json", required=True)
p.add_argument("--translate", action="store_true")
a = p.parse_args()

model = WhisperModel(a.model, device="auto", compute_type="auto")
segments, info = model.transcribe(
    a.input,
    language=None if a.language in ("auto", "") else a.language,
    task="translate" if a.translate else "transcribe",
    word_timestamps=True,            # WhisperX 类词级对齐可用其对齐步骤替换
    vad_filter=True,
)
out = [{"start": float(s.start), "end": float(s.end), "text": s.text.strip()} for s in segments]
json.dump(out, open(a.output_json, "w", encoding="utf-8"), ensure_ascii=False)
```

```powershell
$env:ECHOLRC_FASTER_WHISPER_CMD = "python D:\tools\faster_adapter.py"
.\echolrc-cli.exe transcribe song.mp3 --engine faster-whisper --model "D:\models\faster-whisper-large-v3" --language zh
```

`--model` 对 faster-whisper 可以是本地 CTranslate2 模型目录（不传 HuggingFace 名称以免触发下载）。请在适配器里强制 `local_files_only` 或只接受本地路径，保持全离线承诺。对于 WhisperX，请将其对齐结果写入 `start/end`（单位秒）。

## 4. 实现新引擎（内置于 libasrcore）

1. 在 `include/echolrc/echolrc.h` 的 `enum class Engine` 加枚举、在 `src/core/models.cpp` 的 `parseEngine/engineId/listEngines` 注册；
2. 在 `src/core/external_engine.cpp` 按上述协议复用，或在 `transcriber.cpp` 的 `transcribePrepared` 中加入类似 `runWhisperEngine` 的分支（接收标准 WAV 路径与 `TranscribeOptions`，返回 `TranscribeResult`，期间调用 progress/cancel 回调、遵守线程数）；
3. UI 不感知新引擎：引擎下拉框由 `listEngines()` 动态生成，CLI `--engine` 自动接受新 id；
4. 更新 `tests/unit_tests.cpp`（`listEngines().size()`）与文档。

## 5. 约束

- 适配器是**用户本地的程序**；EchoLRC 不捆绑 sherpa-onnx / faster-whisper 运行时，不检查其内部行为。
- 协议不传递 `--translate` 以外的额外参数；线程数/解码参数由适配器自行读取环境变量或根据内置默认。
- 因为 `cmd.exe /s /c` 与 `/bin/sh -c` 解析命令前缀，命令中如需引号或空格请自行按 shell 规则转义；推荐路径无空格或通过脚本文件包装。
- Windows 下 `CMD` 引号：核心库为每个追加参数使用 `"` 包裹，并把内部 `"` 转义为 `\"`；如你的命令前缀含 `& | < >` 等元字符，需自行放在批处理内。
