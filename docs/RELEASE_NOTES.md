# EchoLRC v0.4.1 发布说明

发布日期：2026-12-22 · 许可：GPL-3.0-or-later

## 本轮更新（v0.4.1）

在 0.4.0 第七版（JetBrains New UI 风格、三端深/浅主题、中/英文界面）基础上，本轮聚焦桌面端布局的紧凑与灵活，以及 Android 真机稳定性：

1. **桌面端工作区改为可停靠工具窗口（QDockWidget）**：默认两列 —— 左列上下分栏为「项目」/「任务队列」（约 38% / 62%，随窗口高度自适应），右列为「识别参数 / 播放器 / 时间轴 / 歌词校对」四块可调高分栏（约 25% / 8% / 18% / 剩余，歌词校对最大）。面板之间不再有浪费性的固定间距；所有分隔线都可拖动改大小，面板标题栏是 Qt 原生停靠标题（带浮动/关闭按钮与右键菜单）。
2. **自由停靠、排列、标签化与浮动**：任意面板可拖到窗口左/右/下边缘停靠，拖到另一个面板上合并为标签页，拖出主窗口成为独立浮动窗口；浮动窗口可再拖回停靠。底部/侧边停靠后窗口其余区域自动重排填满。旧的 QSplitter 固定布局（`ui/mainSizes`/`ui/rightSizes`）不再使用，升级后首次启动直接采用新的默认布局。
3. **新增「项目目录」工具窗口（参考 JetBrains Project 视图）**：
   - 「选择项目目录…」（或标题旁按钮）选择一个文件夹作为项目根；页头显示项目名与完整路径 tooltip；刷新按钮重新扫描；
   - 懒加载目录树：目录优先加粗、音频（MP3 / WAV / FLAC / M4A）平铺列出；首次展开某目录时才读取其子项，大型音乐库不卡顿；空项目时有清晰引导状态；
   - 双击音频或右键「添加到任务队列」将文件加入队列；右键目录「递归添加此文件夹到队列」；支持「全部展开」与「刷新」；目录存在 `ui/projectDir`，下次启动恢复上次项目（目录不存在时静默回到空状态，不弹窗）；
   - 无网络访问：纯本地文件系统操作。
4. **布局与窗口持久化**：`QMainWindow::saveState(1)` 保存完整停靠/浮动/标签页拓扑到 `ui/dockState`，窗口几何保存到 `ui/dockGeometry`；关闭窗口或切换语言（重建界面）时自动恢复；「窗口(&W) → 恢复默认布局」一键回到默认两列六面板布局。旧的 `ui/panelVisible` 五位掩码不再用于恢复（0.4.0 的旧偏好不会误隐藏新增的第 6 个面板）。
5. **窗口(&W) 菜单**：项目目录、任务队列、识别参数、播放器、时间轴、歌词校对六个显隐开关（`Ctrl+Alt+1..6`），勾选状态与面板实际可见性同步。
6. **窄窗口适配**：右列「识别参数」在宽度不足（< 470px）时自动从 4 列两行表单切换为 2 列四行紧凑表单；参数面板置于无边框滚动区，可在任意停靠高度/浮动窗口中滚动使用；最小窗口仍为 860×560，900×580 离屏下六个面板全部可见且不互相遮挡。
7. **Android 与版本**：`versionCode 5 / versionName 0.4.1`，沿用第七版新版布局（主操作优先、可折叠识别设置、更精致的下拉/勾选控件）；修复真机（小米平板 25079RPDCC，Android 17）上 `activity_main.xml` 六个按钮缺少 `android:layout_height` 导致的 `InflateException`。**真机 0.4.1 release APK 覆盖安装并冷启动成功**。
8. **版本号统一升至 0.4.1**：`CMakeLists.txt`、`echolrc.h kVersion`、Windows 资源 `app.rc/app.res`（文件版本 0.4.1.0）、NSIS `APP_VERSION 0.4.1`、Android Gradle `versionCode 5/0.4.1`、Linux 打包脚本 `VERSION 0.4.1`。

## 验证摘要（v0.4.1）

- **Windows GUI**：`tools\build-win-gui.cmd` 编译通过（Qt 6.11.2 MinGW）；`echolrc-gui.exe --version`/CLI 均报告 `0.4.1`；核心单测 `echolrc-tests.exe` 全部通过。
- **离屏自动化（隔离 ini 设置，不写真实用户注册表）**：
  - 默认布局实测几何：窗口 1420×880 时 `dockProject(0,29 335×316)`、`dockQueue(0,350 335×512)`、`dockSettings(340,29 1080×212)`、`dockTransport(340,246 1080×69)`、`dockTimeline(340,320 1080×154)`、`dockEditor(340,479 1080×383)`，六个面板全部可见且填满工作区；窄窗 900×580 下 `dockProject 310×202`、`dockQueue 310×326`、`dockSettings 585×185`、`dockTransport 585×64`、`dockTimeline 585×100`、`dockEditor 585×169`。
  - **持久化端到端**：默认布局关闭重开，几何完全一致；自定义为「项目面板浮动为 460×300 独立窗 + 时间轴与歌词校对合并标签页 + 隐藏任务队列」后关闭重开，恢复为相同的浮动/标签/隐藏状态（`ui/dockState` 与 `ui/dockGeometry` 实际写入并可恢复）。
  - 离屏像素采样：深色菜单栏/标题 `#1E1F22`、面板 `#2B2D30`；浅色英文 `#F7F8FA/#FFFFFF`。
- **Windows 安装器**：NSIS 0.4.1 安装包重打完成，含新版 GUI/CLI、内置引擎运行时与 tiny 模型（大小/校验和见 Release 资产与 `dist/SHA256SUMS.txt`）。
- **Linux**：x86_64 与 aarch64 CLI 用 zig 交叉重编为 0.4.1，并用仓库同一 `scripts/linux/build_packages.py` + nFPM 重打四个包（deb/rpm × x86_64/arm64）；Linux GUI ELF 由 GitHub Actions 用同一 `src/gui` 源码重新构建（本机无 Linux 运行环境，未实机运行新版 Linux GUI）。
- **Android**：Gradle 离线 `assembleRelease` 成功，`apksigner verify --verbose`：`Verifies`、v2=true、v3=true；`aapt dump badging`：`versionCode='5' versionName='0.4.1'`、`minSdk 26`、`targetSdk 36`、`native-code 'arm64-v8a'`，权限仅 `FOREGROUND_SERVICE`、`FOREGROUND_SERVICE_DATA_SYNC`、`POST_NOTIFICATIONS` 与 AndroidX 动态接收器权限（无 INTERNET）；`adb push` + `pm install -r -t` 在平板覆盖安装成功，`dumpsys package` 显示 `versionName=0.4.1 / versionCode=5`，`am start` 后 `topResumedActivity` 为 EchoLRC `MainActivity`。

## 已知限制与说明（如实）

- 桌面端拖拽停靠/标签合并/浮动使用了 Qt 6 原生 `QDockWidget` 机制（项目内曾尝试自绘标题栏，但离屏合成鼠标测试不可靠，最终改用原生标题栏以保证可靠交互）；离屏自动化已验证几何、标签页状态、浮动与持久化，但**真实鼠标拖拽手感与不同 DPI 显示器下的显示**仍需在 Windows 上人工操作确认。
- 项目树只列出目录与支持的音频文件（MP3/WAV/FLAC/M4A），不显示非音频文件；隐藏目录会显示（跳过 `.git` 与 `node_modules`）；符号链接按 Qt 默认行为处理，未做环路特殊处理。
- 新布局保存键为 `ui/dockState`、`ui/dockGeometry`；0.4.0 的旧面板尺寸偏好不迁移（首次启动使用新的默认布局）。
- Android 真机上 `uiautomator dump` 在该平板返回的是桌面层级，故真机验证限于安装、版本/权限校验、冷启动驻留前台与截图像素采样；其余 Android 交互仍需人工在平板上确认。
- Linux 四个 0.4.1 包在 Windows 上用 nFPM 生成，未在 Linux 发行版上实际安装运行；Linux GUI ELF 仅经 CI 构建与 Xvfb 离屏截图验证，未在真实 Wayland 合成器运行。

## 亮点

EchoLRC 0.4.1 是**纯本地离线**的音频转文字 / 歌词 / 字幕工具，覆盖 Windows x64 桌面端、Linux 打包的 CLI、Android arm64-v8a 应用。

- **多引擎全本地推理**：whisper.cpp、sherpa-onnx（C API 动态加载）、faster-whisper（嵌入式 Python + CTranslate2），无需云端 API。
- **多格式输入** MP3 / WAV / FLAC / M4A，统一预处理为 16 kHz 单声道 16bit PCM。
- **LRC / SRT / VTT / TXT 导出**，支持整体时间偏移、分句合并/拆分、超长句按时间比例切分、时间轴冲突归一化。
- **MP3 歌词内嵌**：同时写入 ID3v2 USLT 与 SYLT（绝对毫秒），TagLib 2.1.1，写前自动 `.bak` 备份；`echolrc inspect` 可回读。
- **桌面 GUI（Qt 6 Widgets）**：项目目录树浏览音频、可停靠/浮动/标签化工具窗口、任务队列与进度、引擎/模型/参数面板、可点击的时间轴、可编辑歌词表格、本地试听、从 LRC 继续校对；切换引擎自动匹配可用模型；导入模型包自动解压到用户模型库。
- **Android 应用**：Material 深色界面、SAF 选择文件/模型/导出目录、零网络权限、原生前台服务 + 常驻通知、`libasrcore.so` + `libffmpeg.so` + 内置 sherpa-onnx、逐句歌词编辑、可写入 MP3 歌词标签的导出副本；紧凑顶栏、可折叠识别设置卡片。
- **模型管理**：安装包内置 tiny 模型开箱即用；其余模型从官方直链下载后一键导入（用户模型库：Windows `%LOCALAPPDATA%\EchoLRC\models`、Linux `~/.local/share/echolrc/models`、Android 应用私有 `files/models`）；不联网下载、导入幂等不覆盖。
- **离线隐私**：无账号、无遥测、无广告、无远程开关、无内容审查。

## 下载

| 平台 | 文件 | 说明 |
|---|---|---|
| Windows x64 | `EchoLRC-0.4.1-win64-setup.exe` | NSIS 管理员权限安装包（约 195 MB），含 GUI、CLI、FFmpeg、内置 sherpa-onnx 运行库、嵌入式 Python 3.12 + faster-whisper 运行时、tiny 模型 |
| Linux x64 (Debian/Ubuntu) | `echolrc_0.4.1_amd64.deb` | CLI + 内置 sherpa-onnx + 嵌入式 Python 3.12/faster-whisper 运行时（约 390 MB），依赖系统 ffmpeg |
| Linux x64 (Fedora/RHEL) | `echolrc-0.4.1-1.x86_64.rpm` | CLI（约 399 MB），同上 |
| Linux ARM64 (Debian/Ubuntu) | `echolrc_0.4.1_arm64.deb` | CLI（约 308 MB，glibc ≥ 2.28） |
| Linux ARM64 (Fedora/RHEL) | `echolrc-0.4.1-1.aarch64.rpm` | CLI（约 315 MB） |
| Android arm64-v8a | `EchoLRC-0.4.1-arm64-v8a-release.apk` | 约 58.3 MB（61,095,543 字节），**正式 release 签名**（v2/v3，非 debuggable），Android 8.0+，内置 sherpa-onnx 运行库与 tiny 模型 |
| Linux x64 桌面 GUI | `EchoLRC-0.4.1-linux-x64-gui` | ELF，需系统 Qt 6.4+；由 CI 构建，见 `docs/LINUX_GUI_BUILD.md` |
| 模型直链清单 | `MODEL_DOWNLOADS.md` | 所有官方模型（ggml / sherpa-onnx / faster-whisper）文本直链与一键导入说明 |

校验值见 `dist/SHA256SUMS.txt`（Linux 包另附 `dist/linux/SHA256SUMS-linux.txt`）。

## 快速开始

```text
echolrc transcribe song.mp3 --language zh --formats all --embed
echolrc transcribe song.mp3 --engine sherpa-onnx --model sense-voice --language zh
echolrc transcribe song.mp3 --engine faster-whisper --model base --language zh
echolrc batch D:\Music\Album --language zh --formats lrc,srt --max-chars 28
echolrc import <下载的模型文件夹或模型文件>
echolrc import-pack <模型包.zip>
echolrc embed song.mp3 song.lrc && echolrc inspect song.mp3
```

Windows 启动 `EchoLRC.exe`；Android 安装 APK 后点「＋ 音频」；模型从官方直链下载（见 `MODEL_DOWNLOADS.md`）后在软件内一次性导入。详细说明：`docs/MODEL_DOWNLOADS.md`、`docs/ENGINES.md`、`README.zh-CN.md`。

## 已知问题（历史说明沿用）

- Android 无 faster-whisper 运行时（引擎列表标注桌面专用）；Android 导入官方模型目录建议 ZIP 或散文件多选。
- Linux 包中 Python 运行时的文件权限在 Windows 交叉构建时由 nFPM 写为 0664；postinstall 会执行 `chmod -R a+rX /usr/lib/echolrc/python` 并在适配器调用 `python3.12` 时可执行（若发行版禁用 postinstall 需手工执行一次 chmod）。
- 内置 tiny 模型精度有限（中文可能输出繁体），推荐导入更大模型；SenseVoice/Paraformer 输出整段文本，EchoLRC 按标点和长度比例切分时间轴，非词级强制对齐。
- Linux 安装包（deb/rpm）仅含 CLI；Linux GUI 为独立产物，需系统 Qt 6.4+ 运行库；真实 Wayland 合成器会话未实测。
- Windows 内置 FFmpeg 为 GPL 共享构建；Android 内置 FFmpeg 为 LGPL 构建。
- Android 正式包使用项目自有的 release keystore（仓库外保存，不随源提供）；从 debug 签名旧版升级需先卸载。如需长期分发请用你自己的 release keystore 重签。
- 长音频每 5 分钟分块但无重叠；Windows 右键菜单「用 EchoLRC 离线识别」只打开应用并载入文件，不自动开始识别。

## 第三方与许可

GPL-3.0-or-later（EchoLRC 本体），whisper.cpp/ggml (MIT), sherpa-onnx (Apache-2.0), ONNX Runtime (MIT), faster-whisper (MIT), CTranslate2 (MIT), PyAV (BSD-3-Clause), miniz (MIT), TagLib (MPL-2.0 / LGPL-2.1), utfcpp (Boost-1.0), nlohmann/json (MIT), Qt (LGPL-3.0/GPL-3.0), FFmpeg (Windows GPL build; Android LGPL-2.1+), AndroidX/Material (Apache-2.0)。模型权重的许可由各自上游仓库决定（SenseVoice/Paraformer/Whisper 等见 `MODEL_DOWNLOADS.md`）。详见 `THIRD_PARTY_NOTICES.md`。

## 完整变更

见仓库提交 `v0.4.1`（含本轮 UI 停靠/项目目录改动及其前序提交）。
