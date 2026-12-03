cmake_minimum_required(VERSION 3.20)
project(snails VERSION 2.0.0 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

option(SNAILS_BUILD_TOOLS "Build snailsc and the editor" ON)
option(SNAILS_BUILD_TESTS "Build unit and content tests" ON)

if(NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
  set(CMAKE_BUILD_TYPE Debug CACHE STRING "" FORCE)
endif()

# Runtime code rules (docs/PLAN.md section 3): no exceptions, no RTTI, no standard library containers.
add_library(snails_flags INTERFACE)
if(CMAKE_CXX_COMPILER_ID MATCHES "Clang|GNU")
  target_compile_options(snails_flags INTERFACE
    -Wall -Wextra -Wshadow -Wno-unused-parameter -Wno-overloaded-virtual
    $<$<COMPILE_LANGUAGE:CXX>:-fno-exceptions -fno-rtti>)
endif()
if(CMAKE_CXX_COMPILER_ID STREQUAL "GNU")
  # GCC's -Wshadow also flags constructor parameters named like the members they set, as the port does.
  target_compile_options(snails_flags INTERFACE -Wno-shadow)
endif()
if(CMAKE_CXX_COMPILER_ID MATCHES "Clang")
  # A StrView that outlives its String (see core/str.h).
  target_compile_options(snails_flags INTERFACE $<$<COMPILE_LANGUAGE:CXX>:-Werror=dangling-gsl>)
endif()

add_subdirectory(src/brain)
add_subdirectory(src/game)
add_subdirectory(src/platform)
add_subdirectory(apps)

if(SNAILS_BUILD_TOOLS)
  add_subdirectory(tools/snailsc)
  add_subdirectory(tools/editor)
endif()

if(SNAILS_BUILD_TESTS)
  enable_testing()
  add_subdirectory(tests)
endif()
