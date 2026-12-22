# EchoLRC v0.4.0 发布说明

发布日期：2026-12-22 · 许可：GPL-3.0-or-later

## 亮点

> **本轮更新（v0.4.0 重新发布第三版）**：① **移除全平台日志组件**：撤销上一轮的 `Logger`/`AppLog`/JNI 日志 sink/「打开日志文件夹」菜单与单测，Windows/Linux/Android 产物均不再包含日志组件或生成 `EchoLRC-Logs`。② **Windows 安装器默认申请管理员权限**：`RequestExecutionLevel admin`（manifest `requireAdministrator`），默认安装到 `%ProgramFiles%\EchoLRC`，快捷方式与右键菜单改为全机级（`SetShellVarContext all`），注册表写入 HKLM；根因已由用户确认是缺少管理员权限，管理员下可正常安装。③ **离线推理引擎与模型内置：未完成**。已下载 sherpa-onnx v1.10.45 的 Windows/Linux/Android 预编译包与 SenseVoiceSmall/INT8、Paraformer-zh/INT8、sherpa Whisper-base ONNX 模型、whisper.cpp 整套 ggml 模型（tiny 至 large-v2 完整；large-v3 只下载到 1920.1/2951.3 MB）、faster-whisper 的 CTranslate2 模型（tiny 至 large-v2 完整；large-v3 只下载到 2117.3/2946.5 MB）以及嵌入式 Python 3.12 + faster-whisper 1.2.1/ctranslate2 4.9.4/PyAV 15.1.0 依赖（Windows 实测中文识别可用），但这些均**仅在本地暂存目录 `E:\DSHWorkspace\_deps\models_dl`，没有打进任何安装包**，也未集成进 core；三个平台的安装包仍只内置 whisper.cpp 引擎与 ggml-tiny-q5_1 模型（其他引擎仍是外部适配器，需要用户自行提供命令/模型）。本轮不宣称“全平台安装包内置全部引擎与模型”。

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

- **Windows 安装器写权限**：早期版本在普通权限下写入失败（「安装中止 / 程序未能完成安装 / 无法写入: D:\EchoLRC\...」）；根因是缺少管理员权限（用户已确认，管理员下可顺利安装）。现已改为默认申请管理员权限（`RequestExecutionLevel admin`）并安装到 `$PROGRAMFILES64\EchoLRC`；本机以普通权限会话启动新版静默安装 `/S /D=D:\EchoLRC-AdminTest2`，经 UAC 提权后退出码 0、43 个文件哈希与暂存一致、写入 `HKLM\Software\WOW6432Node\Microsoft\Windows\CurrentVersion\Uninstall\EchoLRC`；安装后的 CLI 识别 `speech-zh.mp3` 成功（2 段），GUI `--screenshot` 成功；`Uninstall.exe /S` 退出码 0，目录与 HKLM 项已删除。旧的每用户安装残留（HKCU 键与旧快捷方式）不会由新版全机级卸载器清理，需手动在「应用」中卸载旧版或删除旧快捷方式。
- **全平台内置全部 ASR 引擎与全部模型：未完成**。仓库中的 `EchoLRC.exe`/`echolrc-cli`/APK 与安装包仍是“whisper.cpp 内置 + sherpa-onnx/faster-whisper 外部适配器”；sherpa-onnx 原生集成分支曾实测可用（SenseVoiceSmall 中文、Paraformer、Whisper-base ONNX 英文均识别成功）但因未满足“全平台全模型”的要求、未整体合入而撤回。Android 仍只有 whisper.cpp + tiny 模型。
- **模型下载未全部完成**：`ggml-large-v3.bin` 为 2,013,411,177 / 3,095,033,483 字节；`Systran/faster-whisper-large-v3/model.bin` 为 2,220,104,226 / 3,087,284,237 字节（多次下载均被网络中断），不能作为完整模型使用。`ggml-large-v3-turbo*`、`faster-whisper large-v3-turbo/distil` 因发布账号/配额/网络原因未能下载。完整模型清单见 `E:\DSHWorkspace\_deps\models_dl\models`。
- 内置 tiny 模型精度有限（中文可能输出繁体），请导入 larger 模型并人工校对。
- Linux 仅交付 CLI；GUI 源码可自行在 Linux 上编译。
- Windows 内置 FFmpeg 为 GPL 共享构建；如发行政策需 LGPL，可自行替换 `ffmpeg/bin` 下的二进制/DLL。
- Android 为 debug 签名/可调试构建，发布前请用自有 release keystore 重签；APK 仍含未 strip 调试信息的本地库（约 61 MB）。
- Android 导入 `.onnx` 仅列表展示，当前未接入 sherpa-onnx / faster-whisper 运行时；APK 未包含任何 sherpa-onnx/ctranslate2 库。
- 长音频每 5 分钟分块但无重叠；词级强制对齐未内置。
- Windows 右键菜单「用 EchoLRC 离线识别」目前只打开应用并载入文件，不自动开始识别。

## 第三方与许可

GPL-3.0-or-later（EchoLRC 本体），whisper.cpp/ggml (MIT), TagLib (MPL-2.0 / LGPL-2.1), utfcpp (Boost-1.0), nlohmann/json (MIT), Qt (LGPL-3.0/GPL-3.0), FFmpeg (Windows GPL build; Android LGPL-2.1+), AndroidX/Material (Apache-2.0)。详见仓库 `THIRD_PARTY_NOTICES.md`。

## 完整变更

见 `git log --oneline v0.4.0-src..v0.4.0`。
