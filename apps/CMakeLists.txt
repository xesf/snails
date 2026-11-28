if(NOT TARGET snails_platform)
  return()
endif()

add_executable(snails-viewer viewer/main.cpp)
target_link_libraries(snails-viewer PRIVATE snails_platform)
