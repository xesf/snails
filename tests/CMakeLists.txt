add_executable(snails_tests test_main.cpp test_core.cpp test_data.cpp)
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
