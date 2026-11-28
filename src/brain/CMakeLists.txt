add_library(brain STATIC
  core/log.cpp
  core/str.cpp
  core/file.cpp
  data/xml.cpp
  data/json.cpp
  data/record.cpp
  data/record_xml.cpp
  data/record_json.cpp
  data/record_bdf.cpp
)
target_include_directories(brain PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
target_link_libraries(brain PUBLIC snails_flags)
