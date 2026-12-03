# Platform layer: one implementation per OS (docs/PLAN.md section 3).
if(APPLE)
  enable_language(OBJCXX)
  add_library(snails_platform STATIC macos/plat_macos.mm macos/metal_device.mm input_source.cpp)
  target_compile_options(snails_platform PRIVATE -fobjc-arc)
  target_link_libraries(snails_platform PUBLIC brain
    "-framework Cocoa" "-framework Metal" "-framework QuartzCore" "-framework GameController"
    "-framework AudioToolbox" "-framework CoreAudio")
  target_include_directories(snails_platform PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/macos)
elseif(VITA)
  # vitasdk: GXM, with the shaders compiled at startup by SceShaccCg (libshacccg.suprx).
  add_library(snails_platform STATIC vita/plat_vita.cpp vita/gxm_device.cpp input_source.cpp)
  target_link_libraries(snails_platform PUBLIC brain
    SceGxm_stub SceDisplay_stub SceCtrl_stub SceTouch_stub SceAudio_stub SceAppUtil_stub SceAppMgr_stub
    SceShaccCg_stub SceSysmodule_stub SceKernelDmacMgr_stub SceCommonDialog_stub pthread)
  target_include_directories(snails_platform PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/vita)
elseif(WIN32)
  # Win32, WGL (OpenGL 3.3 core, the GL device shared with Linux), XInput (loaded at runtime), WASAPI.
  add_library(snails_platform STATIC windows/plat_windows.cpp gl/gl_device.cpp input_source.cpp)
  target_link_libraries(snails_platform PUBLIC brain user32 gdi32 opengl32 ole32)
  target_include_directories(snails_platform PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/gl)
elseif(CMAKE_SYSTEM_NAME STREQUAL "Linux")
  # X11, GL and ALSA are loaded at runtime (dlopen): only libc, libdl and pthreads are linked.
  add_library(snails_platform STATIC linux/plat_linux.cpp gl/gl_device.cpp input_source.cpp)
  find_package(Threads REQUIRED)
  target_link_libraries(snails_platform PUBLIC brain Threads::Threads ${CMAKE_DL_LIBS})
  target_include_directories(snails_platform PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/gl)
else()
  message(STATUS "No platform layer for ${CMAKE_SYSTEM_NAME} yet: building tools and tests only")
  return()
endif()
target_include_directories(snails_platform PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
