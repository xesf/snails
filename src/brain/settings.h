#pragma once
// Port of BrainEngine.BrainSettings: the engine half of game-settings. Values can carry
// <Condition platform=".." | presentation=".." | useTouch=".." value=".."/> children; the first condition
// that matches wins. The platform name comes from the engine's runtime facts (docs/PLAN.md section 4)
// instead of the original's #if blocks; it uses the original names ("MacOSX", "Linux", "PSMobile", ...).

#include "data/record.h"
#include "game_services.h"

namespace brain {

enum class CursorMode : u8 { Free, SnapToControl };  // UI CursorModes
enum class GameplayMode : u8 { Retail, Demo, Beta };

class BrainSettings {
 public:
  static constexpr f32 DEFAULT_GRAVITY = 10.0f;

  virtual ~BrainSettings() = default;
  // Load(resourceName): reads the Engine (and Debug) sections. platform: "MacOSX", "Linux", "PSMobile", ...
  bool load(const Record& root, StrView platform);

  String platform;
  GameplayMode gameplay_mode = GameplayMode::Retail;
  String presentation_mode;  // PresentationModeString
  i32 native_screen_width = 0, native_screen_height = 0;                            // BrainGame.NativeScreen*
  i32 presentation_native_screen_width = 0, presentation_native_screen_height = 0;  // BrainGame.PresentationNative*
  i32 screen_width = 0, screen_height = 0;
  bool is_full_screen = false;
  f32 gravity = DEFAULT_GRAVITY;
  bool prefer_multi_sampling = true, create_app_folders = true;
  bool use_keyboard = true, use_mouse = true, use_gamepad = true, use_touch = true, with_rumble = true;
  CursorMode menu_cursor_mode = CursorMode::Free;
  // Desktops and the Steam Deck: keyboard, mouse and gamepad are all available, and the last one used
  // decides the input mode (use_mouse / use_gamepad, the menu cursor mode and the prompts).
  bool live_input_switching = false;
  bool gamepad_mode() const { return use_gamepad && !use_mouse; }
  void set_gamepad_mode(bool gamepad);
  bool use_vsync = false, use_async_loading = false;
  String navigator_content_folder, navigator_content_id, startup_screen_group, startup_screen;
  bool fps_locked = false, supports_shader_effects = false, use_achievements = true, use_leaderboards = false;
  String game_version, support_contact;
  i32 explosion_particles = 6;
  f32 explosion_min_velocity = 15, explosion_max_velocity = 20;
  bool window_always_active = false, show_sprites = true, show_bounding_boxes = false;

  f32 ratio_native_width() const { return (f32)screen_width / (f32)native_screen_width; }
  f32 ratio_native_height() const { return (f32)screen_height / (f32)native_screen_height; }
  f32 ratio_presentation_width() const { return (f32)screen_width / (f32)presentation_native_screen_width; }
  f32 ratio_presentation_height() const { return (f32)screen_height / (f32)presentation_native_screen_height; }
  String navigator_control_content_folder() const;

  void apply_to(EngineSettings& s) const;  // the values engine code reads through services()

  // GetValue<T>(name, [default], section): the setting's value after conditions. Required settings
  // (no default) log an error when missing, where the original threw.
  String get_string(StrView section, StrView name, StrView def = StrView(), bool required = false) const;
  i32 get_int(StrView section, StrView name, i32 def = 0, bool required = false) const;
  f32 get_float(StrView section, StrView name, f32 def = 0, bool required = false) const;
  bool get_bool(StrView section, StrView name, bool def = false, bool required = false) const;

 protected:
  virtual void initialize();
  const Record* value_record(StrView section, StrView name, bool required) const;
  bool evaluate_condition(const Record& cond) const;
  const Record* root_ = nullptr;
};

}  // namespace brain
