if(NOT TARGET snails_platform)
  return()
endif()

if(NOT VITA)
  add_executable(snails-viewer viewer/main.cpp)
  target_link_libraries(snails-viewer PRIVATE snails_platform)
endif()

add_executable(snails snails/main.cpp)
target_link_libraries(snails PRIVATE snails_platform snails_game)
if(WIN32)
  # One self-contained snails.exe: the C++ runtime is linked in, so no MinGW DLLs ship beside it.
  target_link_options(snails PRIVATE -static -static-libgcc -static-libstdc++)
  # The release build has no console window (the log goes to %APPDATA%/Snails/log.txt); the default keeps one,
  # so `snails --replay` and the tests can print.
  option(SNAILS_WINDOWS_GUI "Windows: build snails.exe without a console window" OFF)
  if(SNAILS_WINDOWS_GUI)
    target_link_options(snails PRIVATE -mwindows)
  endif()
endif()

if(VITA)
  # eboot.bin and snails.vpk, with the content packs inside (app0:content). The packs and the LiveArea art are the
  # compiled, shipped files committed in content/ (the source assets are not in this repository; `make dist-content`
  # refreshes them from a private checkout).
  include("${VITASDK}/share/vita.cmake" REQUIRED)
  set(SNAILS_VITA_CONTENT "${CMAKE_SOURCE_DIR}/content" CACHE PATH "content packs for the .vpk")
  file(GLOB SNAILS_PACKS "${SNAILS_VITA_CONTENT}/*.spk")
  set(VPK_FILES)
  foreach(pack ${SNAILS_PACKS})
    get_filename_component(name ${pack} NAME)
    list(APPEND VPK_FILES FILE ${pack} content/${name})
  endforeach()
  # LiveArea art, made from the game's images by tools/scripts/make_vita_livearea.py (the result is committed).
  set(SNAILS_VITA_LIVEAREA "${CMAKE_SOURCE_DIR}/content/vita/livearea" CACHE PATH "icon0, bg0 and startup PNGs for the .vpk")
  if(EXISTS "${SNAILS_VITA_LIVEAREA}/icon0.png")
    list(APPEND VPK_FILES
         FILE ${SNAILS_VITA_LIVEAREA}/icon0.png sce_sys/icon0.png
         FILE ${SNAILS_VITA_LIVEAREA}/pic0.png sce_sys/pic0.png
         FILE ${SNAILS_VITA_LIVEAREA}/bg0.png sce_sys/livearea/contents/bg0.png
         FILE ${SNAILS_VITA_LIVEAREA}/startup.png sce_sys/livearea/contents/startup.png
         FILE ${CMAKE_CURRENT_SOURCE_DIR}/vita/template.xml sce_sys/livearea/contents/template.xml)
  else()
    message(STATUS "no LiveArea art in ${SNAILS_VITA_LIVEAREA}: run tools/scripts/make_vita_livearea.py")
  endif()
  # The manual (LiveArea's Manual button), from the How to Play pages: tools/scripts/make_vita_manual.py.
  set(SNAILS_VITA_MANUAL "${CMAKE_SOURCE_DIR}/content/vita/manual" CACHE PATH "001.png... for the .vpk's manual")
  file(GLOB SNAILS_MANUAL_PAGES "${SNAILS_VITA_MANUAL}/*.png")
  foreach(page ${SNAILS_MANUAL_PAGES})
    get_filename_component(name ${page} NAME)
    list(APPEND VPK_FILES FILE ${page} sce_sys/manual/${name})
  endforeach()
  vita_create_self(eboot.bin snails UNSAFE)
  vita_create_vpk(snails.vpk SNAI00001 eboot.bin VERSION 02.00 NAME "Snails" ${VPK_FILES})
endif()
