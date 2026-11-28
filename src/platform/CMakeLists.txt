# Platform layer: one implementation per OS (docs/PLAN.md section 3).
if(APPLE)
  enable_language(OBJCXX)
  add_library(snails_platform STATIC macos/plat_macos.mm macos/metal_device.mm input_source.cpp)
  target_compile_options(snails_platform PRIVATE -fobjc-arc)
  target_link_libraries(snails_platform PUBLIC brain
    "-framework Cocoa" "-framework Metal" "-framework QuartzCore" "-framework GameController"
    "-framework AudioToolbox" "-framework CoreAudio")
else()
  message(STATUS "No platform layer for ${CMAKE_SYSTEM_NAME} yet: building tools and tests only")
  return()
endif()
target_include_directories(snails_platform PUBLIC ${CMAKE_CURRENT_SOURCE_DIR} ${CMAKE_CURRENT_SOURCE_DIR}/macos)
