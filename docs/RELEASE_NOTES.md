# EchoLRC v0.4.0 发布说明

发布日期：2026-12-22 · 许可：GPL-3.0-or-later

## 亮点

EchoLRC 0.4.0 是首个可交付版本：**纯本地离线**的音频转文字 / 歌词 / 字幕工具，覆盖 Windows x64 桌面端、Linux x64 / ARM64 命令行、Android arm64-v8a 应用。

- **whisper.cpp 真实离线识别**（内置源码 + 官方 MIT 许可 + ggml CPU 后端），无需任何云端 API。
- **多格式输入** MP3 / WAV / FLAC / M4A，统一预处理为 16 kHz 单声道 16bit PCM。
- **LRC / SRT / VTT / TXT 导出**，支持整体时间偏移、分句合并/拆分、超长句按时间比例切分、时间轴冲突归一化。
- **MP3 歌词内嵌**：同时写入 ID3v2 USLT（通用歌词）与 SYLT（同步时间轴歌词，绝对毫秒），TagLib 2.1.1，写前自动 `.bak` 备份；`echolrc inspect` 可回读。
- **桌面 GUI（Qt 6 Widgets）**：拖拽添加、任务队列与进度、引擎/模型/参数面板、可点击的时间轴、可编辑歌词表格、本地试听、从 LRC 继续校对。
- **Android 应用**：Material 深色界面、SAF 选择文件/模型/导出目录、零网络权限、原生前台服务 + 常驻通知、`libasrcore.so` + `libffmpeg.so` 全本地处理、逐句歌词编辑、可写入 MP3 歌词标签的导出副本。
- **模型管理**：不联网下载；内置 whisper.cpp tiny Q5_1 开箱即用；手动导入模型（重名不覆盖）；按 tiny/base/small/medium/large/SenseVoice/Paraformer 分级并给出设备建议。
- **引擎解耦**：whisper.cpp 内置；sherpa-onnx / faster-whisper（WhisperX）通过本地外部进程协议接入（文档含示例脚本）。
- **离线隐私**：无账号、无遥测、无广告、无远程开关、无内容审查。

## 下载

| 平台 | 文件 | 说明 |
|---|---|---|
| Windows x64 | `EchoLRC-0.4.0-win64-setup.exe` | NSIS 安装包（约 95 MB），含 GUI、CLI、tiny 模型、FFmpeg |
| Linux x64 (Debian/Ubuntu) | `echolrc_0.4.0_amd64.deb` | CLI + 内置模型，依赖系统 ffmpeg |
| Linux x64 (Fedora/RHEL) | `echolrc-0.4.0-1.x86_64.rpm` | CLI |
| Linux ARM64 (Debian/Ubuntu) | `echolrc_0.4.0_arm64.deb` | CLI，glibc ≥ 2.28 |
| Linux ARM64 (Fedora/RHEL) | `echolrc-0.4.0-1.aarch64.rpm` | CLI |
| Android arm64-v8a | `EchoLRC-0.4.0-arm64-v8a-debug.apk` | 约 53 MB，debug 签名，Android 8.0+ |

校验值见 `dist/SHA256SUMS.txt`。

## 快速开始

```text
echolrc transcribe song.mp3 --language zh --formats all --embed
echolrc batch D:\Music\Album --language zh --formats lrc,srt --max-chars 28
echolrc lrc song.lrc --out subs --formats srt,vtt
echolrc embed song.mp3 song.lrc && echolrc inspect song.mp3
```

Windows 启动 `EchoLRC.exe`（或安装后的桌面快捷方式）；Android 安装 APK 后点「＋ 音频」。

## 验证摘要

- ✅ 19 项断言左右的 C++ 单元测试全部通过（时间格式、解析往返、编辑与归一化、模型、配置、导出、诊断）。
- ✅ Windows 上用内置 whisper.cpp + ggml-tiny-q5_1.bin 真实识别中文 MP3（2 段）与英文 M4A（1 段）。
- ✅ MP3 内嵌 USLT+SYLT 写入并通过 `inspect` 回读（时间/文本正确），`.bak` 生成。
- ✅ Qt6 桌面端在 Windows（MinGW 13.1 + Qt 6.11.2）编译运行，截图逐像素确认各区域渲染。
- ✅ Android APK 构建（Gradle 9.8.1 / AGP 9.4.1 / compileSdk 37 / NDK r27），aapt 确认无 INTERNET 权限、arm64-v8a、4 个 `.so` 与内置模型；apksigner 校验通过。
- ✅ Linux x86_64 与 AArch64 ELF（Zig 0.15.1，glibc 2.28 目标），4 个 deb/rpm 生成并验证 deb 控制信息、文件清单和 postinst。
- Windows 安装包由 NSIS 3.11 编译（94.6 MB）。
- ⚠️ 未在本机完成：Windows 安装器静默安装自动化（受限环境挂起）、真实 Linux 上运行/安装、Android 真机/模拟器运行、sherpa-onnx/faster-whisper 实际推理、人声分离、Linux GUI。详见 README「测试与验证状态」。

## 已知问题

- 内置 tiny 模型精度有限（中文可能输出繁体），请导入 larger 模型并人工校对。
- Linux 仅交付 CLI；GUI 源码可自行在 Linux 上编译。
- Windows 内置 FFmpeg 为 GPL 共享构建；如发行政策需 LGPL，可自行替换 `ffmpeg/bin` 下的二进制/DLL。
- Android 为 debug 签名/可调试构建，发布前请用自有 release keystore 重签。
- Android 导入 `.onnx` 仅列表展示，当前未接入 sherpa-onnx 运行时。
- 长音频每 5 分钟分块但无重叠；词级强制对齐未内置。
- Windows 右键菜单「用 EchoLRC 离线识别」目前只打开应用并载入文件，不自动开始识别。

## 第三方与许可

GPL-3.0-or-later（EchoLRC 本体），whisper.cpp/ggml (MIT), TagLib (MPL-2.0 / LGPL-2.1), utfcpp (Boost-1.0), nlohmann/json (MIT), Qt (LGPL-3.0/GPL-3.0), FFmpeg (Windows GPL build; Android LGPL-2.1+), AndroidX/Material (Apache-2.0)。详见仓库 `THIRD_PARTY_NOTICES.md`。

## 完整变更

见 `git log --oneline v0.4.0-src..v0.4.0`。阶段提交：
1. `feat(core)` 核心库 libasrcore、CLI、单元测试（tag `v0.4.0-src`）
2. `feat(gui)` Qt6 桌面端、时间轴与歌词校对
3. `feat(android)` Android JNI/Java 应用与 APK 构建
4. `feat(packaging)` Windows 安装包、Linux deb/rpm 打包脚本、图标/资源、许可证与完整文档
