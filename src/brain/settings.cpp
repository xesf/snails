#include "settings.h"

#include "core/log.h"

namespace brain {

bool BrainSettings::load(const Record& root, StrView p) {
  root_ = &root;
  platform = p;
  initialize();
  return true;
}

String BrainSettings::navigator_control_content_folder() const {
  return String::format("%s/controls", navigator_content_folder.c_str());
}

const Record* BrainSettings::value_record(StrView section, StrView name, bool required) const {
  // SelectRecord(section + "\\" + name): the section name is not checked, so a setting is found in the
  // first section that has it (ShowTheInstructionBar, read from Game, lives under Debug).
  String path = String::format("%.*s\\%.*s", (int)section.len, section.ptr, (int)name.len, name.ptr);
  const Record* r = root_ ? root_->select_record(path) : nullptr;
  if (!r || !r->field("value")) {
    if (required)
      BRAIN_LOG_ERROR("Settings with name [%.*s] does not exist in the game settings file", (int)name.len, name.ptr);
    return nullptr;
  }
  for (const Record& c : r->children)
    if (c.name == StrView("Condition") && evaluate_condition(c)) return &c;
  return r;
}

// EvaluateCondition: any matching attribute makes the condition true. Values are read as they are at
// this point of loading (useTouch compares with UseTouch as loaded so far, as in the original).
bool BrainSettings::evaluate_condition(const Record& c) const {
  bool cond = false;
  if (const Field* f = c.field("platform"))
    if (f->value.type != FieldType::Null && legacy::to_string(f->value) == platform.view()) cond = true;
  if (const Field* f = c.field("presentation"))
    if (f->value.type != FieldType::Null && legacy::to_string(f->value) == presentation_mode.view()) cond = true;
  if (const Field* f = c.field("useTouch")) {
    bool b = false;
    if (f->value.type != FieldType::Null && legacy::to_bool(f->value, b) && b == use_touch) cond = true;
  }
  return cond;
}

String BrainSettings::get_string(StrView s, StrView n, StrView def, bool req) const {
  const Record* r = value_record(s, n, req);
  return r ? r->get_string("value", def) : String(def);
}
i32 BrainSettings::get_int(StrView s, StrView n, i32 def, bool req) const {
  const Record* r = value_record(s, n, req);
  return r ? r->get_int("value", def) : def;
}
f32 BrainSettings::get_float(StrView s, StrView n, f32 def, bool req) const {
  const Record* r = value_record(s, n, req);
  return r ? r->get_float("value", def) : def;
}
bool BrainSettings::get_bool(StrView s, StrView n, bool def, bool req) const {
  const Record* r = value_record(s, n, req);
  return r ? r->get_bool("value", def) : def;
}

void BrainSettings::initialize() {
  const char* E = "Engine";
  show_bounding_boxes = false;
  show_sprites = true;
  explosion_particles = 6;  // ExplosionEffect defaults
  explosion_min_velocity = 15;
  explosion_max_velocity = 20;
  presentation_mode = get_string(E, "PresentationMode");
  native_screen_width = get_int(E, "NativeScreenWidth", 0, true);
  native_screen_height = get_int(E, "NativeScreenHeight", 0, true);
  presentation_native_screen_width = get_int(E, "PresentationNativeScreenWidth", 0, true);
  presentation_native_screen_height = get_int(E, "PresentationNativeScreenHeight", 0, true);
  screen_width = get_int(E, "ScreenWidth", 0, true);
  screen_height = get_int(E, "ScreenHeight", 0, true);
  is_full_screen = get_bool(E, "IsFullscreen", false, true);
  gravity = get_float(E, "Gravity", DEFAULT_GRAVITY);
  prefer_multi_sampling = get_bool(E, "PreferMultiSampling", true);
  create_app_folders = get_bool(E, "CreateAppFolders", true);
  use_keyboard = get_bool(E, "UseKeyboard", true);
  use_mouse = get_bool(E, "UseMouse", true);
  use_gamepad = get_bool(E, "UseGamepad", true);
  use_touch = get_bool(E, "UseTouch", true);
  with_rumble = get_bool(E, "WithRumbble", true);
  String cursor = get_string(E, "MenuCursorMode", StrView(), true);
  menu_cursor_mode = cursor.view().equals_nocase("SnapToControl") ? CursorMode::SnapToControl : CursorMode::Free;
  live_input_switching = get_bool(E, "LiveInputSwitching", false);
  if (live_input_switching) set_gamepad_mode(false);  // start with the keyboard and mouse
  use_vsync = get_bool(E, "UseVSync", false, true);
  use_async_loading = get_bool(E, "UseAsyncLoading", false, true);
  navigator_content_folder = get_string(E, "NavigatorContentFolder", StrView(), true);
  navigator_content_id = get_string(E, "NavigatorContentId", StrView(), true);
  startup_screen_group = get_string(E, "StartupScreenGroup", StrView(), true);
  startup_screen = get_string(E, "StartupScreen", StrView(), true);
  fps_locked = get_bool(E, "FPSLocked", false, true);
  supports_shader_effects = get_bool(E, "SupportsShaderEffects", false, true);
  use_achievements = get_bool(E, "UseAchievements", true);
  use_leaderboards = get_bool(E, "UseLeaderboards", false);
  game_version = get_string(E, "GameVersion", StrView(), true);
  support_contact = get_string(E, "SupportContact", StrView(), true);
#ifndef NDEBUG
  window_always_active = get_bool("Debug", "WindowAlwaysActive", false);
  show_sprites = get_bool("Debug", "ShowSprites", true);
#endif
}

void BrainSettings::set_gamepad_mode(bool gamepad) {
  // The original's per-platform settings for these modes: the Xbox's gamepad with the cursor snapping
  // between controls, and the PC's free mouse cursor.
  use_gamepad = gamepad;
  use_mouse = !gamepad;
  menu_cursor_mode = gamepad ? CursorMode::SnapToControl : CursorMode::Free;
}

void BrainSettings::apply_to(EngineSettings& s) const {
  s.use_mouse = use_mouse;
  s.use_touch = use_touch;
  s.use_gamepad = use_gamepad;
  s.explosion_particles = explosion_particles;
  s.explosion_min_velocity = explosion_min_velocity;
  s.explosion_max_velocity = explosion_max_velocity;
}

}  // namespace brain
