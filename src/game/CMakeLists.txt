# Game-specific code. For now only the data schemas, which tools and the editor share with the game.
add_library(snails_game_data STATIC data/schemas.cpp)
target_include_directories(snails_game_data PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
target_link_libraries(snails_game_data PUBLIC brain)

# The SnailsEngine port (docs/PORTING.md).
add_library(snails_game STATIC consts.cpp configuration/game_settings.cpp stages/levels.cpp
            player/player_stats.cpp player/player_profile.cpp player/players_profile_manager.cpp
            player/achievements_game.cpp screens/transitions.cpp screens/intro_screens.cpp snails_game.cpp
            effects/game_effects.cpp screens/controls/common.cpp screens/controls/loading_tip.cpp
            screens/controls/screen_bars.cpp screens/snails_screen.cpp
            screens/controls/intro_picture.cpp screens/controls/snails_menu.cpp
            screens/main_menu_screen.cpp screens/options_screen.cpp formater.cpp
            screens/controls/stage_controls.cpp screens/theme_selection.cpp
            enum_parse.cpp stages/board.cpp stages/stage_object.cpp stages/stage_stats.cpp stages/background_layer.cpp
            stages/in_game_camera.cpp stages/stage_data.cpp stages/stage.cpp stage_objects/stage_object_factory.cpp stage_objects/moving_object.cpp
  stage_objects/snail.cpp
  stage_objects/basic_objects.cpp stage_objects/box.cpp tool_objects/tool_object.cpp
  stages/gameplay_input.cpp stages/stage_cursor.cpp stages/hud/stage_hud.cpp screens/gameplay_screen.cpp
  screens/in_game_screens.cpp screens/credits_screen.cpp
  screens/awards_screen.cpp screens/how_to_play_screen.cpp tutorials/tutorial.cpp stage_objects/tutorial_sign.cpp
  stage_objects/explosion.cpp stage_objects/dynamite_box.cpp stage_objects/salt_trampoline_pickable.cpp
  stage_objects/stage_prop.cpp stage_objects/switches.cpp stage_objects/liquids.cpp
  stage_objects/lasers.cpp stage_objects/lights.cpp stages/light_manager.cpp stages/gameplay_recorder.cpp stages/stage_sound.cpp)
target_include_directories(snails_game PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
target_link_libraries(snails_game PUBLIC brain)
