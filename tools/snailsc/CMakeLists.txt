add_library(snailsc_lib STATIC legacy_import.cpp lzx.cpp xnb.cpp verify.cpp)
target_include_directories(snailsc_lib PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
target_link_libraries(snailsc_lib PUBLIC snails_game_data)

add_executable(snailsc main.cpp)
target_link_libraries(snailsc PRIVATE snailsc_lib)
