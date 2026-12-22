# EchoLRC 官方模型下载直链清单（v0.4.0）

> **本文件只含文本链接，不随附模型权重。** 请用浏览器或下载工具（curl / aria2 / IDM）从官方 Hugging Face 仓库直接下载；
> 下载完成后用 **EchoLRC 的「导入模型 / 导入解压后的模型文件夹」** 一键导入即可使用，无需手动改名、无需配置环境变量。

EchoLRC 安装包内置**全部推理引擎与运行时**（whisper.cpp、sherpa-onnx、faster-whisper + 嵌入式 Python 3.12 / CTranslate2 / ONNX Runtime / PyAV），**不内置大型模型权重**。
模型体积过大不适合放进安装包或 GitHub Release 资产，故全部从官方上游仓库直链下载。可用镜像域名：把 `https://huggingface.co` 换成 `https://hf-mirror.com`（或 `http://hf-mirror.com`）。

## 一键导入方法（必读）

### A. 下载整个模型仓库（推荐，自动识别）

Python 用户（任意已装 Python 的机器）最省事：安装 `huggingface_hub` 后执行：

```bash
# 只需官方原始格式，导入时由 EchoLRC 自动识别目录类型与名称
hf download Systran/faster-whisper-base --local-dir faster-whisper-base
hf download csukuangfj/sherpa-onnx-sense-voice-zh-en-ja-ko-yue-2024-07-17 --local-dir sherpa-onnx-sense-voice-zh-en-ja-ko-yue-2024-07-17
```

或直接用浏览器/下载器逐个下载下方「直链下载」中的必需文件到**同一个文件夹**（目录名建议用仓库名，如 `faster-whisper-base`、`sherpa-onnx-sense-voice-zh-en-ja-ko-yue-2024-07-17`）。

导入方式（任选其一）：
- **桌面 GUI**：文件菜单 → **导入解压后的模型文件夹…**（或「从本地导入模型…」直接选中模型目录/其中的 `model.bin`、`tokens.txt` 等文件）。自动归入用户模型库并规范成引擎可识别的名称：
  - Windows：`%LOCALAPPDATA%\EchoLRC\models`；Linux：`~/.local/share/echolrc/models`。
- **CLI**：`echolrc import <下载好的文件夹或其中任一模型文件>`。
- **Android**：点「导入模型」可多选散文件（如 SenseVoice 的 `model.int8.onnx` + `tokens.txt`）并选择模型类型；或把整目录打成 ZIP 后通过「导入模型」选中 ZIP（下面也提供现成 ZIP 包）。

导入后软件自动选中匹配当前引擎的模型；**不需要也不能联网下载**，之后完全离线使用。

### B. 各文件逐个下载（部分本地/镜像源自动识别）

- **ggml（whisper.cpp）**：把 `ggml-*.bin` 放到模型库根目录（GUI 菜单「导入模型」多选这些 `.bin`，或 Android「导入模型」多选 `.bin`）。
- **sherpa-onnx**：直接选该模型的 ONNX 文件 + `tokens.txt`（或 `*-tokens.txt`）一起导入；GUI/CLI 可直接选中目录。EchoLRC 会读取 ONNX 元数据自动判定 SenseVoice / Paraformer / Whisper 类型，并把目录规范为 `sense-voice` / `paraformer-zh` / `whisper-base`。
  - SenseVoice：必需 `model.int8.onnx`（推荐，228 MB；或 `model.onnx` 894 MB）与 `tokens.txt`。
  - Paraformer-zh：必需 `model.int8.onnx`（217 MB；或 `model.onnx` 784 MB）与 `tokens.txt`。
  - Whisper ONNX base：必需 `base-encoder.int8.onnx`（28 MB）、`base-decoder.int8.onnx`（125 MB）、`base-tokens.txt`（或非量化版本）。
- **faster-whisper**：必需 `model.bin` + `config.json` + `tokenizer.json` + `vocabulary.txt`（Systran 仓库；large-v3 另有 `vocabulary.json`、`preprocessor_config.json`）。

### 在软件里选择对应引擎

| 下载的模型 | 引擎（GUI 下拉框 / `--engine`） | 默认模型名 |
|---|---|---|
| `ggml-tiny-q5_1.bin` 等 ggml | `whisper.cpp` | tiny（内置已带 `ggml-tiny-q5_1.bin`） |
| SenseVoice ONNX | `sherpa-onnx` | `sense-voice` |
| Paraformer 中文 ONNX | `sherpa-onnx` | `paraformer-zh` |
| Whisper ONNX base | `sherpa-onnx` | `whisper-base` |
| faster-whisper CTranslate2（tiny/base/small/medium/large-v1/v2/v3/turbo） | `faster-whisper` | `base` 等；仅 Windows / Linux 桌面，Android 不含 CTranslate2 |

CLI 示例：`echolrc transcribe song.mp3 --engine faster-whisper --model large-v3 --language zh`
或 `echolrc transcribe song.mp3 --engine sherpa-onnx --model sense-voice --language zh`。

---

## 1. whisper.cpp 官方 ggml 模型（MIT，仓库 ggerganov/whisper.cpp）

仓库主页：https://huggingface.co/ggerganov/whisper.cpp 。下载地址格式：`https://huggingface.co/ggerganov/whisper.cpp/resolve/main/<文件名>`。
（软件内置 `ggml-tiny-q5_1.bin`，其余按需下载；Q5/Q8 为量化版，体积小、精度略降。）

| 模型文件 | 大小 | 说明 |
|---|---:|---|
| [`ggml-tiny.bin`](https://huggingface.co/ggerganov/whisper.cpp/resolve/main/ggml-tiny.bin) | 74.1 MB | tiny FP16，多语种 |
| [`ggml-tiny.en.bin`](https://huggingface.co/ggerganov/whisper.cpp/resolve/main/ggml-tiny.en.bin) | 74.1 MB | tiny 英文 |
| [`ggml-tiny-q5_1.bin`](https://huggingface.co/ggerganov/whisper.cpp/resolve/main/ggml-tiny-q5_1.bin) | 30.7 MB | tiny Q5_1（**安装包已内置**） |
| [`ggml-tiny.en-q5_1.bin`](https://huggingface.co/ggerganov/whisper.cpp/resolve/main/ggml-tiny.en-q5_1.bin) | 30.7 MB | tiny.en Q5_1 |
| [`ggml-base.bin`](https://huggingface.co/ggerganov/whisper.cpp/resolve/main/ggml-base.bin) | 141.1 MB | base 多语种 |
| [`ggml-base.en.bin`](https://huggingface.co/ggerganov/whisper.cpp/resolve/main/ggml-base.en.bin) | 141.1 MB | base 英文 |
| [`ggml-base-q5_1.bin`](https://huggingface.co/ggerganov/whisper.cpp/resolve/main/ggml-base-q5_1.bin) | 56.9 MB | base Q5_1 |
| [`ggml-base.en-q5_1.bin`](https://huggingface.co/ggerganov/whisper.cpp/resolve/main/ggml-base.en-q5_1.bin) | 57.0 MB | base.en Q5_1 |
| [`ggml-small.bin`](https://huggingface.co/ggerganov/whisper.cpp/resolve/main/ggml-small.bin) | 465.0 MB | small 多语种 |
| [`ggml-small.en.bin`](https://huggingface.co/ggerganov/whisper.cpp/resolve/main/ggml-small.en.bin) | 465.0 MB | small 英文 |
| [`ggml-small-q5_1.bin`](https://huggingface.co/ggerganov/whisper.cpp/resolve/main/ggml-small-q5_1.bin) | 181.3 MB | small Q5_1 |
| [`ggml-small.en-q5_1.bin`](https://huggingface.co/ggerganov/whisper.cpp/resolve/main/ggml-small.en-q5_1.bin) | 181.3 MB | small.en Q5_1 |
| [`ggml-medium.bin`](https://huggingface.co/ggerganov/whisper.cpp/resolve/main/ggml-medium.bin) | 1462.7 MB | medium 多语种 |
| [`ggml-medium.en.bin`](https://huggingface.co/ggerganov/whisper.cpp/resolve/main/ggml-medium.en.bin) | 1462.7 MB | medium 英文 |
| [`ggml-medium-q5_0.bin`](https://huggingface.co/ggerganov/whisper.cpp/resolve/main/ggml-medium-q5_0.bin) | 514.2 MB | medium Q5_0 |
| [`ggml-medium.en-q5_0.bin`](https://huggingface.co/ggerganov/whisper.cpp/resolve/main/ggml-medium.en-q5_0.bin) | 514.4 MB | medium.en Q5_0 |
| [`ggml-large-v1.bin`](https://huggingface.co/ggerganov/whisper.cpp/resolve/main/ggml-large-v1.bin) | 2951.3 MB | large-v1 |
| [`ggml-large-v2.bin`](https://huggingface.co/ggerganov/whisper.cpp/resolve/main/ggml-large-v2.bin) | 2951.3 MB | large-v2 |
| [`ggml-large-v3.bin`](https://huggingface.co/ggerganov/whisper.cpp/resolve/main/ggml-large-v3.bin) | 2951.7 MB | large-v3（高精度） |
| [`ggml-large-v3-q5_0.bin`](https://huggingface.co/ggerganov/whisper.cpp/resolve/main/ggml-large-v3-q5_0.bin) | 1031.9 MB | large-v3 Q5_0 |
| [`ggml-large-v3-turbo-q5_0.bin`](https://huggingface.co/ggerganov/whisper.cpp/resolve/main/ggml-large-v3-turbo-q5_0.bin) | 547.4 MB | large-v3-turbo Q5_0（速度/精度平衡，推荐高配桌面） |
| [`ggml-large-v3-turbo-q8_0.bin`](https://huggingface.co/ggerganov/whisper.cpp/resolve/main/ggml-large-v3-turbo-q8_0.bin) | 833.7 MB | large-v3-turbo Q8_0 |
| [`ggml-large-v3-turbo.bin`](https://huggingface.co/ggerganov/whisper.cpp/resolve/main/ggml-large-v3-turbo.bin) | 1549.3 MB | large-v3-turbo FP16 |

## 2. sherpa-onnx 官方模型（Apache-2.0 / MIT；Windows / Linux / Android 全平台内置 sherpa-onnx 引擎）

仓库格式说明：`https://huggingface.co/<仓库>/resolve/main/<文件名>`。

### 2.1 SenseVoiceSmall（中文/英文/日文/韩文/粤语，带标点与 ITN；228 MB int8）
仓库：https://huggingface.co/csukuangfj/sherpa-onnx-sense-voice-zh-en-ja-ko-yue-2024-07-17

| 必需文件 | 大小 | 直链 |
|---|---:|---|
| `model.int8.onnx`（推荐） | 239,233,841 B（228.2 MiB） | https://huggingface.co/csukuangfj/sherpa-onnx-sense-voice-zh-en-ja-ko-yue-2024-07-17/resolve/main/model.int8.onnx |
| `tokens.txt` | 0.30 MB | https://huggingface.co/csukuangfj/sherpa-onnx-sense-voice-zh-en-ja-ko-yue-2024-07-17/resolve/main/tokens.txt |
| `model.onnx`（FP32 非必需） | 894.18 MB | https://huggingface.co/csukuangfj/sherpa-onnx-sense-voice-zh-en-ja-ko-yue-2024-07-17/resolve/main/model.onnx |

### 2.2 Paraformer 中文（2024-03-09；217 MB int8）
仓库：https://huggingface.co/csukuangfj/sherpa-onnx-paraformer-zh-2024-03-09

| 必需文件 | 大小 | 直链 |
|---|---:|---|
| `model.int8.onnx`（推荐） | 216.80 MB | https://huggingface.co/csukuangfj/sherpa-onnx-paraformer-zh-2024-03-09/resolve/main/model.int8.onnx |
| `tokens.txt` | 0.07 MB | https://huggingface.co/csukuangfj/sherpa-onnx-paraformer-zh-2024-03-09/resolve/main/tokens.txt |
| `model.onnx`（FP32 非必需） | 784.53 MB | https://huggingface.co/csukuangfj/sherpa-onnx-paraformer-zh-2024-03-09/resolve/main/model.onnx |

### 2.3 Whisper-base ONNX（sherpa-onnx 格式，多语种）
仓库：https://huggingface.co/csukuangfj/sherpa-onnx-whisper-base

| 必需文件 | 大小 | 直链 |
|---|---:|---|
| `base-encoder.int8.onnx`（推荐） | 27.77 MB | https://huggingface.co/csukuangfj/sherpa-onnx-whisper-base/resolve/main/base-encoder.int8.onnx |
| `base-decoder.int8.onnx`（推荐） | 124.62 MB | https://huggingface.co/csukuangfj/sherpa-onnx-whisper-base/resolve/main/base-decoder.int8.onnx |
| `base-tokens.txt` | 0.78 MB | https://huggingface.co/csukuangfj/sherpa-onnx-whisper-base/resolve/main/base-tokens.txt |
| `base-encoder.onnx`（FP32 非必需） | 90.68 MB | https://huggingface.co/csukuangfj/sherpa-onnx-whisper-base/resolve/main/base-encoder.onnx |
| `base-decoder.onnx`（FP32 非必需） | 187.44 MB | https://huggingface.co/csukuangfj/sherpa-onnx-whisper-base/resolve/main/base-decoder.onnx |

> 说明：Android 端可通过「导入模型」多选 `model.int8.onnx` + `tokens.txt`（或 `base-encoder.int8.onnx` + `base-decoder.int8.onnx` + `base-tokens.txt`）并手动选择类型；桌面端可选整个目录或文件（自动识别）。模型文件位于 APK 外，按需下载。

## 3. faster-whisper 官方 CTranslate2 模型（MIT；Windows / Linux 桌面内置嵌入式 Python 3.12 + faster-whisper 1.2.1 + CTranslate2 4.9.4）

仓库格式：`https://huggingface.co/Systran/faster-whisper-<大小>/resolve/main/<文件>`。每个模型必需 4 个文件：
`model.bin`、`config.json`、`tokenizer.json`，以及 **`vocabulary.txt`（tiny/base/small/medium/large-v1/large-v2）或 `vocabulary.json`（large-v3，另附 `preprocessor_config.json`）**。全部放进同一个文件夹（目录名建议用 `faster-whisper-<大小>`；导入时自动归入 `faster-whisper/`）。

### 3.1 可用模型仓库与 `model.bin` 直链（体积大，其余小文件按同仓库直链下载）

| 模型 | 推荐场景 | `model.bin` 大小 | `model.bin` 直链 |
|---|---|---:|---|
| faster-whisper-tiny | 最快，低配 | 72.04 MB（75,538,270 B） | https://huggingface.co/Systran/faster-whisper-tiny/resolve/main/model.bin |
| faster-whisper-tiny.en | 英文最快 | 72.04 MB（75,537,502 B） | https://huggingface.co/Systran/faster-whisper-tiny.en/resolve/main/model.bin |
| faster-whisper-base | 轻量（默认推荐） | 138.49 MB | https://huggingface.co/Systran/faster-whisper-base/resolve/main/model.bin |
| faster-whisper-base.en | 英文轻量 | 138.49 MB | https://huggingface.co/Systran/faster-whisper-base.en/resolve/main/model.bin |
| faster-whisper-small | 均衡 | 461.15 MB（483,546,902 B） | https://huggingface.co/Systran/faster-whisper-small/resolve/main/model.bin |
| faster-whisper-small.en | 英文均衡 | 461.14 MB（483,545,366 B） | https://huggingface.co/Systran/faster-whisper-small.en/resolve/main/model.bin |
| faster-whisper-medium | 高精度 | 1457.13 MB（1,527,906,378 B） | https://huggingface.co/Systran/faster-whisper-medium/resolve/main/model.bin |
| faster-whisper-medium.en | 英文高精度 | 1457.12 MB（1,527,904,330 B） | https://huggingface.co/Systran/faster-whisper-medium.en/resolve/main/model.bin |
| faster-whisper-large-v1 | 高精度 | 2943.91 MB（3,086,912,962 B） | https://huggingface.co/Systran/faster-whisper-large-v1/resolve/main/model.bin |
| faster-whisper-large-v2 | 高精度 | 2943.91 MB（3,086,912,962 B） | https://huggingface.co/Systran/faster-whisper-large-v2/resolve/main/model.bin |
| faster-whisper-large-v3 | 最高精度（中文推荐） | 2944.26 MB（3,087,284,237 B） | https://huggingface.co/Systran/faster-whisper-large-v3/resolve/main/model.bin |

每个仓库的必需文件直链（把 `<m>` 替换为上面表中的模型名，例如 `base`、`large-v3`）：

```text
https://huggingface.co/Systran/faster-whisper-<m>/resolve/main/model.bin
https://huggingface.co/Systran/faster-whisper-<m>/resolve/main/config.json
https://huggingface.co/Systran/faster-whisper-<m>/resolve/main/tokenizer.json
https://huggingface.co/Systran/faster-whisper-<m>/resolve/main/vocabulary.txt
```

（`large-v3` 额外需要 `vocabulary.json`：https://huggingface.co/Systran/faster-whisper-large-v3/resolve/main/vocabulary.json ，并建议加 `preprocessor_config.json`。若页面提供 `model.bin` 对应的模型仓库实际文件以页面为准。）

`large-v3` 的完整文件集为：`model.bin`、`config.json`、`tokenizer.json`、`vocabulary.json`、`preprocessor_config.json`（该仓库**没有** `vocabulary.txt`）。

### 3.2 large-v3-turbo / distil（社区转换版，非 Systran 官方，请留意仓库说明与许可证）

| 模型 | 仓库 | 必需文件直链 |
|---|---|---|
| faster-whisper-large-v3-turbo | https://huggingface.co/mobiuslabsgmbh/faster-whisper-large-v3-turbo | `model.bin`：https://huggingface.co/mobiuslabsgmbh/faster-whisper-large-v3-turbo/resolve/main/model.bin ；`config.json`：https://huggingface.co/mobiuslabsgmbh/faster-whisper-large-v3-turbo/resolve/main/config.json ；`tokenizer.json`：https://huggingface.co/mobiuslabsgmbh/faster-whisper-large-v3-turbo/resolve/main/tokenizer.json ；`preprocessor_config.json`：https://huggingface.co/mobiuslabsgmbh/faster-whisper-large-v3-turbo/resolve/main/preprocessor_config.json （该仓库无 `vocabulary.json`/`vocabulary.txt`） |
| faster-distil-whisper-large-v3（英文提速） | https://huggingface.co/Systran/faster-distil-whisper-large-v3 | `model.bin`：https://huggingface.co/Systran/faster-distil-whisper-large-v3/resolve/main/model.bin ；`config.json`：https://huggingface.co/Systran/faster-distil-whisper-large-v3/resolve/main/config.json ；`tokenizer.json`：https://huggingface.co/Systran/faster-distil-whisper-large-v3/resolve/main/tokenizer.json ；`vocabulary.json`：https://huggingface.co/Systran/faster-distil-whisper-large-v3/resolve/main/vocabulary.json ；`preprocessor_config.json`：https://huggingface.co/Systran/faster-distil-whisper-large-v3/resolve/main/preprocessor_config.json |

> 离线校验：`sha256sum` 可与 Hugging Face 页面上的文件哈希比对；EchoLRC 不修改上游模型。
> license：whisper.cpp/ggml 与 faster-whisper 为 MIT；SenseVoiceSmall、Paraformer、Whisper 的模型权重大部分为 Apache-2.0 / MIT（详见各仓库页）；sherpa-onnx 本体 Apache-2.0。
