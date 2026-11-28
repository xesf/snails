#pragma once
// Global services the original reached through BrainGame's statics (BrainGame.Rand,
// BrainGame.Settings, ...). The engine owns one instance; ported code calls services().

#include "core/random.h"

namespace brain {

struct EngineSettings {  // the BrainSettings values used so far; filled in by the settings port
  f32 explosion_max_velocity = 20;
  f32 explosion_min_velocity = 15;
  i32 explosion_particles = 6;
};

class ResourceManager;
class GfxDevice;

struct Services {
  DotNetRandom rand;  // BrainGame.Rand
  EngineSettings settings;
  ResourceManager* resources = nullptr;  // BrainGame.ResourceManager
  GfxDevice* device = nullptr;           // BrainGame.Graphics
  i32 screen_width = 1280;               // BrainGame.ScreenWidth (the back buffer: PresentationNative size)
  i32 screen_height = 720;
};

Services& services();

}  // namespace brain
