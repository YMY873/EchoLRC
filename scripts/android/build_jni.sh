#!/usr/bin/env bash
# Android 原生部分（JNI 库）构建辅助脚本，在 Linux/macOS（WSL 亦可）运行。
# 用法：ANDROID_NDK_HOME=/path/to/ndk/27.x bash scripts/android/build_jni.sh
set -euo pipefail
ROOT="$(cd "$(dirname "$0")/../.." && pwd)"
cd "$ROOT"
: "${ANDROID_NDK_HOME:?请设置 ANDROID_NDK_HOME 指向 NDK r27 或更新版本}"
BUILD_DIR="${BUILD_DIR:-build-android-jni}"
JOBS="${JOBS:-$(nproc 2>/dev/null || echo 4)}"
cmake -S android/app/src/main/jni -B "$BUILD_DIR" -G Ninja \
  -DCMAKE_TOOLCHAIN_FILE="$ANDROID_NDK_HOME/build/cmake/android.toolchain.cmake" \
  -DANDROID_ABI=arm64-v8a -DANDROID_PLATFORM=android-24 -DCMAKE_BUILD_TYPE=Release
cmake --build "$BUILD_DIR" -j"$JOBS"

DST="android/app/src/main/jniLibs/arm64-v8a"
mkdir -p "$DST" android/app/src/main/assets/models
cp "$BUILD_DIR/echolrc-core/libasrcore.so" "$DST/"
cp "$BUILD_DIR/libecholrc_jni.so" "$DST/"
cp third_party/ffmpeg-android/lib/libffmpeg.so "$DST/"
cp resources/models/ggml-tiny-q5_1.bin android/app/src/main/assets/models/
CXX_SHARED="$ANDROID_NDK_HOME/toolchains/llvm/prebuilt/linux-x86_64/sysroot/usr/lib/aarch64-linux-android/libc++_shared.so"
if [ -f "$CXX_SHARED" ]; then cp "$CXX_SHARED" "$DST/"; else echo "警告：未找到 libc++_shared.so，请从你的 NDK prebuilt 目录复制到 $DST"; fi
echo "JNI 库就绪：$DST；由于路径可能含中文/&，建议将 android/ 复制到 ASCII 路径后运行 gradlew assembleDebug"
