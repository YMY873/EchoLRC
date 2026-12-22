# EchoLRC 桌面端（Qt6 Widgets）
set(GUI_SOURCES
  main.cpp
  flowlayout.cpp
  flowlayout.h
  controls.cpp
  controls.h
  projectpanel.cpp
  projectpanel.h
  mainwindow.cpp
  mainwindow.h
  timelineview.cpp
  timelineview.h
  ui.cpp
  ui.h
  ui_strings.inc
)
add_executable(echolrc-gui WIN32 ${GUI_SOURCES})
target_link_libraries(echolrc-gui PRIVATE asrservice asrcore Qt6::Widgets Qt6::Multimedia)
target_compile_definitions(echolrc-gui PRIVATE ECHOLRC_VERSION_STR="${PROJECT_VERSION}")
if(WIN32)
  set_target_properties(echolrc-gui PROPERTIES WIN32_EXECUTABLE TRUE)
  # Windows 资源（图标、版本信息）由 scripts/windows 生成
  # 资源对象由 scripts/windows/build.ps1 用 windres 预先生成（避免中文路径导致 windres 预处理失败）
  set(_echolrc_winres "${CMAKE_SOURCE_DIR}/resources/windows/app.res")
  if(EXISTS "${_echolrc_winres}")
    # MinGW ld 在含中文/&的绝对路径下会报 cannot find；复制到构建目录并使用相对文件名传入（构建目录由 CMake 设为工作目录）
    configure_file("${_echolrc_winres}" "${CMAKE_BINARY_DIR}/echolrc_winres.o" COPYONLY)
    target_link_options(echolrc-gui PRIVATE "echolrc_winres.o")
  endif()
endif()
