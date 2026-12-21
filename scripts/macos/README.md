# EchoLRC 在 macOS 上无原生官方产物；本文件仅为使用 Homebrew 安装所需第三方源码/工具的辅助说明。
# 构建 CLI 可用：
#   brew install cmake ninja ffmpeg
#   cmake -S . -B build-macos -G Ninja -DCMAKE_BUILD_TYPE=Release -DECHOLRC_BUILD_GUI=OFF
#   cmake --build build-macos --target echolrc-cli -j
# GUI 需 Qt6（brew install qt@6）且 Qt 的 macOS 插件/权限（麦克风/文件访问）提示未测试。
echo "macOS 不在正式支持矩阵内；请参考 docs/BUILD.md 的通用 CMake 步骤。"
