# EchoLRC Linux 原生/交叉构建帮助脚本
# 用法（在仓库根目录）：
#   bash scripts/linux/build.sh                    # 原生：CLI + 单元测试
#   BUILD_GUI=1 bash scripts/linux/build.sh        # 原生 + Qt6 GUI（需安装 Qt6 dev）
#   ./scripts/linux/build_packages.py --help       # 生成 deb/rpm（需 nfpm 与 Python3）
set -euo pipefail

ROOT="$(cd "$(dirname "$0")/../.." && pwd)"
cd "$ROOT"
JOBS="${JOBS:-$(nproc 2>/dev/null || echo 4)}"

echo "== EchoLRC Linux 构建：$ROOT"
if [ -n "${ZIG_EXE:-}" ]; then
  ARCH="${ZIG_TARGET_ARCH:-x86_64}"
  TC="$ROOT/cmake/toolchains/zig-linux-${ARCH/%x86_64/x86_64}.cmake"
  [ "$ARCH" = "arm64" ] && TC="$ROOT/cmake/toolchains/zig-linux-aarch64.cmake"
  BUILD_DIR="build-linux-${ARCH}"
  EXTRA=()
  [ "$ARCH" = "arm64" ] && EXTRA+=(-DGGML_CPU_REPACK=OFF)
  cmake -S . -B "$BUILD_DIR" -G Ninja -DCMAKE_BUILD_TYPE=Release \
    -DCMAKE_TOOLCHAIN_FILE="$TC" \
    -DECHOLRC_BUILD_GUI=OFF -DECHOLRC_BUILD_TESTS=OFF "${EXTRA[@]}"
  cmake --build "$BUILD_DIR" --target echolrc-cli -j"$JOBS"
  echo "完成：$BUILD_DIR/echolrc-cli"
  exit 0
fi

BUILD_DIR="${BUILD_DIR:-build-linux}"
GUI="${BUILD_GUI:-0}"
TESTS="${BUILD_TESTS:-1}"
cmake -S . -B "$BUILD_DIR" -G Ninja -DCMAKE_BUILD_TYPE=Release \
  -DECHOLRC_BUILD_GUI="$GUI" -DECHOLRC_BUILD_TESTS="$TESTS"
cmake --build "$BUILD_DIR" --target echolrc-cli -j"$JOBS"
if [ "$TESTS" = "1" ]; then
  cmake --build "$BUILD_DIR" --target echolrc-tests -j"$JOBS"
  "$BUILD_DIR/echolrc-tests"
fi
if [ "$GUI" = "1" ]; then
  cmake --build "$BUILD_DIR" --target echolrc-gui -j"$JOBS"
  echo "GUI: $BUILD_DIR/src/gui/echolrc-gui"
fi
echo "CLI: $BUILD_DIR/echolrc-cli"
echo "打 Linux 包：python3 scripts/linux/build_packages.py --x86-cli ... --arm64-cli ... --out dist/linux"
