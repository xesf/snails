# Game-specific code. For now only the data schemas, which tools and the editor share with the game.
add_library(snails_game_data STATIC data/schemas.cpp)
target_include_directories(snails_game_data PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
target_link_libraries(snails_game_data PUBLIC brain)
