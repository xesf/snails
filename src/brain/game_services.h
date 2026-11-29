#pragma once
// Global services the original reached through BrainGame's statics (BrainGame.Rand,
// BrainGame.Settings, ...). The engine owns one instance; ported code calls services().

#include "core/math.h"
#include "core/random.h"

namespace brain {

enum class LanguageCode : u8 { en, pt, fr, it, es, de };

struct EngineSettings {  // the BrainSettings values used so far; filled in by the settings port
  bool use_mouse = true, use_touch = false, use_gamepad = false;  // which input texts to show
  f32 explosion_max_velocity = 20;
  f32 explosion_min_velocity = 15;
  i32 explosion_particles = 6;
};

class ResourceManager;
class GfxDevice;
class SampleManager;
class MusicManager;

struct Services {
  DotNetRandom rand;  // BrainGame.Rand
  EngineSettings settings;
  ResourceManager* resources = nullptr;  // BrainGame.ResourceManager
  GfxDevice* device = nullptr;           // BrainGame.Graphics
  i32 screen_width = 1280;               // BrainGame.ScreenWidth (the back buffer: PresentationNative size)
  i32 screen_height = 720;
  LanguageCode current_language = LanguageCode::en;  // BrainGame.CurrentLanguage
  SampleManager* samples = nullptr;  // BrainGame.SampleManager
  MusicManager* music = nullptr;     // BrainGame.MusicManager
  i32 game_time_multiplier = 1;      // BrainGame.GameTime.Multiplier
  bool game_active = true;           // BrainGame.IsGameActive
  f64 real_time_ms = 0;              // wall clock (the original's DateTime.Now), advanced by the engine
  u32 rect_texture = 0;              // BrainGame.RectTexture: 1x1 white, for filled rectangles
  class AchievementsManager* achievements = nullptr;  // BrainGame.AchievementsManager
  class GamerServices* gamer_services = nullptr;       // BrainGame.GamerServices (optional)
  const class BrainSettings* brain_settings = nullptr;  // BrainGame.Settings
  class Cursor* cursor = nullptr;                       // BrainGame.GameCursor
  class ScreenNavigator* navigator = nullptr;           // BrainGame.ScreenNavigator
  class SpriteBatch* sprite_batch = nullptr;            // BrainGame.SpriteBatch
  Matrix render_transform = Matrix::identity();         // BrainGame.RenderEffect (the game's projection)
  Rectangle screen_rectangle{0, 0, 1280, 720};          // BrainGame.ScreenRectangle
  Rectangle viewport{0, 0, 1280, 720};                  // BrainGame.Viewport (target pixels)
  u32 current_target = 0;                               // the render target screens draw to
  Color clear_color = Color::black();                   // BrainGame.ClearColor
};

Services& services();

}  // namespace brain
