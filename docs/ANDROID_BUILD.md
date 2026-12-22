# EchoLRC Android 构建与开发指南

本文档说明如何从源码构建 Android 版 EchoLRC（Java UI + JNI C++ 核心 + 本地 whisper.cpp + 本地 FFmpeg 解码），以及如何重新打包原生库与签名。

## 1. 结构

```
android/
├─ settings.gradle.kts / build.gradle.kts / gradle.properties
├─ gradlew / gradlew.bat / gradle/wrapper/gradle-wrapper.{jar,properties}   Gradle 9.8.1
├─ local.properties                 sdk.dir=...（本地生成，不入库）
└─ app/
   ├─ build.gradle.kts              AGP 9.4.1，compileSdk 37，minSdk 26，targetSdk 36，arm64-v8a
   └─ src/main/
      ├─ AndroidManifest.xml        MainActivity、RecognizeService(dataSync)、LyricsEditActivity；无 INTERNET
      ├─ java/com/lymemm/echolrc/
      │   ├─ EchoApp.java           Application，触发 NativeCore 静态加载
      │   ├─ MainActivity.java      SAF 选音频/模型/导出目录、Spinner/CheckBox 设参、任务列表、调度服务
      │   ├─ RecognizeService.java  前台服务：复制音频→FFmpeg 解码→whisper.cpp→导出→MP3 标签；暂停/取消；持久化
      │   ├─ LyricsEditActivity.java 逐句编辑时间与文本，保存后重导
      │   ├─ TaskAdapter.java       ListView 任务卡（进度、状态、校对/导出/移除）
      │   ├─ TaskModel.java         任务模型、JSON 持久化（线程安全、读取运行中标记失败）
      │   ├─ ModelStore.java        私有模型目录、内置模型首次复制、模型分级提示
      │   ├─ NativeCore.java        JNI：transcribeWav/exportFormats/writeMp3Lyrics/readMp3Lyrics/diagnostics
      │   ├─ MediaBridge.java       JNI：convertToWav（libavformat 解码）
      │   ├─ LrcUtils.java          Java 侧 LRC/时间格式解析生成（用于审计编辑）
      │   └─ WavInfo.java           读取标准 WAV 时长
      ├─ jni/
      │   ├─ CMakeLists.txt         JNI 子工程（add_subdirectory 仓库根）
      │   ├─ echolrc_jni.cpp        核心 JNI 桥
      │   └─ media_ffmpeg.cpp       FFmpeg 解码/重采样
      ├─ jniLibs/arm64-v8a/         libasrcore.so, libecholrc_jni.so, libffmpeg.so, libc++_shared.so
      ├─ assets/models/ggml-tiny-q5_1.bin
      └─ res/                       layout、drawable、values（strings/colors/themes）、mipmap 图标
```

## 2. 环境

| 工具 | 实测 | 备注 |
|---|---|---|
| JDK | 25（`C:\Program Files\Java\jdk-25`） | 设置 `JAVA_HOME`；Gradle 9.8.1 支撑 JDK 17+ |
| Android SDK | `C:\Users\<user>\AppData\Local\Android\Sdk` | `platforms;android-37.0`、`build-tools;36.0.0`（36.1/37 也可）、`platform-tools` |
| NDK | 27.2.12479018 | 交叉编译 C++ |
| CMake | 3.30.5（Qt 工具）或 SDK 自带 | 用 NDK 的 `android.toolchain.cmake` |
| Ninja | 1.12.1 | |
| Gradle | 9.8.1（wrapper 自动下载到 `~/.gradle/wrapper/dists`） | 需要网络或本地已有分发包；首次解析 Maven 依赖需要网络/代理（之后 `--offline` 可用） |
| AGP | 9.4.1 | 已在 `android/build.gradle.kts` 和缓存 |

环境变量：

```powershell
$env:JAVA_HOME = "C:\Program Files\Java\jdk-25"
$env:ANDROID_HOME = "$env:LOCALAPPDATA\Android\Sdk"
$env:ANDROID_SDK_ROOT = $env:ANDROID_HOME
$env:ANDROID_NDK_HOME = "$env:ANDROID_HOME\ndk\27.2.12479018"
```

`android/local.properties`：

```properties
sdk.dir=C:/Users/<user>/AppData/Local/Android/Sdk
```

## 3. 第三方输入

| 输入 | 来源 | 位置 |
|---|---|---|
| whisper.cpp/ggml 源码 | 仓库 | `third_party/whisper.cpp` |
| TagLib 2.1.1、utfcpp、nlohmann/json | 仓库 | `third_party/` |
| FFmpeg 头文件与 libffmpeg.so | hzw1199/Android-FFmpeg-Prebuilt `ffmpeg-8.0.1`，LibreOffice LGPL 构建（`--disable-gpl --disable-nonfree`，AArch64，16KB 页对齐，含 MediaCodec），经 `llvm-strip --strip-unneeded` 从 73.8 MB 到 14.7 MB | `third_party/ffmpeg-android/include`、`third_party/ffmpeg-android/lib/libffmpeg.so` |
| libc++_shared.so | NDK r27 `toolchains/llvm/prebuilt/windows-x86_64/sysroot/usr/lib/aarch64-linux-android/libc++_shared.so` | `jniLibs/arm64-v8a/` |
| tiny 模型 | whisper.cpp 官方 `ggml-tiny-q5_1.bin` | `resources/models/` 与 `android/app/src/main/assets/models/` |

更新 FFmpeg 时：替换 `third_party/ffmpeg-android/include`、`lib/libffmpeg.so`。若 FFmpeg 构建依赖额外库（当前仅 `libc++_shared.so`、`libm/libz/libdl/liblog/libandroid/libmediandk` 等系统库），在 JNI CMake 链接中补上。

## 4. 构建原生库（JNI）

```powershell
$ndk = "$env:ANDROID_HOME\ndk\27.2.12479018"
cmake -S android\app\src\main\jni -B build-android-jni -G Ninja `
  -DCMAKE_TOOLCHAIN_FILE="$ndk\build\cmake\android.toolchain.cmake" `
  -DANDROID_ABI=arm64-v8a -DANDROID_PLATFORM=android-24 -DCMAKE_BUILD_TYPE=Release
cmake --build build-android-jni -j 8
```

- 使用仓库根 `CMakeLists.txt` 构建 `asrcore` 为共享库 → `build-android-jni/echolrc-core/libasrcore.so`（26.1 MB，内含 whisper.cpp、ggml、TagLib、utfcpp、json）；`libecholrc_jni.so`（0.7 MB）。
- `android/app/src/main/jni/CMakeLists.txt` 使用 `add_subdirectory(${CMAKE_CURRENT_LIST_DIR}/../../../../.. ...)` 和 `ECHOLRC_ANDROID_SHARED=ON`，并链接 `third_party/ffmpeg-android/lib/libffmpeg.so` 为共享库（只读数据和代码）。
- 将生成物复制到 `android/app/src/main/jniLibs/arm64-v8a/`：

```powershell
Copy-Item build-android-jni\echolrc-core\libasrcore.so android\app\src\main\jniLibs\arm64-v8a\
Copy-Item build-android-jni\libecholrc_jni.so android\app\src\main\jniLibs\arm64-v8a\
Copy-Item third_party\ffmpeg-android\lib\libffmpeg.so android\app\src\main\jniLibs\arm64-v8a\
Copy-Item "$ndk\toolchains\llvm\prebuilt\windows-x86_64\sysroot\usr\lib\aarch64-linux-android\libc++_shared.so" android\app\src\main\jniLibs\arm64-v8a\
Copy-Item resources\models\ggml-tiny-q5_1.bin android\app\src\main\assets\models\
```

检查：

```powershell
$nm = "$ndk\toolchains\llvm\prebuilt\windows-x86_64\bin\llvm-nm.exe"
& $nm -D build-android-jni\libecholrc_jni.so | Select-String "Java_com_lymemm_echolrc"
# Java_com_lymemm_echolrc_MediaBridge_convertToWav / NativeCore_{diagnostics,exportFormats,readMp3Lyrics,transcribeWav,writeMp3Lyrics}
```

JNI 函数签名（`NativeCore`）：

| Java native | 返回 | 说明 |
|---|---|---|
| `transcribeWav(wavPath, modelPath, language, threads, useGpu, maxChars, offset, ProgressListener)` | JSON | 用 `transcribeStandardWav`；ProgressListener 回调 `onProgress(int,String)` 映射到 10..97%。JSON：`{ok,error,duration,elapsed,language,engine,segments:[{start,end,text}]}` |
| `exportFormats(lrcText, audioName, outDir, formatsCsv, offset)` | JSON | 解析 LRC → 写所选格式到 `outDir`；`{ok,error,files[]}` |
| `writeMp3Lyrics(mp3Path, lrcText, backup)` | JSON | USLT+SYLT 写入；`{ok,error}` |
| `readMp3Lyrics(mp3Path)` | JSON | `{hasUslt,hasSylt,usltText,syltCount,error}` |
| `diagnostics()` | JSON | `{version,platform,whisperEnabled,taglibEnabled,cpuThreads}` |
| `MediaBridge.convertToWav(input, outputWav)` | String | 空=成功，否则中文错误 |

## 5. 构建 APK

**重要：路径**。`gradlew.bat` 对含 `&`/中文的路径解析失败（测试时出现 `'...\android\' is not recognized` 与 `Unable to access jarfile ...gradle-wrapper.jar`）。把 `android/` 复制到 ASCII 路径构建（这也避免 Gradle/NDK 在路径编码上的问题）：

```powershell
robocopy android E:\android_build /MIR /XD build .gradle
cd E:\android_build
.\gradlew.bat --no-daemon assembleDebug
```

- 首次需要在线解析依赖；本机通过设置 JVM 代理（Clash 127.0.0.1:7897）：

```powershell
$env:GRADLE_OPTS = "-Dhttps.proxyHost=127.0.0.1 -Dhttps.proxyPort=7897 -Dhttp.proxyHost=127.0.0.1 -Dhttp.proxyPort=7897"
.\gradlew.bat --no-daemon assembleDebug
```

- 依赖齐全后可用 `--offline`。注意：如果之前只用过旧依赖缓存，`--offline` 可能报 `No cached version of androidx.compose.runtime:runtime-annotation:1.9.0`（`activity:1.12.4 → navigationevent:1.0.2` 的传递依赖）——不要盲目离线，联网一次让 Gradle 缓存补齐；或把 `androidx.activity` 换成缓存完整的旧版本（需自行验证 API 兼容）。
- 构建输出：`app/build/outputs/apk/debug/app-debug.apk`（本机 53.3 MB）。
- 复制并重命名：`dist/android/EchoLRC-0.4.0-arm64-v8a-debug.apk`。

### 签名

- 当前 `android/app/build.gradle.kts` 的 release 也指向 debug signingConfig，`assembleDebug` 即使用 Android 自动生成的 debug keystore（`%USERPROFILE%\.android\debug.keystore`，口令通常为 `android`，alias `androiddebugkey`）。
- 发布版请添加自己的 keystore，不要提交到仓库：

```kotlin
android {
  signingConfigs {
    create("release") {
      storeFile = file(System.getenv("ECHOLRC_KEYSTORE") ?: "release.keystore")
      storePassword = System.getenv("ECHOLRC_STORE_PASSWORD")
      keyAlias = System.getenv("ECHOLRC_KEY_ALIAS")
      keyPassword = System.getenv("ECHOLRC_KEY_PASSWORD")
    }
  }
  buildTypes { getByName("release") { signingConfig = signingConfigs.getByName("release") } }
}
```

```powershell
.\gradlew.bat assembleRelease
$bt = "$env:ANDROID_HOME\build-tools\36.0.0"
& "$bt\zipalign.exe" -f -p 4 app\build\outputs\apk\release\app-release-unsigned.apk aligned.apk
& "$bt\apksigner.bat" sign --ks release.keystore --out EchoLRC-0.4.0-arm64-v8a.apk aligned.apk
& "$bt\apksigner.bat" verify --print-certs EchoLRC-0.4.0-arm64-v8a.apk
```

### 静态校验

```powershell
$bt = "$env:ANDROID_HOME\build-tools\36.0.0"
& "$bt\aapt.exe" dump badging app\build\outputs\apk\debug\app-debug.apk | Select-String "package:|sdkVersion|targetSdkVersion|uses-permission|native-code|application-label"
& "$bt\apksigner.bat" verify --print-certs app\build\outputs\apk\debug\app-debug.apk
# 检查无 INTERNET：
& "$bt\aapt.exe" dump permissions app\build\outputs\apk\debug\app-debug.apk | Select-String INTERNET
```

本机 badging 结果：package `com.lymemm.echolrc`，versionCode 4 / versionName 0.4.0，minSdk 26，targetSdk 36，native-code `arm64-v8a`，权限仅 `FOREGROUND_SERVICE`、`FOREGROUND_SERVICE_DATA_SYNC`、`POST_NOTIFICATIONS`、AndroidX 内部 `DYNAMIC_RECEIVER_NOT_EXPORTED_PERMISSION`。APK 内含 `lib/arm64-v8a/{libasrcore.so,libecholrc_jni.so,libffmpeg.so,libc++_shared.so}` 和 `assets/models/ggml-tiny-q5_1.bin`。

## 6. 运行时行为与限制

- **日志组件**：`AppLog`（`android/app/src/main/java/com/lymemm/echolrc/AppLog.java`）+ JNI 日志 sink。`AppLog.init` 在 `EchoApp.onCreate` 准备私有 `files/logs/`；Java 层事件与 C++ 核心日志（经 `NativeCore.setLogSink()` 注册的 sink 转发到 `AppLog.appendNative`）按天写入私有 `echolrc-YYYY-MM-DD.log`，再由后台单线程写出到公共 `Download/EchoLRC-Logs/echolrc-YYYY-MM-DD.log`。Android 10+ 用 `MediaStore.Downloads`：当天文件不存在时 `insert` 新文件并写 `# EchoLRC android log` 头 + 本次内容；已存在时先读本应用当天日志，再以 `"wt"` 整文件重写为「旧内容 + 本次内容」，因此同一天的多次同步不会丢失较早的日志，且不依赖各 ROM 对追加模式的支持。无需存储权限、不增加 Manifest 权限。写失败时私有文件保留，在 `EchoApp.onCreate`、`RecognizeService` 任务结束、`fail()` 与导出完成时重试。Android 8/9 直接写公共 Download（本应用不声明 `WRITE_EXTERNAL_STORAGE`，可能失败并保留在私有文件）。真机/模拟器上的实际写入尚未验证。
- **模型**：首次启动复制内置 tiny；导入模型从 SAF 选文件到私有 `files/models/`（同名覆盖）。导入 `.onnx` 只会列出，当前引擎不加载。
- **识别**：`RecognizeService` 在 `workLoop` 串行领取 PENDING 任务，`process()`：
  1. 复制 SAF/路径音频到 `files/work/<id>/source.<ext>`；
  2. `MediaBridge.convertToWav` 解码为 16k mono s16 WAV（进度 5%）；
  3. `WavInfo.durationSeconds`；
  4. `NativeCore.transcribeWav(..., opts.modelPath, opts.language, threads=min(CPU,6), useGpu=false, maxChars=0, offset=0, listener)`；
  5. `LrcUtils.fromJson` → `LrcUtils.toLrc`（`[ti:标题] [by:EchoLRC]`）；
  6. `NativeCore.exportFormats` 写 `files/output/<id>/<标题>.<fmt>`（LRC/SRT/VTT/TXT）；
  7. 若 `embedMp3 && isMp3` → `NativeCore.writeMp3Lyrics(私有副本, lrc, backup=true)`（写私有 MP3 副本，不触碰原 SAF 文件）；其它格式给出跳过提示。
- **导出到 SAF**：`MainActivity.exportSelectedTask` 重新调用 `exportFormats` 到私有目录再把文件流式写入用户选中的目录（`DocumentFile.createFile`）。覆写同名文件：Android 的 `createFile` 可能自动改名或返回已存在文件；若出现重复导出请用系统文件管理器处理。开启 MP3 内嵌时，同时导出 `<标题>.tagged.mp3`（含 USLT+SYLT 的副本）。
- **线程**：`RecognizeService.snapshot()` 在 `GLOBAL` 锁内复制任务字段到新 `TaskModel`，列表/详情不直接持有工作线程对象；`updateLrcAndExport` 同样通过快照 + 原生调用，避免先读旧字段（已知竞态已修正）。持久化在 `GLOBAL` 内以临时文件覆盖写入 `tasks.json`。
- **进程被杀**：`TaskModel.loadAll` 将 RUNNING 标记为 FAILED 并写明原因；已完成任务与结果 JSON 保留。
- **前台服务**：Android 14+ 需要 `foregroundServiceType="dataSync"`，已在 Manifest 与 `startForeground(id, notification)` 默认类型下运行（本机未在 Android 14+ 真机验证；如系统报缺类型，请为 `startForeground` 调用添加 type 参数 `ServiceInfo.FOREGROUND_SERVICE_TYPE_DATA_SYNC`）。
- **通知**：Android 13+ `POST_NOTIFICATIONS` 是运行时权限；`startRecognition` 会请求一次，拒绝不影响前台服务。
- **深色主题**：`Theme.Material3.Dark.NoActionBar`、`values-night` 同色；强制深色。按钮使用自定义 `bg_button_*` drawable 而非 Material 阴影，因此 `<Button>` 在 AppCompat 上样式稳定。

## 7. 未在 Android 设备上验证的项目

- 真机/模拟器上的 UI 布局、SAF 选择、识别、前台服务、导出。
- `Download/EchoLRC-Logs/echolrc-YYYY-MM-DD.log` 在真机上的实际写入/多次追加（尤其不同厂商 ROM 对 MediaStore `"wa"` 的支持）与 Android 8/9 无存储权限时的私有缓存回退。
- MediaCodec/FFmpeg 对特定编码的 M4A/FLAC 解码。
- 长音频（>5 分钟）未在 Android 上分块（JNI `transcribeStandardWav` 直接传入全 WAV；内存与时间随音频线性增长，长音频建议桌面处理或后续加入分块）。
- 本机 Gradle 环境为 JDK 25；若在 Android Studio 预览/模拟器上遇到工具链版本问题，请使用 JDK 17 或 21 LTS。

## 8. 相关文件

- 二进制库的许可：`THIRD_PARTY_NOTICES.md`
- 打包与签名：本文档 §5、`docs/PACKAGING.md`
- 原生核心 API：[ARCHITECTURE.md](ARCHITECTURE.md)、`include/echolrc/echolrc.h`
