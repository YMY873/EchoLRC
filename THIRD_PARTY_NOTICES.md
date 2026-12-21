# EchoLRC 第三方组件与许可声明

EchoLRC 本体以 **GPL-3.0-or-later** 发布。下列第三方组件随源码或安装包分发，其版权归各自作者所有。

| 组件 | 版本 | 用途 | 许可证 | 获取源码 |
|---|---|---|---|---|
| whisper.cpp / ggml | 1.9.6-dev（源码快照 2026-12-11） | 本地语音识别（含 CPU 后端） | MIT | https://github.com/ggml-org/whisper.cpp |
| TagLib | 2.1.1 | ID3v2 USLT/SYLT 歌词标签读写 | MPL-2.0 或 LGPL-2.1 | https://github.com/taglib/taglib |
| utfcpp | 5.0.1 | UTF-8 处理（TagLib 依赖） | Boost Software License 1.0 | https://github.com/nemtrif/utfcpp |
| nlohmann/json | 3.11.3 | JSON 解析与序列化 | MIT | https://github.com/nlohmann/json |
| Qt | 6.11.2（Windows 包：MinGW 静态链接 Qt 库的动态运行库） | 桌面 GUI | LGPL-3.0 / GPL-3.0 | https://www.qt.io/ |
| FFmpeg（Windows 安装包） | BtbN win64 GPL shared 构建 | 音频解码与预处理 | GPL-3.0-or-later（该构建启用了 GPL 组件） | https://github.com/BtbN/FFmpeg-Builds |
| FFmpeg（Android 内置） | 8.0.1（hzw1199 预编译） | 本地解码与重采样 | LGPL-2.1-or-later（该构建 --disable-gpl --disable-nonfree） | https://github.com/hzw1199/Android-FFmpeg-Prebuilt |
| AndroidX / Material Components | 见 android/app/build.gradle.kts | Android UI | Apache-2.0 | https://developer.android.com/jetpack |

## 合规说明

- whisper.cpp、TagLib、utfcpp、nlohmann/json 的完整源码已随本仓库 `third_party/` 内嵌，离线可构建。
- Windows 安装包中的 FFmpeg 为 GPL 构建。由于 GPL 与 GPL-3.0 兼容，EchoLRC 本体采用 GPL-3.0-or-later 发布；FFmpeg 的源码可从上述上游项目获取，EchoLRC 对 FFmpeg 未作修改。
- Android 的 FFmpeg 为 LGPL 共享库 `libffmpeg.so`，以动态链接方式与应用一起打包；其许可证文本在 `third_party/ffmpeg-android/LICENSE.LGPL.md`。
- Android 的 tiny 模型来自 whisper.cpp 官方模型仓库的 `ggml-tiny-q5_1.bin`（模型许可遵循 OpenAI Whisper 的 MIT 许可）。
- 本软件不发起任何网络请求，也不集成任何遥测、统计或广告 SDK。
