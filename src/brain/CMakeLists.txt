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
target_sources(brain PRIVATE
  codec/crc32.cpp
  codec/lz4.cpp
  codec/inflate.cpp
  codec/png.cpp
  content/rec1.cpp
  content/pack.cpp
)
target_sources(brain PRIVATE codec/wav.cpp codec/qoa.cpp)
target_sources(brain PRIVATE gfx/soft_device.cpp gfx/sprite_batch.cpp gfx/sprite_font.cpp)
target_sources(brain PRIVATE audio/mixer.cpp content/library.cpp)
target_sources(brain PRIVATE gfx/effects.cpp)
target_sources(brain PRIVATE collision/collision.cpp)
target_sources(brain PRIVATE resources/sprite.cpp resources/text_font.cpp resources/resource_manager.cpp)
target_sources(brain PRIVATE game_services.cpp effects/transform_effects.cpp graphics/object2d.cpp graphics/sprite_animation.cpp)
target_sources(brain PRIVATE graphics/camera.cpp)
target_sources(brain PRIVATE space/quadtree.cpp)
target_sources(brain PRIVATE localization/language_manager.cpp)
target_sources(brain PRIVATE input/input.cpp)
target_sources(brain PRIVATE audio/audio_managers.cpp)
target_sources(brain PRIVATE settings.cpp)
target_sources(brain PRIVATE player/achievements.cpp)
target_sources(brain PRIVATE brain_game.cpp)
target_sources(brain PRIVATE ui/ui_control.cpp ui/screen.cpp ui/controls.cpp)
