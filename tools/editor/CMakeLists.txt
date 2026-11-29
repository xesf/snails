# snails-editor: the stage editor on the real engine (docs/PLAN.md section 7).
if(NOT TARGET snails_platform OR VITA)
  return()
endif()
add_executable(snails-editor main.cpp imui.cpp)
target_link_libraries(snails-editor PRIVATE snails_platform snails_game snails_game_data)
