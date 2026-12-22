# EchoLRC v0.4.0 发布说明

发布日期：2026-12-22 · 许可：GPL-3.0-or-later

## 本轮更新（v0.4.0 重新发布第七版）

1. **本地日志改为“设置项，默认关闭”**：恢复三端本地日志组件（`include/echolrc/log.hpp`、`src/core/log.cpp`、`AppLog.java`、JNI sink 与 `Logger` 设置持久化），但**默认不创建目录、不写任何日志**。显式开启方式：桌面 GUI **设置(&S) → 写入本地日志（默认关闭）**（勾选后按天写 `<桌面>/EchoLRC-Logs/echolrc-YYYY-MM-DD.log`）；CLI `echolrc config set logging=true`（`ECHOLRC_LOG_DIR` 仅覆盖目录，不再隐式开启）；Android 顶栏「⚙」→「本地日志」（开启后写 `Download/EchoLRC-Logs/echolrc-YYYY-MM-DD.log`，SharedPreferences `echolrc_settings/logging_enabled`）。关闭时不产生日志目录；日志仅本机保存，不联网，用户可随时关闭。
2. **Windows 安装器默认申请管理员权限**：`RequestExecutionLevel admin`（manifest `requireAdministrator`），默认安装到 `%ProgramFiles%\EchoLRC`，桌面/开始菜单/右键菜单/卸载注册表为全机级（`SetShellVarContext all`，写入 HKLM）。根因已由用户确认是缺少管理员权限。
3. **全平台内置所有 ASR 推理引擎与运行时**（均随安装包分发）：
   - **whisper.cpp**：C/C++ 原生静态链接（三端，内置 `ggml-tiny-q5_1.bin` 约 31 MB 开箱可用）。
   - **sherpa-onnx 1.10.45**（原生 C API 动态加载，新增 `src/core/sherpa_engine.cpp`）：Windows x64 `sherpa-onnx-c-api.dll`/`onnxruntime.dll`；Linux x64/arm64 `libsherpa-onnx-c-api.so`/`libonnxruntime.so`；Android arm64-v8a `libsherpa-onnx-c-api.so`/`libonnxruntime.so`。支持 **SenseVoiceSmall（含 int8）、Paraformer（含 int8）、Whisper ONNX** 模型的离线识别，Windows/Linux/Android 全部引擎列表显示为「内置/可用」。
   - **faster-whisper 1.2.1 + CTranslate2 4.9.4 + ONNX Runtime 1.32.0 + PyAV 15.1.0**（新增 `faster_whisper_adapter.py`）：Windows 安装包内置嵌入式 Python 3.12 运行时与 `engines/adapters/` 适配器；Linux deb/rpm（amd64 + arm64）内置按架构解包的 Python 3.12 运行时及依赖（postinstall 修正可执行权限）；Windows/Linux 无需用户自备 Python 或环境变量。Android 不内置 faster-whisper（CTranslate2 无 Android 构建，引擎列表标记 desktop-only）。
   - 保留可选的外部命令环境变量 `ECHOLRC_SHERPA_CMD` / `ECHOLRC_FASTER_WHISPER_CMD`（用户显式设置时优先）。
4. **大型模型权重改为官方直链 + 一键导入**（按用户最终要求：大模型包不塞安装包/Release 资产，Release 放文本链接清单）：
   - 安装包/APK **只内置 tiny 模型**，不内置大模型权重；所有引擎的官方模型直链见 Release 资产 **`MODEL_DOWNLOADS.md`**（仓库路径 `docs/MODEL_DOWNLOADS.md`）。
   - **三端一键导入**：桌面 GUI/CLI 可选择已下载的模型目录或散文件，自动识别引擎并规范化目录名（SenseVoice→`sherpa/sense-voice`、Paraformer→`sherpa/paraformer-zh`、Whisper ONNX→`sherpa/whisper-base`、faster-whisper→`faster-whisper/<名>`、ggml→模型库根）；Android「导入模型」可多选散文件（需要选择模型类型）或整目录 ZIP；同时支持**模型包 ZIP 一键解压导入**（新增 `src/core/model_pack.cpp`，miniz 2.2.0，带路径越界防护与 `.part` 原子落盘）。
   - 新增 `echolrc import <文件或目录>`（原始下载格式自动归组、重复导入幂等）、`echolrc import-pack <zip>` 与 GUI「导入解压后的模型文件夹…」。
   - **未内置大型模型权重**：这是按用户“大模型不进安装包、Release 放直链清单”的要求，不是能力缺失；所有模型可由官方直链下载后直接用软件导入使用（详见 `docs/MODEL_DOWNLOADS.md`）。
   - 发布时 Release 网格不再附带大型模型 ZIP；`MODEL_DOWNLOADS.md` 是本轮新增文本资产。

## v0.4.0 第五版：界面、语言、主题与 Android 正式版（本轮新增）

- **Android 正式签名 release 包**：`dist/android/EchoLRC-0.4.0-arm64-v8a-release.apk`（61,094,819 字节），`assembleRelease`、v2+v3 签名、**非 debuggable**、去掉调试符号；证书 `CN=EchoLRC, OU=Release, O=EchoLRC, C=CN`（RSA 4096，有效期 10,000 天）。签名密钥库保存在仓库外，**不提交、不放进 Release**；旧的 debug 签名 APK 已被 release 资产替换（从 debug 版升级需先卸载一次）。
- **桌面 GUI 界面重设计（JetBrains New UI 风格）**：顶栏与工作区同底色（深色 `#1E1F22` / 面板 `#2B2D30` / 强调色 `#3574F0`；浅色 `#F7F8FA` / `#FFFFFF` / `#3574F0`）；左侧任务队列为工具窗口风格，参数卡片、播放器条、时间轴、歌词表分区明确；主按钮（＋音频、▶开始识别）蓝底独立，次操作（导入模型、暂停、清空、移除等）分组不拥挤；按钮/输入框统一 6–8px 圆角、细边框、扁平配色。
- **桌面 GUI 中/英文切换**：菜单 **设置 → 界面语言**（第七版起顶栏下拉已移除），即时切换菜单、面板、提示、对话框、导入结果、诊断/关于与时间轴提示，选择写入 QSettings 持久化（`ui/language`）。启动参数 `--ui-lang zh|en` 可临时覆盖。中文字符串通过 `src/gui/ui.cpp` 内 170+ 条翻译表（`ui_strings.inc`）映射为英文。
- **桌面 GUI 深/浅主题**：菜单 **设置 → 外观主题**（深色 / 浅色 / 跟随系统；第七版起顶栏下拉已移除）；切换立即刷新 QSS、调色板、任务状态色与时间轴自绘配色（`ui::color(Tone)` 语义色），并写入 QSettings（`ui/theme`）重启保持。“跟随系统”在 Qt 6.5+ 读取 `QStyleHints::colorScheme()`（Windows/Linux 桌面原生深浅色、Wayland 下由 compositor 提供）。启动参数 `--ui-theme dark|light` 可临时覆盖。
- **Linux Wayland 适配**（`src/gui/main.cpp`）：`setDesktopFileName("echolrc")` 提供正确的 Wayland app_id；分数缩放取整策略 `PassThrough`；原生 Wayland 平台插件（`QT_QPA_PLATFORM=wayland`）优先；`ECHOLRC_QT_PLATFORM=xcb` 可在不显式设 `QT_QPA_PLATFORM` 时一键回退 XWayland；Linux 不强制设置 Windows 专用字体，交给 fontconfig/Qt；Fusion + 应用内 QSS 不受桌面平台主题影响。**详细中文编译说明见 `docs/LINUX_GUI_BUILD.md`，构建脚本 `scripts/linux/build_gui.sh`**（只提供中文版说明）。⚠️ **本机没有可用的 Linux 图形环境/虚拟机，Linux GUI 二进制未在本机构建、未在真实 Wayland 会话上实测**；仅完成了源码层面的 Wayland 适配、脚本和中文文档。Windows 版 GUI 已用离屏平台实测四组（深/浅 × 中/英）截图并通过像素采样核对主题色与切换生效。
- **Android 深/浅主题与中/英文**：`values/colors.xml`（浅色）与 `values-night/colors.xml`（深色 JetBrains 配色）配对，所有 drawable 改用 `@color/*`；主题 `Theme.Material3.DayNight.NoActionBar` + 状态栏 `windowLightStatusBar` 随日夜变化。顶栏右上「⚙」→ 设置：**界面语言**（简体中文/English，Activity `recreate()` 即时生效）、**外观主题**（深色/浅色/跟随系统，`AppCompatDelegate.setDefaultNightMode`）、**本地日志（默认关闭）**。主界面按钮重新分组（顶行 ＋音频/导入模型；全宽主按钮 ▶ 开始识别；次行 暂停/取消全部/清除已完成），顶栏与内容同色，卡片 8dp 圆角、6dp 按钮圆角。
- **Windows 安装器/CLI/Linux 包** 已同步重编：Windows 安装包 `EchoLRC-0.4.0-win64-setup.exe`（体积见下方校验/表格）、Linux 4 个 deb/rpm（含恢复后默认关闭的日志模块与中英文日志状态）；CLI 新增 `logging` 配置项（`echolrc config show` 显示 `logging=false`；`echolrc doctor` 显示“本地日志: 未开启（默认关闭…）”）。
- **GitHub Actions CI 修复并全绿**：`third_party/taglib` 原先是嵌套 git 仓库（gitlink mode 160000）且无 `.gitmodules`，导致 GitHub checkout 后缺少 TagLib、三平台配置全部失败。已将 TagLib 2.1.1 的 463 个源码文件作为普通跟踪文件纳入仓库（`third_party/taglib/**`，删除嵌套 `.git`）；workflow 全部 `actions/checkout` 加 `submodules: false`；Linux 增加 `zlib1g-dev`；Windows 安装 Qt 时显式 `-m qtmultimedia`、不再对非 Qt 的 `echolrc-cli.exe` 调 `windeployqt`、缺少完整 staging（FFmpeg/嵌入式 Python 运行时不在 CI 中）时跳过 NSIS 打包；Android 不再调用已弃用的 `android-actions/setup-android@v3`（其 `sdkmanager` 因找不到 `tools` 包失败），改用 runner 预装的 SDK 安装 platform/build-tools/NDK 并以 `bash gradlew --no-daemon assembleDebug` 构建 CI 校验用 debug APK（正式 release APK 的签名密钥在仓库外，只在本机构建）。最终 `main` 提交 `e5ab874` 的 push 运行 `51028639158` 三平台全部成功；tag `v0.4.0`（同一提交）的运行 `51030462279` 首次 Android 因依赖解析网络错误失败、重新运行失败 job 后 **attempt 2 三平台全部成功**（Linux 1.56 MB / Windows GUI CI 65 MB / Android CI debug APK 57.8 MB artifact）。
- **验证状态（如实）**：Windows C++ 单测全部通过；GUI 4 组截图实测（离屏 `--screenshot`，深色/浅色主题像素采样与中/英文切换）；CLI `config show/set logging` 与 `doctor` 实测；Windows 安装器仅重新构建（**未重新做静默安装测试**，时间原因）；Android release APK 完成编译、v2/v3 签名校验、`aapt` 静态确认无 debuggable、无 INTERNET、包含 6 个原生 `.so`，**未在真机/模拟器安装运行**；Linux CLI 两架构交叉编译通过并重打 4 包，**Linux GUI 未构建、Linux 包未实机安装运行**；日志默认关闭行为经代码路径与 `config show`/`doctor` 检查（桌面 GUI 未逐个点击验证日志开关）。

## v0.4.0 第六版：Linux GUI 已由 GitHub Actions 实际构建

- **Linux GUI 产物（已由 CI 在 Ubuntu 24.04 runner 上用 Qt 6.4.2 + Qt Wayland 平台插件真实编译运行）**：`EchoLRC-0.4.0-linux-x64-gui`（4,412,736 字节，ELF x86-64，链接 `libQt6Widgets/libQt6Multimedia/libQt6Gui/libQt6Core/libQt6Network/libQt6DBus`），随 `SHA256SUMS.txt` 发布，Release 资产名同名。运行方式：`chmod +x EchoLRC-0.4.0-linux-x64-gui && ./EchoLRC-0.4.0-linux-x64-gui`；运行需系统有 Qt 6.4+（含 Multimedia）与 ffmpeg（Ubuntu 24.04：`sudo apt install libqt6widgets6 libqt6multimedia6 qt6-wayland ffmpeg`），详见 `LINUX_GUI_BUILD.md`（中文）。
- **CI 真实构建证据**：GitHub Actions run `51035572038`（main 提交 `9208e39`，三平台全部 success）。Linux job 日志 `7_Linux GUI 离屏冒烟` 输出 `file` 为 ELF 64-bit LSB pie x86-64、`ldd` 全部找到 Qt6 库、`--version` → `EchoLRC 0.4.0`；离屏（offscreen）渲染生成 `echolrc-linux-gui-dark-zh.png`（221,346 字节，1420×880）与 `echolrc-linux-gui-light-en.png`（186,523 字节）；像素采样确认深色标题栏/面板 `#1E1F22 / #2B2D30`、浅色 `#F7F8FA / #FFFFFF`（与 Windows 桌面同色）。两张截图已放入仓库 `docs/screenshots/` 并作为 artifact 保存。`QT_QPA_PLATFORM=wayland` 在本 CI 无 Wayland compositor（`Failed to create wl_display`），但确认 Qt 找到并加载了 `wayland` 平台插件（可用插件列表含 wayland/wayland-egl）；**真实 Wayland 会话（合成器下的窗口装饰/输入法/分数缩放）未实测**。
- **CMake 下限下调为 Qt 6.4**：仅 6.5+ 的 `styleHints()->colorScheme()` 保留 `#if QT_VERSION >= 6.5` 条件，Qt 6.4 下回退调色板亮度判断；新增 `<QProcessEnvironment>` include。Ubuntu 24.04 自带 Qt 6.4.2 可编译运行（CI 验证）；Qt 6.8 / 6.11 Windows 构建同源通过。
- **CI workflow 清理**：Linux job 删除 `qt6` 缺失环境下必然失败的 nFPM 打包步骤，改为构建 `echolrc-cli + echolrc-gui + echolrc-tests`，运行单测、`file/ldd/--version/--screenshot` 离屏冒烟，上传 GUI 二进制与深/浅截图 artifact。Windows/Android job 保持上一版修复（Windows GUI 编译成功、Android debug APK 成功）。
- **发布资产变化**：新增 `EchoLRC-0.4.0-linux-x64-gui` 与 `RELEASE_NOTES.md` 更新；`SHA256SUMS.txt` 现含 7 个二进制（6 个安装包 + Linux GUI 便携可执行）；其余资产字节未变。Release 正文更新为第六版。
- **仍未实测（如实）**：Linux GUI 在真实 Wayland 合成器（Mutter/KWin/Sway）下的窗口装饰、输入法、分数缩放；Linux GUI 的音频试听（CI offscreen 无 PulseAudio，日志 `PulseAudioService: pa_context_connect() failed` 属预期）；Linux GUI 的 ASR 实机推理；Android release APK 真机运行。

## v0.4.0 第七版：UI 层面精简、灵活与现代风格（Windows 桌面与 Android）

按反馈先处理 UI 层面的四个问题，三端统一「现代、简约、清晰、灵活」方向：

1. **去掉 Windows 桌面顶栏的冗余大区块**：删除整条 54px 品牌顶栏（大 logo、标题/宣传副标题、"● 零联网 / LRC·SRT·VTT·TXT / ID3v2 SYLT" 三个营销胶囊及语言/主题两个下拉框）。语言、外观主题、日志开关统一在菜单 **设置(&S)** 中；窗口上方只保留菜单栏与工作区。Android 顶栏同步精简为 18sp 标题 + 11sp 副标题 + 小离线徽标 + 40dp 设置按钮。
2. **右侧改为四个可自由拖动的垂直面板 + 「窗口(&W)」菜单**：任务队列 |（右侧）识别参数 / 播放器 / 时间轴可视化 / 歌词与时间轴校对；主水平分割与右垂直分割的拖动手柄 hover 高亮且可折叠。「窗口(&W)」菜单提供 5 个可勾选项（任务队列、识别参数、播放器、时间轴可视化、歌词与时间轴校对），快捷键 `Ctrl+Alt+1..5`；每个面板左上角 chevron（▾/▸）可即点即隐藏/显示；另有「恢复默认布局」。面板显隐与各分割尺寸/窗口几何保存于 QSettings（`ui/panelVisible`、`ui/mainSizes`、`ui/rightSizes`、`ui/geometry`），下次启动或切换界面语言后保持。Android 「识别设置」卡片改为可点击标题行折叠/展开（默认展开，持久化 `settings_expanded`），主操作（＋音频 / 导入模型 / ▶开始识别）移到其上。
3. **修复窗口化/窄窗口文字被遮挡**：新增 `ElidedLabel` 自动省略标签（带完整文本 tooltip），用于播放器当前文件名、任务队列计数、歌词校对标题/元信息；新增 `FlowLayout` 自适应流式布局，参数/格式/高级选项/导入按钮在宽度不足时自动折行；最小窗口从 1180×760 放宽到 **860×560**，按钮/下拉/输入框最小宽度与省略策略重整；英文长标题在 900×600 下也完整显示不越界。离屏截图在 1430×880、900×580、980×620 下验证。
4. **重做下拉框与勾选框**：新增自绘 `AppComboBox`（30px 高、细描边圆角、悬停/聚焦蓝色边框、自绘细线 chevron、弹出项 30px 行高 + hover/选中态圆角高亮、可编辑识别语言透明内嵌编辑框）与 `AppCheckBox`（16px 圆角方框、细描边、悬停/焦点反馈、自绘对勾 Path、支持半选、文字优先省略）。识别参数表单不再用刻板四列表格：左侧紧凑标签 + 弹性列宽；导出格式/高级选项用流式布局随窗口重排。
- **验证（如实）**：Windows GUI 经 `tools\build-win-gui.cmd` 全量重编通过；离屏渲染 4 组（深/浅 × 中/英）+ 窄窗口 2 组，像素采样确认顶栏删除（仅剩菜单栏，顶部与面板为 `#1E1F22/#2B2D30`，浅色 `#F7F8FA/#FFFFFF`）；900×580 与 980×620 下 ASCII 轮廓显示布局完整；`ECHOLRC_UI_PANELS` 掩码（31/18 等）验证面板确实隐藏并重新分配空间；`ECHOLRC_UI_WINDOW=WxH` 仅用于截图尺寸测试。**鼠标拖拽分割条/点击菜单/下拉弹层的交互未能在无显示器 offscreen 环境点击验证**（代码走标准 QSplitter 与 QMenu/QAction 路径）。
- **Windows 安装器** 已用新版 GUI/CLI 重编（204,411,168 字节）；**Android release APK** 已用新版布局/Java 以正式密钥重编，并在**已连接的 Android 平板（小米平板 25079RPDCC / HyperOS V816 / Android 17 / arm64-v8a / 3008×1880 / 450dpi）上用 `adb push` + `pm install -r -t` 真机安装、冷启动验证**：首次启动暴露 `activity_main.xml` 6 个 Button 缺少 `android:layout_height` 导致 `InflateException` 崩溃，已修复并重编（61,095,535 字节，sha256 `9a3176ba…f34fbcb7`），重新安装后 `am start -W` 显示 `LaunchState: COLD`、`MainActivity` 进入 `topResumedActivity`，`adb exec-out screencap` 真机截图与像素采样确认深色主题界面（`#2B2D30` 面板、`#1E1F22` 背景、`#4573E8` 强调按钮）正常渲染；v2/v3 签名、无 INTERNET 权限、6 个 arm64 库校验通过。其余真机交互（点设置、折叠、导入模型/识别）仍在后续调试。
- **Android 真机安装提示**：HyperOS 下直接 `adb install -r` 可能被 `INSTALL_FAILED_USER_RESTRICTED` 拦截；可用 `adb push apk /data/local/tmp/x.apk` 后 `adb shell pm install -r -t /data/local/tmp/x.apk`（本次真机验证路径）。`uiautomator dump` 在该平板返回的是桌面层级而非应用层，后续自动化点击需改用截图坐标或其它方式。**Linux GUI 已由 GitHub Actions 用新版 UI 源码重编**（run `51048429686` 的 Linux job；新版 ELF `EchoLRC-0.4.0-linux-x64-gui` 4,498,184 字节、UI 深/浅截图 196,126 / 175,397 字节，旧版 4,412,736 已在 Release 替换为新版）。
- **最终 CI 全绿**：run `51050734491`（main `cef2bd7`）三平台全部 success（Linux GUI 构建、Windows GUI CI、Android debug 校验 APK）；Android CI 曾两次因 Maven Central 对共享 runner 返回 HTTP 429 失败，现已在 workflow 中用 `~/.gradle/init.gradle` 注入阿里云 Maven 镜像（不改应用仓库配置），同时 `50a00f8` 的 tag run `51048350271` 三平台 success。tag `v0.4.0` 已更新到最新 UI 提交。
- 截图：`docs/screenshots/windows-gui-dark-zh.png`、`windows-gui-light-en.png`、`windows-gui-narrow-dark-zh.png`。

## 亮点

EchoLRC 0.4.0 是**纯本地离线**的音频转文字 / 歌词 / 字幕工具，覆盖 Windows x64 桌面端、Linux x64 / ARM64 命令行、Android arm64-v8a 应用。

- **多引擎全本地推理**：whisper.cpp、sherpa-onnx（C API 动态加载）、faster-whisper（嵌入式 Python + CTranslate2），无需云端 API。
- **多格式输入** MP3 / WAV / FLAC / M4A，统一预处理为 16 kHz 单声道 16bit PCM。
- **LRC / SRT / VTT / TXT 导出**，支持整体时间偏移、分句合并/拆分、超长句按时间比例切分、时间轴冲突归一化。
- **MP3 歌词内嵌**：同时写入 ID3v2 USLT 与 SYLT（绝对毫秒），TagLib 2.1.1，写前自动 `.bak` 备份；`echolrc inspect` 可回读。
- **桌面 GUI（Qt 6 Widgets）**：拖拽添加、任务队列与进度、引擎/模型/参数面板、可点击的时间轴、可编辑歌词表格、本地试听、从 LRC 继续校对；切换引擎自动匹配可用模型；导入模型包自动解压到用户模型库。
- **Android 应用**：Material 深色界面、SAF 选择文件/模型/导出目录、零网络权限、原生前台服务 + 常驻通知、`libasrcore.so` + `libffmpeg.so` + 内置 sherpa-onnx、逐句歌词编辑、可写入 MP3 歌词标签的导出副本。
- **模型管理**：安装包内置 tiny 模型开箱即用；其余模型从官方直链下载后一键导入（用户模型库：Windows `%LOCALAPPDATA%\EchoLRC\models`、Linux `~/.local/share/echolrc/models`、Android 应用私有 `files/models`）；不联网下载、导入幂等不覆盖。
- **离线隐私**：无账号、无遥测、无广告、无远程开关、无内容审查。

## 下载

| 平台 | 文件 | 说明 |
|---|---|---|
| Windows x64 | `EchoLRC-0.4.0-win64-setup.exe` | NSIS 管理员权限安装包（约 195 MB），含 GUI、CLI、FFmpeg、内置 sherpa-onnx 运行库、嵌入式 Python 3.12 + faster-whisper 运行时、tiny 模型 |
| Linux x64 (Debian/Ubuntu) | `echolrc_0.4.0_amd64.deb` | CLI + 内置 sherpa-onnx + 嵌入式 Python 3.12/faster-whisper 运行时（约 390 MB），依赖系统 ffmpeg |
| Linux x64 (Fedora/RHEL) | `echolrc-0.4.0-1.x86_64.rpm` | CLI（约 399 MB），同上 |
| Linux ARM64 (Debian/Ubuntu) | `echolrc_0.4.0_arm64.deb` | CLI（约 308 MB，glibc ≥ 2.28） |
| Linux ARM64 (Fedora/RHEL) | `echolrc-0.4.0-1.aarch64.rpm` | CLI（约 315 MB） |
| Android arm64-v8a | `EchoLRC-0.4.0-arm64-v8a-release.apk` | 约 58.3 MB（61,094,819 字节），**正式 release 签名**（v2/v3，非 debuggable），Android 8.0+，内置 sherpa-onnx 运行库与 tiny 模型 |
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

## 验证摘要

- ✅ C++ 单元测试全部通过（含模型分级/引擎解析等）。
- ✅ Windows 上用内置 whisper.cpp + ggml-tiny-q5_1.bin 真实识别中文 MP3 与英文 M4A；批量 7 个音频全部成功（0 失败）。
- ✅ MP3 内嵌 USLT+SYLT 写入并通过 `inspect` 回读，`.bak` 生成。
- ✅ Qt6 桌面端（Windows，MinGW 13.1 + Qt 6.11.2）编译运行，截图确认渲染。
- ✅ **Windows 内置 sherpa-onnx 原生引擎实测**（开发目录与安装后目录均测）：SenseVoice int8 识别人工中文 MP3 成功（约 3–4 s）；**Paraformer-zh int8** 实测成功（输出「今天天气很好我们一起去公园散步吧」）；**sherpa Whisper-base ONNX** 实测成功（英文）。DLL 缺失时给出清晰错误，多引擎可按用户选择切换。
- ✅ **Windows 内置 faster-whisper 实测**：嵌入式 Python 3.12 自动调用 `engines/adapters/faster_whisper_adapter.py` 识别人工中文 MP3 成功（约 1.5–4 s，CPU int8，输出 1 段），不需要用户系统 Python/环境变量。
- ✅ **Windows 管理员安装器**：`RequestExecutionLevel admin` + manifest `requireAdministrator`；静默安装 `/S /D=...` 经 UAC 成功（43 文件、exit 0、HKLM 卸载项），安装后的 GUI `--screenshot` 与 CLI 识别成功；`Uninstall.exe /S` 成功后清理目录与 HKLM 项。（在加入内置引擎运行时的 195 MB 安装器上重新做了安装到 `D:\EchoLRC-EngineTest` 的静默安装，exit 0；运行安装后 CLI 实测 SenseVoice/Paraformer/faster-whisper。）
- ✅ **三端模型导入**：CLI `import-pack` 正常 ZIP 解压到用户模型库；恶意 `../` 路径 ZIP 被拒绝；官方原始目录名（`sherpa-onnx-sense-voice-…`）导入后规范为 `sense-voice`；单文件重复导入幂等；faster-whisper 官方目录（model.bin+config.json+tokenizer.json+vocabulary.txt）自动归组；GUI 成功运行 `--screenshot`；Android 成功构建含 `libsherpa-onnx-c-api.so`、`libonnxruntime.so` 的新 APK，apksigner 校验通过且仍无 INTERNET 权限。
- ✅ **模型权重补齐下载完成**（本地构建源，未随安装包分发）：`ggml-large-v3.bin` 3,095,033,483 字节完整；`Systran/faster-whisper-large-v3/model.bin` 3,087,284,237 字节完整；turbo q5_0/q8_0 完整。它们不进入安装包，直链见 `MODEL_DOWNLOADS.md`。
- ⚠️ **未完成的验证**：Linux/Android 的 sherpa-onnx 推理未在 Linux/Android 真机上运行（本机 WSL 无发行版、无 Android 设备/模拟器，Debian VM SSH 不可达）；Linux 嵌入式 Python/faster-whisper 未在 Linux 实机运行；Linux deb/rpm 仅做了归档结构、架构、文件清单与符号校验；`faster-whisper` distil/turbo 模型有直链但本机只对 `base` 做了实测识别；人声分离/词级强制对齐/Linux GUI 仍不在本版本范围。

## 已知问题与限制

- **模型权重不在安装包/Release 二进制资产中**（用户要求）：安装包内置全部引擎与运行时 + tiny 模型；其他模型需按 `MODEL_DOWNLOADS.md` 直链自行下载后一键导入（可离线长期使用）。
- Android 无 faster-whisper 运行时（引擎列表标注桌面专用）；Android sherpa-onnx 的 C++ 加载走 `dlopen(…, RTLD_NOLOAD)` 复用 `NativeCore` 已 `System.loadLibrary` 的库，但真机运行未验证；Android 导入官方模型目录建议 ZIP 或散文件多选。
- Linux 包中 Python 运行时的文件权限在 Windows 交叉构建时由 nFPM 写为 0664；postinstall 会执行 `chmod -R a+rX /usr/lib/echolrc/python` 并在适配器调用 `python3.12` 时可执行（若发行版禁用 postinstall 需手工执行一次 chmod）。Linux 未实机运行验证。
- 内置 tiny 模型精度有限（中文可能输出繁体），推荐导入更大模型；SenseVoice/Paraformer 输出整段文本，EchoLRC 按标点和长度比例切分时间轴，非词级强制对齐。
- Linux 安装包（deb/rpm）仅含 CLI；Linux GUI 为独立产物 `EchoLRC-0.4.0-linux-x64-gui`（由 GitHub Actions 在 Ubuntu 24.04 Qt 6.4.2 上实际编译，离屏渲染验证），需系统 Qt 6.4+ 运行库；真实 Wayland 合成器会话未实测。
- Windows 内置 FFmpeg 为 GPL 共享构建；Android 内置 FFmpeg 为 LGPL 构建。
- Android 正式包使用项目自有的 release keystore（仓库外保存，不随源提供）；与旧 debug 签名不兼容，从旧版升级需先卸载。如需长期分发请用你自己的 release keystore 重签。
- 长音频每 5 分钟分块但无重叠。
- Windows 右键菜单「用 EchoLRC 离线识别」只打开应用并载入文件，不自动开始识别。
- 旧的每用户安装残留（HKCU 键/旧快捷方式）不会被新版全机级卸载器清理。

## 第三方与许可

GPL-3.0-or-later（EchoLRC 本体），whisper.cpp/ggml (MIT), sherpa-onnx (Apache-2.0), ONNX Runtime (MIT), faster-whisper (MIT), CTranslate2 (MIT), PyAV (BSD-3-Clause), miniz (MIT), TagLib (MPL-2.0 / LGPL-2.1), utfcpp (Boost-1.0), nlohmann/json (MIT), Qt (LGPL-3.0/GPL-3.0), FFmpeg (Windows GPL build; Android LGPL-2.1+), AndroidX/Material (Apache-2.0)。模型权重的许可由各自上游仓库决定（SenseVoice/Paraformer/Whisper 等见 `MODEL_DOWNLOADS.md`）。详见 `THIRD_PARTY_NOTICES.md`。

## 完整变更

见仓库提交 `v0.4.0`（本轮 commit 及其前序提交）。
