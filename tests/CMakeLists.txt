add_executable(snails_tests test_main.cpp test_core.cpp test_data.cpp test_codec.cpp test_schemas.cpp test_gfx.cpp test_audio.cpp test_engine.cpp test_ui.cpp test_game_loop.cpp test_game_player.cpp)
target_link_libraries(snails_tests PRIVATE snails_game_data snails_game)
target_include_directories(snails_tests PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})
target_compile_definitions(snails_tests PRIVATE SNAILS_SOURCE_DIR="${PROJECT_SOURCE_DIR}" SNAILS_CONTENT_DIR="${CMAKE_BINARY_DIR}/content")
add_test(NAME unit COMMAND snails_tests)

# Content test: every legacy data file must import and round-trip losslessly.
# Needs the private assets in assets/legacy (docs/PLAN.md 5.4); skipped when they are absent.
if(SNAILS_BUILD_TOOLS AND EXISTS "${PROJECT_SOURCE_DIR}/assets/legacy")
  # Start from an empty folder so outputs of older importer versions cannot linger.
  add_test(NAME import_clean COMMAND ${CMAKE_COMMAND} -E rm -rf "${CMAKE_BINARY_DIR}/import-test")
  set_tests_properties(import_clean PROPERTIES FIXTURES_SETUP import_dir)
  add_test(NAME import_legacy
           COMMAND snailsc import-legacy "${PROJECT_SOURCE_DIR}/assets/legacy" "${CMAKE_BINARY_DIR}/import-test")
  set_tests_properties(import_legacy PROPERTIES FIXTURES_REQUIRED import_dir FIXTURES_SETUP imported)
endif()
if(SNAILS_BUILD_TOOLS AND EXISTS "${PROJECT_SOURCE_DIR}/assets/legacy")
  add_test(NAME build_packs
           COMMAND snailsc build "${CMAKE_BINARY_DIR}/import-test" "${CMAKE_BINARY_DIR}/packs-test")
  set_tests_properties(build_packs PROPERTIES FIXTURES_REQUIRED imported)
  add_test(NAME verify_sources COMMAND snailsc verify "${CMAKE_BINARY_DIR}/import-test")
  set_tests_properties(verify_sources PROPERTIES FIXTURES_REQUIRED imported)
endif()

# LZX + premultiply check against a texture shipped by the original game (needs ../SnailsGame).
set(SNAILS_ORIGINAL_CONTENT "${PROJECT_SOURCE_DIR}/../SnailsGame/Snails/Snails/Content")
if(SNAILS_BUILD_TOOLS AND EXISTS "${SNAILS_ORIGINAL_CONTENT}/images/stage-objects.xnb"
   AND EXISTS "${PROJECT_SOURCE_DIR}/assets/legacy")
  add_test(NAME xnb_matches_source
           COMMAND snailsc xnb-compare "${SNAILS_ORIGINAL_CONTENT}/images/stage-objects.xnb"
                   "${PROJECT_SOURCE_DIR}/assets/legacy/images/stage-objects.png")
endif()

# Bot-made replays (tools/scripts/replay_bot.py): each must play to the end and pass at its medal. They run on the
# compiled packs committed in content/, so they need no source assets.
if(TARGET snails AND EXISTS "${PROJECT_SOURCE_DIR}/content/core.spk")
  file(GLOB SNAILS_BOT_REPLAYS "${CMAKE_CURRENT_SOURCE_DIR}/replays/bot/*.SGD")
  foreach(replay ${SNAILS_BOT_REPLAYS})
    get_filename_component(replay_name ${replay} NAME_WE)
    add_test(NAME replay_${replay_name} COMMAND snails --replay "${replay}" WORKING_DIRECTORY "${PROJECT_SOURCE_DIR}")
    set_tests_properties(replay_${replay_name} PROPERTIES ENVIRONMENT "SNAILS_CONTENT=${PROJECT_SOURCE_DIR}/content")
  endforeach()
endif()
