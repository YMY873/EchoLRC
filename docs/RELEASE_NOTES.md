# EchoLRC v0.4.0 发布说明

发布日期：2026-12-22 · 许可：GPL-3.0-or-later

## 亮点

> **v0.4.0 第二轮打包更新（随 v0.4.0 重新发布，源码至提交 `edb739a`）**：新增独立的三端本地日志组件（`include/echolrc/log.hpp`、`src/core/log.cpp`、`Android AppLog.java`），Windows/Linux 桌面默认写到 `桌面/EchoLRC-Logs/echolrc-YYYYMMDD.log`（不可写时依次回退程序目录、TEMP 下的 `EchoLRC-Logs`；`ECHOLRC_LOG_DIR` 可指定目录，`ECHOLRC_LOG_LEVEL=debug` 输出 FFmpeg 详细调用），Android 写到 `Download/EchoLRC-Logs/echolrc-YYYY-MM-DD.log`（先写私有 `files/logs/`，经 MediaStore 写出，失败重试；不新增权限）。日志记录启动、FFmpeg 预处理、模型加载、识别失败原因、导出与任务队列结果。GUI「帮助 → 打开日志文件夹」，`echolrc doctor` 显示日志位置。新增单测覆盖级别过滤、中文目录/内容、多行消息、追加不覆盖、显式目录与 sink 兜底。Windows/Linux/Android 全部发布资产已用含该组件的二进制重编并重新上传（最新校验值以 Release 中的 `SHA256SUMS.txt` 为准）。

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
| Android arm64-v8a | `EchoLRC-0.4.0-arm64-v8a-debug.apk` | 约 61 MB，debug 签名，Android 8.0+ |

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

- ✅ C++ 单元测试全部通过（时间格式、解析往返、编辑与归一化、模型、配置、导出、诊断）。
- ✅ Windows 上用内置 whisper.cpp + ggml-tiny-q5_1.bin 真实识别中文 MP3（2 段）与英文 M4A（1 段）；**批量模式** 7 个音频全部成功（0 失败）。
- ✅ MP3 内嵌 USLT+SYLT 写入并通过 `inspect` 回读（时间/文本正确），`.bak` 生成。
- ✅ Qt6 桌面端在 Windows（MinGW 13.1 + Qt 6.11.2）编译运行，截图逐像素确认各区域渲染。
- ✅ Android APK 构建（Gradle 9.8.1 / AGP 9.4.1 / compileSdk 37 / NDK r27），aapt 确认无 INTERNET 权限、arm64-v8a、4 个 `.so` 与内置模型；apksigner 校验通过。
- ✅ **真实 Debian 13 (trixie) x86_64 虚拟机**（SSH 登录，4 vCPU / 2 GB 内存）：`dpkg -i` 安装成功、`echolrc doctor` 正常；中文 MP3 单文件、显式 zh/en 识别成功；`batch` 混合 MP3/FLAC/M4A、`--language auto` 自动检测中文/英文 3 个文件全部成功并写出 LRC/SRT 到嵌套目录；`lrc` 转换、`config` 读写、`embed`+`inspect` 回读、`.bak` 备份均通过。
- ✅ Linux x86_64 与 AArch64 ELF（Zig 0.15.1，glibc 2.28 目标），4 个 deb/rpm 生成；deb 在 Debian 实机安装验证（amd64），ARM64 包只做了结构/架构校验。
- Windows 安装包由 NSIS 3.11 编译（94.6 MB）。
- ⚠️ 未完成：Windows 安装器静默安装自动化（受限环境挂起，未完成安装→运行→卸载）、ARM64 Linux 与 RPM 包在对应真机安装运行、Android 真机/模拟器运行、sherpa-onnx/faster-whisper 实际推理、人声分离、Linux GUI。详见 README「测试与验证状态」。

## 关键修复（首个发布前的调试）

- **`onWhisperAbort` 误用 `std::function::operator bool`**：原写法 `*st->cancel` 恒为真，导致传入非空取消回调的 GUI/批量队列在 whisper 编码阶段立即返回 `-6`。修复为真正调用 `(*st->cancel)()`；批量识别恢复正常（Windows 7/7，Debian 3/3）。
- **whisper.cpp 的 `detect_language` 语义**：`language="auto"` 时 `detect_language` 必须为 `false`；`true` 意味着“只检测后返回 0”，会导致无任何识别分段。已修正并加入 auto 检测失败时同引擎重建 context、以 zh 显式解码的回退。
- **deb 的 postinst 换行与符号链接**：Windows 构建出的 deb 曾含 CRLF 的 `#!/bin/sh`（Debian 报 `没有那个文件或目录`）与指向构建机路径的绝对符号链接；改为 LF 写入和包内相对链接 `echolrc-cli` 后，Debian 安装成功。
- **GUI 的 `onWhisperAbort` 同根修复** 使桌面队列可用；已重编 GUI/CLI 与安装包、重打 APK（含修复后的 `libasrcore.so`）。

## 已知问题

- **Windows 安装器可能无法写入目标目录**：部分环境下 NSIS 安装器报「安装中止 / 程序未能完成安装 / 无法写入: D:\EchoLRC\EchoLRC.exe」，根因尚未定位，本轮未修复。运行日志组件只在程序（CLI/GUI）启动后工作，**不会记录安装阶段的失败**；遇到此问题需先排查安装器/安全软件拦截，或使用便携目录中的 `EchoLRC.exe`、`echolrc-cli.exe`。
- Android 10+ 的 `Download/EchoLRC-Logs` 写入（MediaStore 首次新建、后续读取当天文件并整文件重写为旧+新）仅通过编译与 APK 静态检查，尚未在 Android 真机/模拟器上实测；Android 8/9 无存储权限时可能写不进公共 Download（日志保留在私有 `files/logs/` 等待重试）。
- 内置 tiny 模型精度有限（中文可能输出繁体），请导入 larger 模型并人工校对。
- Linux 仅交付 CLI；GUI 源码可自行在 Linux 上编译。
- Windows 内置 FFmpeg 为 GPL 共享构建；如发行政策需 LGPL，可自行替换 `ffmpeg/bin` 下的二进制/DLL。
- Android 为 debug 签名/可调试构建，发布前请用自有 release keystore 重签；APK 仍含未 strip 调试信息的本地库（约 61 MB）。
- Android 导入 `.onnx` 仅列表展示，当前未接入 sherpa-onnx 运行时。
- 长音频每 5 分钟分块但无重叠；词级强制对齐未内置。
- Windows 右键菜单「用 EchoLRC 离线识别」目前只打开应用并载入文件，不自动开始识别。

## 第三方与许可

GPL-3.0-or-later（EchoLRC 本体），whisper.cpp/ggml (MIT), TagLib (MPL-2.0 / LGPL-2.1), utfcpp (Boost-1.0), nlohmann/json (MIT), Qt (LGPL-3.0/GPL-3.0), FFmpeg (Windows GPL build; Android LGPL-2.1+), AndroidX/Material (Apache-2.0)。详见仓库 `THIRD_PARTY_NOTICES.md`。

## 完整变更

见 `git log --oneline v0.4.0-src..v0.4.0`。
