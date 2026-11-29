#pragma once
// Port of SnailsEngine/Input/GameplayInput.cs: the gameplay buttons, built each tick from the mouse,
// keyboard, gamepad and touch devices.

#include "core/delegate.h"
#include "core/str.h"
#include "input/input.h"

namespace snails {

using namespace brain;

namespace gameplay_buttons {  // [Flags] GameplayInput.GamePlayButtons : ulong
enum : u64 {
  None = 0x0000, ActionClicked = 0x0001, ActionDown = 0x0002, ToolUp = 0x0004, ToolDown = 0x0008,
  ToolReleased = 0x0010, TimeWarp = 0x0040, CameraUp = 0x0080, CameraDown = 0x0100, CameraLeft = 0x0200,
  CameraRight = 0x0400, CursorMotion = 0x0800, CursorUp = 0x1000, CursorDown = 0x2000, CursorLeft = 0x4000,
  CursorRight = 0x8000, DebugInfo = 0x10000, StageEditor = 0x20000, Pause = 0x40000, CameraMotion = 0x80000,
  ActionReleased = 0x100000, ToolBox = 0x200000, ToolSalt = 0x400000, ToolVitamin = 0x800000,
  ToolTrampoline = 0x1000000, ToolCopperBox = 0x2000000, ToolDynamite = 0x4000000, ToolApple = 0x8000000,
  ToolTimedBox = 0x10000000, PanMapStarted = 0x20000000, PanMapEnded = 0x40000000, CloseTutorial = 0x80000000,
  ToolTriggerBox = 0x100000000ull, LoadCustomStage = 0x200000000ull, RestartStage = 0x400000000ull,
  PinchMapStarted = 0x1000000000ull, PinchMapEnded = 0x2000000000ull, CloseUpMap = 0x4000000000ull,
  ActionPressed = 0x8000000000ull, StageStart = 0x10000000000ull, Close = 0x20000000000ull,  // Close: Steam
};
}  // namespace gameplay_buttons
u64 parse_gameplay_button(StrView name);  // Enum.Parse(GamePlayButtons, name, ignoreCase: true); None if unknown

class GameplayInput : public InputBase {
 public:
  explicit GameplayInput(InputSource& src) : InputBase(src) {}
  u64 game_buttons = gameplay_buttons::None;
  i32 scroll_value = 0;
  Vector2 camera_motion_position;
  f32 pinch_scale = 0;
  Vector2 pinch_center_position;
  Delegate<void(GameplayInput&, const BrainGameTime&)> on_after_update;  // OnAfterUpdate (the gameplay recorder)

  bool is(u64 b) const { return (game_buttons & b) == b; }  // QueryActionDown / IsGameButtonSet
  bool action_clicked() const { return is(gameplay_buttons::ActionClicked); }
  bool stage_start_selected() const { return is(gameplay_buttons::StageStart); }
  bool action_down() const { return is(gameplay_buttons::ActionDown); }
  bool action_released() const { return is(gameplay_buttons::ActionReleased); }
  bool action_pressed() const { return is(gameplay_buttons::ActionPressed); }
  bool tool_up_clicked() const { return is(gameplay_buttons::ToolUp); }
  bool tool_down_clicked() const { return is(gameplay_buttons::ToolDown); }
  bool time_warp_selected() const { return is(gameplay_buttons::TimeWarp); }
  bool cursor_motion() const { return is(gameplay_buttons::CursorMotion); }
  bool camera_motion() const { return is(gameplay_buttons::CameraMotion); }
  bool action_pause() const { return is(gameplay_buttons::Pause); }
  bool map_pan_started() const { return is(gameplay_buttons::PanMapStarted); }
  bool map_pan_ended() const { return is(gameplay_buttons::PanMapEnded); }
  bool map_pinch_started() const { return is(gameplay_buttons::PinchMapStarted); }
  bool map_pinch_ended() const { return is(gameplay_buttons::PinchMapEnded); }
  bool close_tutorial_selected() const { return is(gameplay_buttons::CloseTutorial); }
  bool restart_selected() const { return is(gameplay_buttons::RestartStage); }

  void update(const BrainGameTime& t) override;
  void reset() override {
    InputBase::reset();
    game_buttons = gameplay_buttons::None;
  }
};

}  // namespace snails
