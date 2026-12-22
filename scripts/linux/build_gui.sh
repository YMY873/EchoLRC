#!/usr/bin/env bash
# EchoLRC Linux GUI（Qt 6 Widgets）构建脚本 —— 仅中文说明见 docs/LINUX_GUI_BUILD.md
# 用法：bash scripts/linux/build_gui.sh [build 目录，默认 build-linux-gui]
set -euo pipefail

ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/../.." && pwd)"
BUILD_DIR="${1:-$ROOT/build-linux-gui}"
JOBS="${JOBS:-$(nproc)}"

command -v cmake >/dev/null 2>&1 || { echo "缺少 cmake（建议 ≥ 3.21）" >&2; exit 1; }
command -v ninja >/dev/null 2>&1 || command -v make >/dev/null 2>&1 || { echo "缺少 ninja 或 make" >&2; exit 1; }

# 检查 Qt6（Widgets + Multimedia）是否可达
if ! pkg-config --exists Qt6Widgets 2>/dev/null && [ -z "${CMAKE_PREFIX_PATH:-}" ] && [ -z "${Qt6_DIR:-}" ]; then
  echo "提示：未检测到 Qt6Widgets 的 pkg-config 信息。若 Qt 装在非标准路径，请先导出："
  echo "  export CMAKE_PREFIX_PATH=\"\$HOME/Qt/6.8.0/gcc_64\"   # 或 /usr/lib/x86_64-linux-gnu/cmake"
fi

GEN=()
if command -v ninja >/dev/null 2>&1; then GEN=(-G Ninja); fi

cmake -S "$ROOT" -B "$BUILD_DIR" "${GEN[@]}" \
  -DCMAKE_BUILD_TYPE=Release \
  -DECHOLRC_BUILD_GUI=ON \
  -DECHOLRC_BUILD_TESTS=OFF \
  -DECHOLRC_BUILD_CLI=ON

cmake --build "$BUILD_DIR" --target echolrc-gui -j "$JOBS"

echo
echo "构建完成：$BUILD_DIR/src/gui/echolrc-gui"
echo "运行前请确认：X11 或 Wayland 会话、Qt 6.5+（含 Qt6Multimedia / FFmpeg 或 GStreamer 后端）、ffmpeg 在 PATH 中。"
echo "  $BUILD_DIR/src/gui/echolrc-gui"
echo "纯 Wayland：环境变量 QT_QPA_PLATFORM=wayland；XWayland 回退：QT_QPA_PLATFORM=xcb（或 ECHOLRC_QT_PLATFORM=xcb）"
echo "界面语言/主题：应用内 设置 → 界面语言（简体中文/English）、外观主题（深色/浅色/跟随系统），或启动参数 --ui-lang zh|en --ui-theme dark|light"
