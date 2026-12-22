# EchoLRC 打包指南（Windows / Linux / Android）

本文档覆盖三种安装包的原料、命令、产物、校验与已知问题。详细环境配置见 [BUILD.md](BUILD.md)。

## 产出清单与 SHA-256

运行后更新 `dist/SHA256SUMS.txt`（当前值可在文件内查看）。最终交付：

| 产物 | 大小（实测） | 说明 |
|---|---|---|
| `dist/EchoLRC-0.4.0-win64-setup.exe` | 约 195 MB | NSIS 3.11 安装包（Windows x64，默认申请管理员权限并安装到 Program Files）；内置 whisper.cpp、sherpa-onnx（DLL）、嵌入式 Python 3.12 + faster-whisper/CTranslate2 运行时与 tiny 模型 |
| `dist/linux/echolrc_0.4.0_amd64.deb` | 36.0 MB | Debian/Ubuntu x86_64，CLI |
| `dist/linux/echolrc_0.4.0_arm64.deb` | 35.6 MB | Debian/Ubuntu ARM64，CLI |
| `dist/linux/echolrc-0.4.0-1.x86_64.rpm` | 36.6 MB | Fedora/RHEL 系 x86_64，CLI |
| `dist/linux/echolrc-0.4.0-1.aarch64.rpm` | 36.3 MB | Fedora/RHEL 系 ARM64，CLI |
| `dist/android/EchoLRC-0.4.0-arm64-v8a-debug.apk` | 53.3 MB | Android arm64-v8a（debug 签名） |

> 文件大小四舍五入到 0.1 MB。

## 1. Windows 安装包（NSIS 3.11）

### 1.1 原料

- 编译好的 `echolrc-gui.exe`（改名 `EchoLRC.exe`，含图标/版本资源）、`echolrc-cli.exe`
- `windeployqt` 部署的 Qt6 运行时与插件（`Qt6*.dll`、`platforms/qwindows.dll`、`multimedia/`、`imageformats/`、`styles/`、`generic/`、`tls/`、`networkinformation/` 等）与 Qt 自带的 FFmpeg 运行库（`avcodec-61.dll` 等）
- MinGW 运行库：`libgcc_s_seh-1.dll`、`libstdc++-6.dll`、`libwinpthread-1.dll`
- `ffmpeg/bin/{ffmpeg.exe,ffprobe.exe,av*.dll,sw*.dll,LICENSE.txt}`（BtbN win64 GPL shared 构建）
- `models/ggml-tiny-q5_1.bin`
- `README.md`、`LICENSE`、`THIRD_PARTY_NOTICES.md`

全部放入 `dist-win/EchoLRC/`（这个目录不入 git；安装时再打进 exe）。构建与暂存的详细命令见 [BUILD.md](BUILD.md) §4.2、§4.6。

### 1.2 安装脚本要点（`packaging/windows/installer.nsi`）

- Modern UI 2：Welcome / License / Components / Directory / InstFiles / Finish + 卸载确认/进度；语言 SimpChinese + English。
- `${__FILEDIR__}\..\..` 定义为 ROOT，所有 `File` 指令使用 `${ROOT}\...` 绝对路径、`MUI_PAGE_LICENSE` 与 `MUI_ICON` 同样用绝对路径。
- 组件（Section）：
  - `SEC_APP`（必需）：主程序 + 完整 `dist-win\EchoLRC` 目录树、开始菜单/桌面快捷方式、卸载程序、HKCU `Software\EchoLRC`、`*` 文件右键「用 EchoLRC 离线识别」
  - `SEC_MODEL`：放入 `models/ggml-tiny-q5_1.bin`
  - `SEC_FFMPEG`：放入 `ffmpeg/bin/*`
  - `SEC_CLI`：`echolrc-cli.exe`
  - `SEC_DOCS`：README/LICENSE/NOTICES
- 使用默认全选；安装位置 `$PROGRAMFILES64\EchoLRC`（`RequestExecutionLevel admin`，运行时请求管理员权限）。`InstallDirRegKey HKLM "Software\EchoLRC" "InstallDir"`。桌面/开始菜单快捷方式使用 `SetShellVarContext all`，注册表写入 `HKLM\Software\EchoLRC`、`HKLM\Software\Classes\*\shell\EchoLRC` 和 `HKLM\Software\Microsoft\Windows\CurrentVersion\Uninstall\EchoLRC`（64 位系统上为 WOW6432Node 重定向）。
- 卸载：删除安装目录、快捷方式、开始菜单、右键菜单注册表、`HKCU\...\Uninstall\EchoLRC`；`Uninstall.exe` 由 NSIS 自动生成。
- 安装完成后写入卸载信息（DisplayName/Version/Publisher/URL/UninstallString/QuietUninstallString/InstallLocation/EstimatedSize）。

关于右键菜单：目前 `EchoLRC.exe "%1"` 打开主窗口并通过 `--audio` 载入该文件（`MainWindow` 的参数解析），**不会自动开始识别**；如要一键识别请改为调用 `echolrc-cli.exe transcribe "%1" --model ...`，或在后续版本中让 `--audio` 自动触发开始。

### 1.3 编译

**路径问题（实测）**：NSIS 在含中文/`&` 的路径下，`MakeNSIS` 内部模块加载与 File 路径解析曾出现 `can't open file`、`no files found` 和 mmap 临时文件创建失败。最终成功方式：将整个工程复制到纯 ASCII 路径（如 `E:\DSHWorkspace\_winpack`），确保 `build` 与一个可写的 `tmp` 目录存在，设置 `TEMP/TMP` 到 `tmp`，`/INPUTCHARSET UTF8` 运行。

```powershell
# 在 ASCII 路径的工程副本根目录
$env:TEMP = "E:\DSHWorkspace\_winpack\tmp"; $env:TMP = $env:TEMP
& "C:\tools\nsis-3.11\makensis.exe" /V3 /INPUTCHARSET UTF8 packaging\windows\installer.nsi
```

- **必须**提供可写的 TEMP：NSIS 会用 mmap 创建大临时文件；默认用户 TEMP 在受限环境下报 `Internal compiler error #12345: error creating mmap`。
- 若 `windres.exe`（MinGW 资源编译器）在 CMake 中编译 `app.rc` 失败或挂起：改用 Windows SDK `rc.exe` 预编译成 `resources/windows/app.res` 后重新编译 GUI（CMake 直接编译 `.res`，已在脚本中）。命令见 [BUILD.md](BUILD.md) §4.3。
- 图标必须为合法 ICO（多尺寸 PNG-in-ICO 可用）。早期用 `Bitmap.GetHicon()` 生成的 ICO 头为 0,0，NSIS 无法读取 → 用写 ICO 头/目录（PNG 条目）的方式生成（仓库内 `app.ico` 已修复）。
- `VIAddVersionKey /LANG=...` 在 NSIS 3.11 中不是合法写法，应省略 `/LANG`。
- 注册表命令值使用 NSIS 转义 `$\"...$\"`（`WriteRegStr ... "$\"$INSTDIR\EchoLRC.exe$\" $\"%1$\""`）。

本机编译结果：`204,276,961` 字节（约 194.8 MB，第四轮最终版）；早期无引擎运行时版本为 99.1 MB。复制到 `dist/`。

### 1.4 验证与已知限制

- 本环境**无法完成**静默安装验证：`Start-Process setup.exe /S ... -Wait` 在 25 s / 180 s 内未退出、安装目录未创建，因此未做「安装→运行→卸载」自动化。请在普通 Windows 桌面双击测试：
  - 选择安装目录，完成；检查桌面/开始菜单快捷方式、右键菜单；
  - 启动应用，确认模型默认选中 tiny、FFmpeg 在 `$INSTDIR\ffmpeg\bin` 被找到；
  - 控制面板「应用」中应显示 EchoLRC 0.4.0；
  - 用 `$INSTDIR\Uninstall.exe` 卸载（或设置 → 应用），确认注册表项与快捷方式清除。
- 若静默安装仅在当前沙箱失败，可用 `/S /D=C:\path`（注意 `/D` 必须是最后一个参数且路径不能加引号）。

## 2. Linux 安装包（deb / rpm，nFPM 2.49.2）

### 2.1 原料

- `build-linux/echolrc-cli`（x86_64 ELF，Zig 或原生编译）
- `build-linux-arm64/echolrc-cli`（AArch64 ELF，Zig 需 `-DGGML_CPU_REPACK=OFF`）
- `resources/models/ggml-tiny-q5_1.bin`
- `README.zh-CN.md`（打包时放入 `/usr/share/doc/echolrc/README.md`）、`THIRD_PARTY_NOTICES.md`、`LICENSE`

### 2.2 脚本

`scripts/linux/build_packages.py`（仅标准库）：

```powershell
python scripts\linux\build_packages.py `
  --x86-cli  E:\DSHWorkspace\_linux_build\build-linux\echolrc-cli `
  --arm64-cli E:\DSHWorkspace\_linux_build\build-linux-arm64-gen3\echolrc-cli `
  --models resources\models --out dist\linux --nfpm C:\tools\nfpm.exe
```

步骤：

1. 在 `dist/linux/.work/stage-{amd64,arm64}/` 布置文件：
   - `/usr/bin/echolrc-cli`（0755）
   - `/usr/bin/echolrc` → 符号链接 `echolrc-cli`
   - `/usr/share/echolrc/models/ggml-tiny-q5_1.bin`
   - `/usr/share/doc/echolrc/{README.md,THIRD_PARTY_NOTICES.md,LICENSE,copyright}`
   - postinstall 脚本：打印快速开始并提示缺 ffmpeg
2. 生成 `nfpm-{deb,rpm}-{amd64,arm64}.yaml`：`name: echolrc`、`version: 0.4.0`、`release: 1`、`section: sound`、`priority: optional`、`maintainer: lymemm <lymem@foxmail.com>`、`homepage`、`license: GPL-3.0-or-later`、`depends: [ffmpeg]`、`provides: [echolrc]`；deb 架构 `amd64`/`arm64`，rpm 架构 `x86_64`/`aarch64`；`overrides.deb.scripts.postinstall` 与 `overrides.rpm.scripts.postinstall`。
3. 调用 nFPM，并把 `TEMP/TMP/TMPDIR` 重定向到 `dist/linux/.work/tmp`（RPM 打包需要可写临时目录）。
4. 写 `SHA256SUMS-linux.txt`。

> 常见错误：`Rpm: creating payload spool: open C:\Users\...\Temp\rpm-payload-...: Access is denied` —— 没有可写的 TEMP；脚本已重定向，手动直接跑 nfpm 时请自行 `set TEMP=...`。
> `nfpm package -f cfg -p deb/rpm -t out` 的输入 `src:` 必须用存在的本地文件（nfpm 的 glob 对 `/tmp/...` 不存在路径报错）；脚本生成绝对路径 staging。

### 2.3 内容验证（本机）

- deb：`ar` 成员 `debian-binary`、`control.tar.gz`（`Package: echolrc`、`Version: 0.4.0-1`、`Architecture: amd64/arm64`、`Depends: ffmpeg`、`Provides: echolrc`、postinst 脚本存在）、`data.tar.gz` 包含全部文件（见 §2.2）。
- rpm：lead 魔数 `ed ab ee db`、签名/头部存在、payload gzip、包含 `x86_64`/`aarch64` 字符串（检查用 `python` 读取前若干字节）。
- ELF：x86_64 machine=62，AArch64 machine=183；GLIBC 符号引用最高 2.27（≤2.28 目标）；无 RPATH/RUNPATH；NEEDED 为 `libm/libpthread/libc/libdl` 及解释器。

### 2.4 在真实 Linux 上安装

```bash
# Debian / Ubuntu（先确保 ffmpeg 可用：apt install ffmpeg）
sudo apt install ./echolrc_0.4.0_amd64.deb        # 或 sudo dpkg -i ... && sudo apt -f install
echolrc doctor && echolrc models
echolrc transcribe speech-zh.mp3 --model /usr/share/echolrc/models/ggml-tiny-q5_1.bin --language zh --out /tmp/out --formats all
echolrc inspect speech-zh.mp3          # 若使用 --embed
sudo apt remove echolrc

# Fedora / RHEL 系（先启用含 ffmpeg 的仓库，如 RPM Fusion）
sudo dnf install ./echolrc-0.4.0-1.x86_64.rpm
echolrc --version
sudo dnf remove echolrc
```

**实测（Debian 13 trixie x86_64，4 vCPU / 2 GB，SSH）**：最终 amd64 deb `dpkg -i` 安装成功、`echolrc doctor` 正常；中文 MP3 识别 2 段输出 LRC/SRT/VTT/TXT；显式 `--language zh`/`en` 单文件；`batch` 混合 MP3/FLAC/M4A 且 `--language auto` 自动检测中/英文 3/3，嵌套子目录输出 LRC+SRT；`--embed` 一条命令写 USLT+SYLT 并生成 `.bak`，`inspect` 回读 2 句正确；`lrc` 转换、`config set/show`、`apt remove` 卸载与重新安装均通过。首次安装曾因 `postinst` CRLF（dpkg 报没有那个文件或目录）和 symlink 指向构建机路径失败，现脚本已改为 LF 字节写入与相对目标 `/usr/bin/echolrc-cli`。ARM64 deb、x86_64/aarch64 RPM 仅作结构/ELF 校验，未在对应发行版实机安装。Linux 版目前仅提供 CLI；GUI 源码可编译但未实测。

## 3. Android APK

构建见 [ANDROID_BUILD.md](ANDROID_BUILD.md)。打包要点：

- `android/app/build.gradle.kts` 的 `packaging.jniLibs.useLegacyPackaging = true` 把 `.so` 以未压缩方式放入 APK（便于安装/加载）；`pickFirsts` 仅保留 `libc++_shared.so` 一份。
- `androidResources.noCompress += "bin"` 确保模型不被压缩（实际 Gradle 对 assets 默认可能压缩，如发现首次复制慢可接受）。
- `abiFilters += "arm64-v8a"`：APK 仅 arm64。
- 输出 `app/build/outputs/apk/debug/app-debug.apk`，复制为 `dist/android/EchoLRC-0.4.0-arm64-v8a-debug.apk`。
- 签名：当前 debug key（自动生成在 `%USERPROFILE%\.android\debug.keystore`）；发布请用自有 release keystore（见 ANDROID_BUILD.md §5）。
- 验证：`aapt dump badging`、`aapt dump permissions`（无 INTERNET）、`apksigner verify`、`unzip -l`（4 个 `.so` + 模型）。
- 已知：在 `%LOCALAPPDATA%\Android\Sdk` 的 AVD 是 x86_64，APK 为 arm64-v8a，无法在该模拟器安装；真机 arm64 或新建 arm64 镜像的 AVD 才能运行。本机未在 Android 设备验证运行。最终 APK 约 61 MB（含完整调试信息）；发布前请换 release keystore 与 release 构建。

## 4. 校验和

```powershell
$root = (Get-Location).Path
$l = foreach ($f in (Get-ChildItem dist -Recurse -File -Include *.exe,*.deb,*.rpm,*.apk)) {
  $h = (Get-FileHash $f.FullName -Algorithm SHA256).Hash.ToLower()
  $rel = $f.FullName.Substring($root.Length + 1).Replace('\', '/')
  "$h  $rel"
}
$l | Sort-Object | Set-Content dist\SHA256SUMS.txt -Encoding ASCII
Get-Content dist\SHA256SUMS.txt
```

## 5. 清理与可重复构建

- `build-win/`、`build-gui/`、`build-linux*/`、`build-android-jni/` 均可删除重建；不要跨不同源路径复用 CMake 缓存（会报 `CMakeCache.txt directory ... is different`，删除构建目录即可）。
- `dist/linux/.work` 是中间 staging（保留用于排查；不需要入库）。
- 直接重新运行打包脚本会覆盖旧包与 `.work`。
- 仓库已 `.gitignore` 排除构建目录、`dist-win/`、`tools/`（部分）、app.res、unstripped FFmpeg .so 等；发布用 `dist/` 作为 Release 资产上传而不是提交到 Git。
- `git lfs` 不需要；已跟踪的大文件是内嵌第三方源码/库与模型（见 `git ls-files`）。如嫌体积大可在克隆后 `git lfs` 迁移，但会破坏离线开箱构建，不建议。
