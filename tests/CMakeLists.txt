add_executable(snails_tests test_main.cpp test_core.cpp test_data.cpp test_codec.cpp)
target_link_libraries(snails_tests PRIVATE brain)
target_include_directories(snails_tests PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})
target_compile_definitions(snails_tests PRIVATE SNAILS_SOURCE_DIR="${PROJECT_SOURCE_DIR}")
add_test(NAME unit COMMAND snails_tests)

# Content test: every legacy data file must import and round-trip losslessly.
# Needs the private assets in assets/legacy (docs/PLAN.md 5.4); skipped when they are absent.
if(SNAILS_BUILD_TOOLS AND EXISTS "${PROJECT_SOURCE_DIR}/assets/legacy")
  add_test(NAME import_legacy
           COMMAND snailsc import-legacy "${PROJECT_SOURCE_DIR}/assets/legacy" "${CMAKE_BINARY_DIR}/import-test")
endif()
if(SNAILS_BUILD_TOOLS AND EXISTS "${PROJECT_SOURCE_DIR}/assets/legacy")
  add_test(NAME build_packs
           COMMAND snailsc build "${CMAKE_BINARY_DIR}/import-test" "${CMAKE_BINARY_DIR}/packs-test")
  set_tests_properties(build_packs PROPERTIES DEPENDS import_legacy)
endif()

# LZX + premultiply check against a texture shipped by the original game (needs ../SnailsGame).
set(SNAILS_ORIGINAL_CONTENT "${PROJECT_SOURCE_DIR}/../SnailsGame/Snails/Snails/Content")
if(SNAILS_BUILD_TOOLS AND EXISTS "${SNAILS_ORIGINAL_CONTENT}/images/stage-objects.xnb"
   AND EXISTS "${PROJECT_SOURCE_DIR}/assets/legacy")
  add_test(NAME xnb_matches_source
           COMMAND snailsc xnb-compare "${SNAILS_ORIGINAL_CONTENT}/images/stage-objects.xnb"
                   "${PROJECT_SOURCE_DIR}/assets/legacy/images/stage-objects.png")
endif()
