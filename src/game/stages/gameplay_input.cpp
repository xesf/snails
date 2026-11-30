#include "stages/gameplay_input.h"

#include <strings.h>

#include "configuration/game_settings.h"

namespace snails {

namespace b = gameplay_buttons;

u64 parse_gameplay_button(StrView name) {
  static const struct { const char* n; u64 v; } names[] = {
      {"None", b::None}, {"ActionClicked", b::ActionClicked}, {"ActionDown", b::ActionDown}, {"ToolUp", b::ToolUp},
      {"ToolDown", b::ToolDown}, {"ToolReleased", b::ToolReleased}, {"TimeWarp", b::TimeWarp},
      {"CameraUp", b::CameraUp}, {"CameraDown", b::CameraDown}, {"CameraLeft", b::CameraLeft},
      {"CameraRight", b::CameraRight}, {"CursorMotion", b::CursorMotion}, {"CursorUp", b::CursorUp},
      {"CursorDown", b::CursorDown}, {"CursorLeft", b::CursorLeft}, {"CursorRight", b::CursorRight},
      {"DebugInfo", b::DebugInfo}, {"StageEditor", b::StageEditor}, {"Pause", b::Pause},
      {"CameraMotion", b::CameraMotion}, {"ActionReleased", b::ActionReleased}, {"ToolBox", b::ToolBox},
      {"ToolSalt", b::ToolSalt}, {"ToolVitamin", b::ToolVitamin}, {"ToolTrampoline", b::ToolTrampoline},
      {"ToolCopperBox", b::ToolCopperBox}, {"ToolDynamite", b::ToolDynamite}, {"ToolApple", b::ToolApple},
      {"ToolTimedBox", b::ToolTimedBox}, {"PanMapStarted", b::PanMapStarted}, {"PanMapEnded", b::PanMapEnded},
      {"CloseTutorial", b::CloseTutorial}, {"ToolTriggerBox", b::ToolTriggerBox},
      {"LoadCustomStage", b::LoadCustomStage}, {"RestartStage", b::RestartStage},
      {"PinchMapStarted", b::PinchMapStarted}, {"PinchMapEnded", b::PinchMapEnded}, {"CloseUpMap", b::CloseUpMap},
      {"ActionPressed", b::ActionPressed}, {"StageStart", b::StageStart}, {"Close", b::Close},
  };
  for (const auto& e : names)
    if (strlen(e.n) == name.len && strncasecmp(e.n, name.ptr, name.len) == 0) return e.v;
  return b::None;
}

void GameplayInput::update(const BrainGameTime& t) {
  game_buttons = b::None;
  if (MouseInput* m = mouse()) {
    if (m->clicked(MOUSE_LEFT)) game_buttons |= b::ActionClicked | b::StageStart;
    if (m->pressed(MOUSE_LEFT)) game_buttons |= b::ActionPressed;
    if (m->down(MOUSE_LEFT)) game_buttons |= b::ActionDown;
    if (m->clicked(MOUSE_LEFT)) game_buttons |= b::ActionReleased;  // a click happens on release
    if (m->down(MOUSE_RIGHT)) game_buttons |= b::PanMapStarted;
    if (m->released(MOUSE_RIGHT)) game_buttons |= b::PanMapEnded;
    scroll_value = m->scroll_wheel_transformed();
    if (scroll_value == -1) game_buttons |= b::ToolUp;
    else if (scroll_value == 1) game_buttons |= b::ToolDown;
    game_buttons |= b::CursorMotion;
    motion_position = m->position();  // ViewportRatio is 1: the mouse is already in game coordinates
  }
  GamePadInput* g = settings().gamepad_mode() || !mouse() ? gamepad() : nullptr;  // see BrainSettings
  if (g) {
    namespace x = xna_buttons;
    if (g->clicked(x::A)) game_buttons |= b::ActionClicked;
    if (g->pressed(x::A)) game_buttons |= b::ActionDown | b::ActionPressed;
    if (g->released(x::A)) game_buttons |= b::ActionReleased;
    if (g->clicked(x::B)) game_buttons |= b::CloseTutorial;
    if (g->clicked(x::LeftShoulder) || g->clicked(x::LeftTrigger)) game_buttons |= b::ToolUp;
    if (g->clicked(x::RightShoulder) || g->clicked(x::RightTrigger)) game_buttons |= b::ToolDown;
    if (g->clicked(x::X)) game_buttons |= b::ToolReleased;
    if (g->clicked(x::Y)) game_buttons |= b::TimeWarp;
    if (g->clicked(x::Back) || g->clicked(x::BigButton)) game_buttons |= b::Pause;
    game_buttons |= b::CursorMotion;
    motion_position = g->left_thumb();
    if (motion_position != Vector2() && motion_position.length() < 0.9f) motion_position = motion_position * 0.3f;
    if (g->clicked(x::DPadUp)) game_buttons = (game_buttons | b::CursorUp) & ~(u64)b::CursorMotion;
    if (g->clicked(x::DPadDown)) game_buttons = (game_buttons | b::CursorDown) & ~(u64)b::CursorMotion;
    if (g->clicked(x::DPadLeft)) game_buttons = (game_buttons | b::CursorLeft) & ~(u64)b::CursorMotion;
    if (g->clicked(x::DPadRight)) game_buttons = (game_buttons | b::CursorRight) & ~(u64)b::CursorMotion;
    if (g->clicked(x::Start)) game_buttons |= b::RestartStage;
    game_buttons |= b::CameraMotion;
    camera_motion_position = g->right_thumb();
  }
  if (KeyboardInput* k = keyboard()) {
    namespace kk = xna_keys;
    if (k->key_pressed('C')) game_buttons |= b::ToolBox;
    if (k->key_pressed('L')) game_buttons |= b::ToolSalt;
    if (k->key_pressed('R')) game_buttons |= b::ToolVitamin;
    if (k->key_pressed('T')) game_buttons |= b::ToolTrampoline;
    if (k->key_pressed('M')) game_buttons |= b::ToolCopperBox;
    if (k->key_pressed('B')) game_buttons |= b::ToolDynamite;
    if (k->key_pressed('P')) game_buttons |= b::ToolApple;
    if (k->key_pressed('K')) game_buttons |= b::ToolTimedBox;
    if (k->key_pressed('G')) game_buttons |= b::ToolTriggerBox;
    if (k->key_pressed(120)) game_buttons |= b::DebugInfo;  // F9
    if (k->key_pressed('E')) game_buttons |= b::StageEditor;
    if (k->key_pressed(114)) game_buttons |= b::LoadCustomStage;  // F3
    if (k->key_pressed(kk::Space)) game_buttons |= b::TimeWarp | b::CloseTutorial | b::StageStart;
    if (k->key_pressed(kk::Enter)) game_buttons |= b::StageStart;
    if (k->key_down(kk::Up) || k->key_down('W')) game_buttons |= b::CameraUp;
    if (k->key_down(kk::Down) || k->key_down('S')) game_buttons |= b::CameraDown;
    if (k->key_down(kk::Left) || k->key_down('A')) game_buttons |= b::CameraLeft;
    if (k->key_down(kk::Right) || k->key_down('D')) game_buttons |= b::CameraRight;
    if (k->key_down(kk::Escape)) game_buttons |= b::Pause | b::Close;
    if (k->key_down(kk::Back)) game_buttons |= b::RestartStage;
  }
  if (TouchInput* tc = touch()) {  // the same behaviour as the mouse
    if (tc->can_get_position()) {
      motion_position = tc->touch_position();
      if (motion_position != Vector2()) game_buttons |= b::CursorMotion;
    } else if (!settings().gamepad_mode()) {
      motion_position = Vector2();  // (in pad mode the stick's motion stays)
    }
    if (tc->is_tapping()) game_buttons |= b::ActionClicked | b::ActionReleased | b::StageStart;
    if (tc->is_double_tapping()) game_buttons |= b::CloseUpMap;
    if (tc->is_down()) game_buttons |= b::ActionDown;
    if (tc->was_pressed()) game_buttons |= b::ActionPressed;
    if (tc->was_released()) game_buttons |= b::ActionReleased | b::PanMapEnded;
    if (tc->start_dragging()) game_buttons |= b::PanMapStarted;
    if (tc->end_dragging()) game_buttons |= b::PanMapEnded;
    pinch_scale = 1;
    if (tc->start_pinching()) {
      game_buttons |= b::PinchMapStarted;
      pinch_scale = tc->pinch_prev_distance() != 0 ? tc->pinch_distance() / tc->pinch_prev_distance() : 1;
      pinch_center_position = tc->pinch_center();
    }
    if (tc->end_pinching()) game_buttons |= b::PinchMapEnded;
  }
  if (mouse() && keyboard()) {
    if (mouse()->down(MOUSE_LEFT) && keyboard()->control_down()) game_buttons |= b::PanMapStarted;
    if (mouse()->released(MOUSE_LEFT) && keyboard()->control_down()) game_buttons |= b::PanMapEnded;
  }
  if (on_after_update) on_after_update(*this, t);
}

}  // namespace snails
