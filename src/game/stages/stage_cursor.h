#pragma once
// Port of SnailsEngine/Stages/StageCursor.cs: the cursor on the stage. It selects tools, places them,
// pans and pinches the map, and hands itself to HUD items and objects it hovers (ICursorInteractable).

#include "audio/audio_managers.h"
#include "effects/transform_effects.h"
#include "graphics/object2d.h"
#include "graphics/sprite_animation.h"

namespace snails {

using namespace brain;

class CursorInteractable;
class ToolObject;

enum class CursorType : u8 { NoAction, Select, Dropping, OutOfStock, ToolCursor, PanningMap };
enum class StageCursorActionStatus : u8 { None, Action, DroppingObject };

class StageCursor : public Object2D {
 public:
  bool end_pan_ease_out_enabled = true;
  Vector2 screen_position() const;  // BrainGame.GameCursor.Position
  void set_screen_position(Vector2 p);
  bool is_interacting_with_object() const { return state_ == State::InteractingWithObject; }
  bool can_use_tools() const;

  void initialize();
  void load_content();
  void controller_events(const BrainGameTime& t);
  void update(const BrainGameTime& t) override;
  void draw();
  void game_lost_focus();
  void tutorial_topic_opened();
  void tutorial_topic_closed();
  void set_position_in_screen_middle();
  void set_interacting_object(CursorInteractable* obj);
  void set_cursor_position(Vector2 p);  // SetPosition
  void set_selected_tool(ToolObject* tool);
  i32 board_x() const;
  i32 board_y() const;

 private:
  enum class State : u8 { Normal, PanningMap, InteractingWithObject, TutorialOpened, PinchingMap };
  void process_interacting_object_input();
  void check_tool_action();
  bool check_current_tool_is_valid();
  bool is_cursor_tool_active() const;
  void draw_selected_tool_objects();
  void draw_selected_tool_objects_snapped();
  void end_pan();
  void set_cursor(CursorType c);

  State state_ = State::Normal;
  CursorType cursor_type_ = CursorType::NoAction, cursor_before_panning_ = CursorType::NoAction;
  bool tool_action_is_valid_ = false, is_out_of_stock_ = false, show_invalid_action_sign_ = false;
  StageCursorActionStatus action_status_ = StageCursorActionStatus::None;
  const Sprite *sprite_dropping_ = nullptr, *sprite_default_ = nullptr, *sprite_pan_ = nullptr, *sprite_before_pan_ = nullptr;
  Ref<SpriteAnimation> tool_invalid_anim_;
  Ref<ColorEffect> invalid_tool_effect_;
  f64 timer_ = 0, pan_elapsed_ = 0, pinch_time_ = 0;
  Vector2 pan_last_position_, pan_last_offset_;
  f32 pan_distance_ = 0, start_pinch_scale_ = 0;
  Ref<Sample> tool_invalid_sample_;
  CursorInteractable* interacting_object_ = nullptr;
  ToolObject* tool_ = nullptr;
};

}  // namespace snails
