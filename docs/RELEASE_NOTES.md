# EchoLRC v0.5.0 发布说明

发布日期：2026-12-22 · 许可：GPL-3.0-or-later

## 本轮更新（v0.5.0）

针对 Windows 端实际使用反馈的 10 类问题逐项修复，并同步到共享核心、CLI 与 Android 端代码：

1. **任务队列可用性**
   - 导入音频（文件 / 文件夹 / 拖拽 / 项目目录）后**自动开始识别**，无需再手动点「开始识别」。
   - 点击「开始识别」时会把所有 **Failed / Cancelled** 任务自动重新排队（此前失败后按钮被禁用，无法重试）；按钮文字变为「▶ 开始识别 / 重试失败」。
   - 「移除」可删除失败、完成或运行中的任务（运行中的任务会先请求取消当前识别）；选中任务后即可移除。
   - 修复 Windows 可执行文件没有图标的问题：windres 必须用 `-O coff` 生成 COFF 资源对象；CMake 现将资源对象复制到构建目录并以相对路径传给 MinGW 链接器（规避中文路径问题）。`EchoLRC.exe` 的 FileVersion/ProductVersion 现正确显示 **0.5.0** 与图标。
2. **导出格式说明与 USLT / SYLT 拆分**
   - 为 LRC / SRT / VTT / TXT 增加 tooltip 及一行格式说明：「LRC=带时间标签歌词（可导入继续校对）；SRT=视频字幕；VTT=网页字幕；TXT=纯文本歌词」。
   - 「MP3 内嵌歌词」拆成两个独立勾选项：**SYLT（带时间轴同步歌词，默认勾选）** 与 **USLT（无时间轴纯文本歌词，默认不勾选）**；CLI 新增 `--embed-uslt` / `--embed-sylt`（`--embed` 仍同时写入两者），配置新增 `embedUslt` / `embedSylt` 字段并兼容旧 `embedMp3`。
3. **默认语言**：识别语言默认改为 **zh（中文）**；旧配置（language=auto 或缺失）首次升级时迁移为 zh。
4. **默认选项与精简参数**：默认勾选 **GPU 加速 / 写入前备份 / LRC / TXT / SYLT**；移除对转文字无用的「降噪」与「响度归一化」界面选项（固定关闭）。旧配置首次升级时应用以上 v0.5.0 默认值（`defaultsRevision` 2）。
5. **对导入 MP3 内嵌歌词的支持与写入校验**
   - 歌词校对工具栏新增「**导入 MP3 歌词**」按钮：读取当前 MP3 的 ID3v2 标签并载入校对表格；优先 **SYLT**（带时间轴），无 SYLT 时回退 **USLT**（LRC 文本；若为无时间轴纯文本则按行平均分配时长）。
   - 核心 `writeMp3Lyrics()` 现在每次写入后都**回读校验**：SYLT 比对句数、每句开始毫秒与文本；USLT 比对整段歌词文本。任一不一致即重试，**最多重试 3 次**（总尝试 4 次）；仍失败返回带用户指定文案的错误：`往 <文件>.mp3 文件中导入歌词失败，原因：“<原因>”`。该逻辑同时覆盖桌面导出、CLI `embed`、Android 原生写入与 Android 任务完成/重新导出路径。
   - 写入 USLT 时只替换 description=`EchoLRC` 的旧 USLT，避免重复帧；未勾选的标签保持原状；失败重试不会重复备份。
6. **SpinBox 上下箭头与对齐**：去掉 Qt 不支持的 QSS 边框三角形 hack（它会渲染成小方块），恢复 Fusion 原生上下箭头；「整体偏移(秒)」标签、输入框与同排按钮统一 28px 高度并垂直居中。
7. **歌词校对性能**：进度刷新不再每次重建整张歌词表格（仅在任务状态/句数/时长/错误变化时加载）；修改一句只更新发生变化的单元格并阻止信号递归；选中行不再全表解析时间。大幅降低识别进行中与编辑时的卡顿。
8. **其他推理引擎模型选择修复**：模型下拉框现在**只列出与当前推理引擎兼容的模型**（按 engine family 过滤），切换引擎会自动选该引擎可用的默认模型（whisper→tiny，sherpa→SenseVoice/Paraformer，faster-whisper→base）。不再把 `ggml-tiny-q5_1.bin` 显示给 sherpa-onnx / faster-whisper 并在运行时才报错；没有兼容模型时给出明确的导入指引（sherpa 需 `model.onnx` 或 `model.int8.onnx` + `tokens.txt`；faster-whisper 需 `model.bin`）。GPU 仅 whisper.cpp 生效。
9. **模型分级（依据《模型.xlsx》）**：识别参数新增「**模型分级**」下拉：全部分级 / 轻量级 / 均衡主力 / 高精度 / 中文优化，与「推理引擎 → 本地模型」两级联动过滤。映射：whisper.cpp 与 faster-whisper 的 tiny/base=轻量级、small/medium=均衡主力、large-v3-turbo=高精度；sherpa-onnx 的 SenseVoiceSmall、Paraformer-zh=中文优化，Whisper ONNX=均衡主力。分级文案同步为「轻量级 / 均衡主力 / 高精度 / 中文优化」。
10. **跨端同步与版本 0.5.0**
   - Windows 桌面、CLI 与 Android 共享核心的 USLT/SYLT 拆分、回读校验与重试、新默认值全部生效；Android 同步：默认中文、默认 LRC+TXT 格式项、默认勾选 SYLT 并新增 USLT 独立复选框、加入音频后自动开始识别、失败/取消任务点击「开始识别」自动重试（`RecognizeService.retryFailed`）。
   - `kVersion`、CMake 工程版本、Windows 资源（app.rc / app.res）、NSIS `APP_VERSION`、Android `versionCode 6 / versionName 0.5.0`、Linux 打包脚本全部升至 **0.5.0**。

## 验证摘要（v0.5.0）

- **构建**：`tools\build-win-gui.cmd` 与 `tools\build-win-core.cmd` 通过（Qt 6.11.2 MinGW / MSVC）；核心单元测试全部通过；GUI 内嵌资源生效（`FileVersion=0.5.0`、`ProductVersion=0.5.0`、`FileDescription=EchoLRC offline audio transcription and lyric generation`）。
- **默认值（离屏、全新隔离配置）**：`language=zh`、`formats=1001`（LRC+TXT）、`embedSylt=1`、`embedUslt=0`、`gpu=1`、`backup=1`（由界面/配置核对），模型下拉不再显示不兼容的 ggml 模型。
- **模型分级过滤（离屏，带测试模型库）**：whisper.cpp 全部 5 个分级模型；`light` → base+tiny；`balanced` → small+medium；`high` → large-v3-turbo；`chinese` → 无匹配（提示）；sherpa-onnx → paraformer-zh/sense-voice（中文优化）+ whisper-base（均衡主力）；faster-whisper → base（轻量级）、small/medium（均衡主力）、large-v3-turbo（高精度）。
- **真实音频端到端（用户提供的桌面《金主3.mp3》截取的 12 秒片段）**：经 GUI 测试钩子把两段音频加入队列 → **自动开始**、依次完成 2/2（含演示任务共 3 done / 0 failed）；生成 `clipA/B.lrc`、`clipA/B.txt`、`clipA/B.mp3.bak`；`clipA.mp3` 内嵌标签 `USLT: 无 / SYLT: 有（1 句）`（默认只 SYLT）并回读校验成功。
- **内嵌读写（真实 MP3 样本）**：`embed`（USLT+SYLT）、`embed --embed-uslt`（仅 USLT）、`embed --embed-sylt`（仅 SYLT）均“写入并回读校验成功”；`inspect` 能读出对应标签。
- **失败重试路径**：损坏 MP3 任务失败后由 onStart（模拟点击「开始识别」）重新排队并可再次进入识别；按钮在 failed>0 时保持可用。
- **布局回归**：既有 6 面板 QDockWidget 停靠布局测试（默认/标签页/浮动/隐藏 + 重启恢复）仍通过。

## 已知限制与说明（如实）

- **真实鼠标拖拽/双击停靠**仍依赖 Qt 原生 QDockWidget 标题栏，离屏无法验证真实交互手感；需要 Windows 桌面人工确认。
- **Android 真机**：0.5.0 的 APK 将重新构建并覆盖安装；未在真机上完整点测新增 UI（自动开始/重试/USLT 复选框/内嵌回读）；`libecholrc_jni.so` 已用 NDK 重新构建以暴露 `writeMp3LyricsEx`。
- **Linux**：核心与 CLI 由同一套源码构建；Linux GUI 由 CI 重新构建；未在真实 Linux 桌面/Wayland 环境实测 v0.5.0。
- **sherpa-onnx / faster-whisper 需要各自格式的模型**：安装包只内置 whisper.cpp 的 tiny（ggml）。界面现在不会把该模型显示给这两个引擎；要使用它们，需要按《模型.xlsx》/`MODEL_DOWNLOADS.md` 导入对应模型（如 SenseVoiceSmall / Paraformer-zh ONNX 或 faster-whisper CTranslate2 目录）。本轮没有额外下载或内置这些大模型。
- 模型分级中「中文优化」只在 sherpa-onnx（SenseVoice/Paraformer）有匹配模型；whisper.cpp / faster-whisper 下选择该分级会提示无匹配（符合《模型.xlsx》）。
- Windows 静默安装自动化验证仍受本机非管理员环境限制；实际安装请在本机 UAC 确认。
- 旧配置迁移只发生一次（`defaultsRevision` < 2）；迁移后你仍可在界面中改回任意默认项。

## 亮点

EchoLRC 0.5.0 是**纯本地离线**的音频转文字 / 歌词 / 字幕工具，覆盖 Windows x64 桌面端、Linux CLI 包与 Android arm64-v8a 应用。

- **可停靠工作区**：项目目录、任务队列、识别参数、播放器、时间轴、歌词校对六个 QDockWidget 工具窗口，可拖动停靠、合并标签、浮动、隐藏与布局持久化。
- **项目目录树**：选择文件夹作为项目根，懒加载目录树，双击/右键把音频加入队列。
- **多引擎全本地推理**：whisper.cpp、sherpa-onnx、faster-whisper（嵌入式 Python + CTranslate2），按引擎/分级筛选模型。
- **多格式输入、导出**：MP3/WAV/FLAC/M4A；LRC/SRT/VTT/TXT；USLT/SYLT 独立开关，写入后回读校验与重试。
- **离线隐私**：无账号、无遥测、无广告、无联网代码。

## 下载（待发布资产）

| 平台 | 文件 |
|---|---|
| Windows x64 | `EchoLRC-0.5.0-win64-setup.exe` |
| Linux x64 GUI | `EchoLRC-0.5.0-linux-x64-gui` |
| Linux x64 deb/rpm | `echolrc_0.5.0_amd64.deb` / `echolrc-0.5.0-1.x86_64.rpm` |
| Linux ARM64 deb/rpm | `echolrc_0.5.0_arm64.deb` / `echolrc-0.5.0-1.aarch64.rpm` |
| Android arm64-v8a | `EchoLRC-0.5.0-arm64-v8a-release.apk` |
| 模型直链清单 | `MODEL_DOWNLOADS.md` |

校验值见 `dist/SHA256SUMS.txt`。

## 快速开始

```text
echolrc transcribe song.mp3 --language zh --formats lrc,txt --embed-sylt
echolrc embed song.mp3 song.lrc --embed-sylt
echolrc inspect song.mp3
```

## 第三方与许可

GPL-3.0-or-later（EchoLRC 本体），whisper.cpp/ggml (MIT), sherpa-onnx (Apache-2.0), ONNX Runtime (MIT), faster-whisper (MIT), CTranslate2 (MIT), PyAV (BSD-3-Clause), miniz (MIT), TagLib (MPL-2.0 / LGPL-2.1), utfcpp (Boost-1.0), nlohmann/json (MIT), Qt (LGPL-3.0/GPL-3.0), FFmpeg (Windows GPL build; Android LGPL-2.1+), AndroidX/Material (Apache-2.0)。模型权重的许可由各自上游仓库决定，详见 `THIRD_PARTY_NOTICES.md`。
