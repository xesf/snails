if(NOT TARGET snails_platform)
  return()
endif()

if(NOT VITA)
  add_executable(snails-viewer viewer/main.cpp)
  target_link_libraries(snails-viewer PRIVATE snails_platform)
endif()

add_executable(snails snails/main.cpp)
target_link_libraries(snails PRIVATE snails_platform snails_game)

if(VITA)
  # eboot.bin and snails.vpk, with the content packs inside (app0:content). Build the packs first:
  # make content (they are not part of the repository).
  include("${VITASDK}/share/vita.cmake" REQUIRED)
  set(SNAILS_VITA_CONTENT "${CMAKE_SOURCE_DIR}/build/content" CACHE PATH "content packs for the .vpk")
  file(GLOB SNAILS_PACKS "${SNAILS_VITA_CONTENT}/*.spk")
  set(VPK_FILES)
  foreach(pack ${SNAILS_PACKS})
    get_filename_component(name ${pack} NAME)
    list(APPEND VPK_FILES FILE ${pack} content/${name})
  endforeach()
  vita_create_self(eboot.bin snails UNSAFE)
  vita_create_vpk(snails.vpk SNAI00001 eboot.bin VERSION 01.00 NAME "Snails" ${VPK_FILES})
endif()
