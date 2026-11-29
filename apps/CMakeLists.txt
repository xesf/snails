if(NOT TARGET snails_platform)
  return()
endif()

add_executable(snails-viewer viewer/main.cpp)
target_link_libraries(snails-viewer PRIVATE snails_platform)

add_executable(snails snails/main.cpp)
target_link_libraries(snails PRIVATE snails_platform snails_game)
