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

struct Services {
  DotNetRandom rand;  // BrainGame.Rand
  EngineSettings settings;
};

Services& services();

}  // namespace brain
