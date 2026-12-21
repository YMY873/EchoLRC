@echo off
set PATH=D:\Qt\Tools\mingw1310_64\bin;D:\Qt\6.11.2\mingw_64\bin;D:\Qt\Tools\CMake_64\bin;D:\Qt\Tools\Ninja;%PATH%
cmake -S . -B build-gui -G Ninja -DCMAKE_BUILD_TYPE=Release -DCMAKE_PREFIX_PATH=D:/Qt/6.11.2/mingw_64 -DECHOLRC_BUILD_GUI=ON -DECHOLRC_BUILD_TESTS=OFF > build-gui-configure.log 2>&1
if errorlevel 1 (echo CONFIGURE_FAIL & exit /b 1)
cmake --build build-gui --target echolrc-gui echolrc-cli -j 8 > build-gui-build.log 2>&1
if errorlevel 1 (echo BUILD_FAIL & exit /b 1)
echo BUILD_OK

