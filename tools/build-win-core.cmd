@echo off
call "C:\Program Files\Microsoft Visual Studio\2022\Community\VC\Auxiliary\Build\vcvars64.bat" >nul
set PATH=D:\Qt\Tools\CMake_64\bin;D:\Qt\Tools\Ninja;%PATH%
cmake -S . -B build-win -G Ninja -DCMAKE_BUILD_TYPE=Release -DECHOLRC_BUILD_GUI=OFF -DECHOLRC_BUILD_TESTS=ON > build-win-configure.log 2>&1
if errorlevel 1 (echo CONFIGURE_FAIL & exit /b 1)
cmake --build build-win --target echolrc-cli echolrc-tests -j 8 > build-win-build.log 2>&1
if errorlevel 1 (echo BUILD_FAIL & exit /b 1)
echo BUILD_OK

