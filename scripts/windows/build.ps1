# Windows 发布构建脚本（PowerShell，适配无 bash 的 Windows 环境）
# 用法（需先安装 Qt6 MinGW、CMake、Ninja、FFmpeg、NSIS）：
#   pwsh scripts/windows/build.ps1 -QtRoot D:\Qt\6.11.2\mingw_64 -QtTools D:\Qt\Tools
# 说明：本仓库交付时在受限环境中构建，脚本记录了实际使用的命令；路径以参数为准。
param(
    [string]$QtRoot = "D:\Qt\6.11.2\mingw_64",
    [string]$QtTools = "D:\Qt\Tools",
    [string]$OutDir = "dist-win",
    [string]$Nsis = "C:\Program Files (x86)\NSIS\makensis.exe",
    [switch]$SkipGui,
    [switch]$SkipTests
)
$ErrorActionPreference = "Stop"
$PSNativeCommandUseErrorActionPreference = $false
$mingw = Join-Path $QtTools "mingw1310_64\bin"
$cmakeDir = Join-Path $QtTools "CMake_64\bin"
$ninjaDir = Join-Path $QtTools "Ninja"
$env:Path = "$mingw;$QtRoot\bin;$cmakeDir;$ninjaDir;$env:Path"

Write-Host "== 1) 核心 + CLI + 单元测试（MSVC，Windows 原生）" -ForegroundColor Cyan
# 该步骤使用 Visual Studio x64 环境；如果你只在 MinGW 下开发，可跳过本步直接做 GUI 构建
& "$cmakeDir\cmake.exe" -S . -B build-win -G Ninja -DCMAKE_BUILD_TYPE=Release -DECHOLRC_BUILD_GUI=OFF -DECHOLRC_BUILD_TESTS=ON
if ($LASTEXITCODE -ne 0) { throw "CMake configure (build-win) 失败" }
& "$cmakeDir\cmake.exe" --build build-win --target echolrc-cli echolrc-tests -j 8
if ($LASTEXITCODE -ne 0) { throw "CMake build (build-win) 失败" }
if (-not $SkipTests) {
    & ".\build-win\echolrc-tests.exe"
    if ($LASTEXITCODE -ne 0) { throw "单元测试失败" }
}

if (-not $SkipGui) {
    Write-Host "== 2) 桌面 GUI（MinGW + Qt6）" -ForegroundColor Cyan
    & "$cmakeDir\cmake.exe" -S . -B build-gui -G Ninja -DCMAKE_BUILD_TYPE=Release "-DCMAKE_PREFIX_PATH=$($QtRoot -replace '\\','/')" -DECHOLRC_BUILD_TESTS=OFF
    if ($LASTEXITCODE -ne 0) { throw "CMake configure (build-gui) 失败" }
    & "$cmakeDir\cmake.exe" --build build-gui --target echolrc-gui echolrc-cli -j 8
    if ($LASTEXITCODE -ne 0) { throw "CMake build (build-gui) 失败" }

    Write-Host "== 3) 暂存与 windeployqt" -ForegroundColor Cyan
    if (-not (Test-Path "$OutDir\EchoLRC")) { New-Item -ItemType Directory -Force "$OutDir\EchoLRC" | Out-Null }
    Copy-Item "build-gui\src\gui\echolrc-gui.exe" "$OutDir\EchoLRC\EchoLRC.exe" -Force
    Copy-Item "build-gui\echolrc-cli.exe" "$OutDir\EchoLRC\echolrc-cli.exe" -Force
    & "$QtRoot\bin\windeployqt.exe" --release --no-translations --no-system-d3d-compiler --no-opengl-sw --no-quick-import --no-svg "$OutDir\EchoLRC\EchoLRC.exe"
    & "$QtRoot\bin\windeployqt.exe" --release --no-translations "$OutDir\EchoLRC\echolrc-cli.exe"
    foreach ($dll in "libgcc_s_seh-1.dll", "libstdc++-6.dll", "libwinpthread-1.dll") {
        Copy-Item (Join-Path $mingw $dll) "$OutDir\EchoLRC\$dll" -Force
    }
    New-Item -ItemType Directory -Force "$OutDir\EchoLRC\models" | Out-Null
    Copy-Item "resources\models\*" "$OutDir\EchoLRC\models\" -Force
    Copy-Item "README.md", "LICENSE", "THIRD_PARTY_NOTICES.md" "$OutDir\EchoLRC\" -Force
    Write-Host "提示：请把 ffmpeg.exe + DLL 放到 $OutDir\EchoLRC\ffmpeg\bin\（见 BUILD.md §4.6）"

    Write-Host "== 4) NSIS 安装包" -ForegroundColor Cyan
    if (Test-Path $Nsis) {
        & $Nsis /V3 /INPUTCHARSET UTF8 "packaging\windows\installer.nsi"
        if ($LASTEXITCODE -ne 0) { throw "NSIS 编译失败" }
    } else {
        Write-Warning "未找到 NSIS：$Nsis，请安装 NSIS 3.x 或用 -Nsis 指定 makensis.exe"
    }
} else {
    Write-Host "已跳过 GUI（-SkipGui）。"
}
Write-Host "完成：产物位于 $OutDir" -ForegroundColor Green
