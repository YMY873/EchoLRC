# EchoLRC Linux aarch64 交叉编译工具链：Zig cc/c++（glibc 2.28）
# 用法：cmake -DCMAKE_TOOLCHAIN_FILE=cmake/toolchains/zig-linux-aarch64.cmake ...
set(CMAKE_SYSTEM_NAME Linux)
set(CMAKE_SYSTEM_PROCESSOR aarch64)

if(NOT DEFINED ZIG_EXE)
  if(DEFINED ENV{ZIG_EXE})
    set(ZIG_EXE "$ENV{ZIG_EXE}")
  elseif(EXISTS "E:/DSHWorkspace/_zig/zig.exe")
    set(ZIG_EXE "E:/DSHWorkspace/_zig/zig.exe")
  else()
    message(FATAL_ERROR "请设置环境变量 ZIG_EXE 指向 zig 可执行文件")
  endif()
endif()
set(ENV{ZIG_EXE} "${ZIG_EXE}")
set(ECHOLRC_SCRIPTS "${CMAKE_CURRENT_LIST_DIR}/../../scripts/linux")

set(CMAKE_C_COMPILER "${ECHOLRC_SCRIPTS}/zig-cc-aarch64.cmd")
set(CMAKE_CXX_COMPILER "${ECHOLRC_SCRIPTS}/zig-cxx-aarch64.cmd")
set(CMAKE_AR "${ECHOLRC_SCRIPTS}/zig-ar.cmd" CACHE FILEPATH "")
set(CMAKE_RANLIB "${ECHOLRC_SCRIPTS}/zig-ranlib.cmd" CACHE FILEPATH "")
set(CMAKE_TRY_COMPILE_TARGET_TYPE STATIC_LIBRARY)
set(CMAKE_FIND_ROOT_PATH_MODE_PROGRAM NEVER)
set(CMAKE_FIND_ROOT_PATH_MODE_LIBRARY ONLY)
set(CMAKE_FIND_ROOT_PATH_MODE_INCLUDE ONLY)

