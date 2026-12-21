@echo off
set PATH=D:\Qt\Tools\CMake_64\bin;D:\Qt\Tools\Ninja;%PATH%
cmake -S android\app\src\main\jni -B build-android-jni -G Ninja -DCMAKE_TOOLCHAIN_FILE="C:\Users\asus\AppData\Local\Android\Sdk\ndk\27.2.12479018\build\cmake\android.toolchain.cmake" -DANDROID_ABI=arm64-v8a -DANDROID_PLATFORM=android-24 -DCMAKE_BUILD_TYPE=Release > build-android-jni-configure.log 2>&1
if errorlevel 1 (echo CONFIGURE_FAIL & exit /b 1)
cmake --build build-android-jni -j 8 > build-android-jni-build.log 2>&1
if errorlevel 1 (echo BUILD_FAIL & exit /b 1)
echo BUILD_OK

