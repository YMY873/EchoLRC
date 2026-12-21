#!/usr/bin/env bash
# 获取并准备 Android 预编译 FFmpeg（LGPL 共享库 libffmpeg.so）与头文件。
# 仅供开发者更新第三方库时使用；默认使用仓库内已收好的版本，应用运行与日常构建完全离线。
set -euo pipefail
ROOT="$(cd "$(dirname "$0")/../.." && pwd)"
DST="$ROOT/third_party/ffmpeg-android"
TMP="$(mktemp -d)"
trap 'rm -rf "$TMP"' EXIT
git clone --depth 1 --filter=blob:none --sparse https://github.com/hzw1199/Android-FFmpeg-Prebuilt.git "$TMP/repo"
git -C "$TMP/repo" sparse-checkout set --no-cone '/ffmpeg-8.0.1/' '/LICENSE.md' '/README.md'
SRC="$TMP/repo/ffmpeg-8.0.1"
mkdir -p "$DST/lib" "$DST/include"
cp -r "$SRC/include/." "$DST/include/"
cp "$SRC/libffmpeg.so" "$DST/lib/libffmpeg.so"
cp "$TMP/repo/LICENSE.md" "$DST/LICENSE.LGPL.md"
cp "$TMP/repo/README.md" "$DST/UPSTREAM_README.md"
if command -v llvm-strip >/dev/null 2>&1; then
  llvm-strip --strip-unneeded "$DST/lib/libffmpeg.so"
elif [ -n "${ANDROID_NDK_HOME:-}" ]; then
  "$ANDROID_NDK_HOME/toolchains/llvm/prebuilt/linux-x86_64/bin/llvm-strip" --strip-unneeded "$DST/lib/libffmpeg.so"
fi
echo "FFmpeg Android 库已更新：$DST"
