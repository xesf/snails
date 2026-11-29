#pragma once
// Port of SnailsEngine/Stages/HUD and Stages/IncomingMessage.cs: the gameplay HUD (info items, the
// control buttons, the tools menu, the fast-forward strips) and the messages that slide across the stage.
// The minimap (off in every shipped configuration) and the tutorial come later.

#include "audio/audio_managers.h"
#include "effects/transform_effects.h"
#include "graphics/sprite_animation.h"
#include "resources/text_font.h"
#include "tool_objects/tool_object.h"

namespace snails {

class StageCursor;
enum class CursorType : u8;

// ICursorInteractable: something on the stage or HUD that takes over the cursor while it is over it.
class CursorInteractable {
 public:
  virtual ~CursorInteractable() = default;
  virtual CursorType query_cursor() = 0;
  virtual bool query_interacting() = 0;
  virtual void cursor_action_pressed(Vector2 cursor_pos) = 0;
  virtual void cursor_action_released() = 0;
  virtual void cursor_action_selected() = 0;
  virtual bool can_accept_cursor_interaction() = 0;
};

class HUDItem {
 public:
  virtual ~HUDItem() = default;
  Vector2 size, position;
  f32 width = 0;
  bool auto_position = true;
  bool visible = false;
  virtual void initialize(Vector2 p) { position = p; }
  virtual void load_content();
  virtual void update(const BrainGameTime&) {}
  virtual void draw(SpriteBatch&) {}
  virtual void snails_stage_stats_changed() {}
  virtual void handle_input(const BrainGameTime&) {}
  virtual void mission_state_changed() {}
  virtual void time_warp_changed() {}
  virtual void stage_area_changed(const BoundingSquare&) {}

 protected:
  const TextFont* font_ = nullptr;
};

class HUDItemGoal : public HUDItem {
 public:
  void initialize(Vector2 p) override;
  void load_content() override;
  void draw(SpriteBatch& sb) override;

 private:
  const Sprite* sprite_ = nullptr;
  Vector2 sprite_position_;
};

class HUDItemSnailsCounter : public HUDItem {
 public:
  void initialize(Vector2 p) override;
  void load_content() override;
  void draw(SpriteBatch& sb) override;
  void snails_stage_stats_changed() override { update_text(); }

 private:
  void update_text();
  const Sprite* sprite_ = nullptr;
  Vector2 sprite_position_, string_position_;
  String text_;
};

class HUDItemSnailsDelivered : public HUDItem {
 public:
  void initialize(Vector2 p) override;
  void load_content() override;
  void draw(SpriteBatch& sb) override;
  void snails_stage_stats_changed() override { update_string(); }

 private:
  void update_string();
  const Sprite* sprite_ = nullptr;
  Vector2 sprite_position_, string_position_;
  String delivered_;
  i32 frame_nr_ = 0;
};

class HUDItemMissionStatus : public HUDItem {
 public:
  static constexpr f64 MISSION_STATUS_BLINK_TIME = 400;
  void initialize(Vector2 p) override;
  void update(const BrainGameTime& t) override;
  void draw(SpriteBatch& sb) override;
  void mission_state_changed() override;

 private:
  Vector2 status_position_;
  f64 blink_ = 0, expiration_ = 0;
  bool blink_visible_ = false, expires_ = false;
  String text_;
  Color color_;
};

class HUDItemTimer : public HUDItem {
 public:
  void initialize(Vector2 p) override;
  void load_content() override;
  void update(const BrainGameTime& t) override;
  void draw(SpriteBatch& sb) override;
  void stop_timer() { stopped_ = true; }

 private:
  void update_string();
  Ref<SpriteAnimation> sprite_timer_;
  const Sprite* sprite_time_warp_ = nullptr;
  Vector2 timer_position_, time_warp_position_, string_position_;
  Color timer_color_;
  String timer_string_;
  bool stopped_ = false;
  f32 time_warp_rotation_ = 0;
  f64 timer_elapsed_ = 0;  // counts down from 1000 to 0
  Ref<Sample> tick_sample_, timer_up_sample_;
};

class HUDItemControls : public HUDItem, public CursorInteractable {
 public:
  void initialize(Vector2 p) override;
  void load_content() override;
  void update(const BrainGameTime& t) override;
  void draw(SpriteBatch& sb) override;
  void mission_state_changed() override;
  void stage_area_changed(const BoundingSquare& area) override;
  void toggle_time_warp();

  CursorType query_cursor() override;
  bool query_interacting() override { return inside_; }
  void cursor_action_pressed(Vector2) override;
  void cursor_action_released() override {}
  void cursor_action_selected() override {}
  bool can_accept_cursor_interaction() override { return visible; }

 private:
  enum class ButtonType : u8 { Pause, Play, FastForward, Restart, EndStage };
  struct ControlButton {
    Vector2 position;
    ButtonType type = ButtonType::Pause;
    bool visible = true;
    BoundingCircle bs;
    Color color;
    f64 timer_ms = -1;  // UITimer(50 ms): the selection fires after a short highlight
    u64 hot_key = 0;
    void (HUDItemControls::*on_select)() = nullptr;
  };
  void add_button(ButtonType type, void (HUDItemControls::*fn)(), u64 hot_key);
  void select(ControlButton& b);
  void update_controller_bb();
  ControlButton* button_at(Vector2 p);
  void button_restart();
  void button_pause();
  void button_fast_forward() { toggle_time_warp(); }
  void button_end_mission();
  const Sprite* sprite_icon_ = nullptr;
  ControlButton buttons_[4];
  u32 button_count_ = 0;
  i32 warp_button_ = -1, end_stage_button_ = -1;
  Vector2 item_size_;
  f32 scale_ = 1;
  bool inside_ = false;
  BoundingSquare bb_controller_;
};

class IncomingMessage {
 public:
  enum class MessageType : u8 {
    ClickToStart, DeliveryStart, TimeAttackStart, MissionFailed, MissionCompleted, TimeIsUp, SnailKillerStart, SnailKingStart
  };
  explicit IncomingMessage(const BoundingSquare& stage_area) : stage_area_(stage_area) {}
  Color background_color = Color::transparent();
  bool is_active() const { return state_ != State::Inactive; }  // && !Tutorial.TopicVisible, with the tutorial
  void load_content();
  void update(const BrainGameTime& t);
  void draw(SpriteBatch& sb);
  void show(MessageType m);
  void hide() {
    visible_ = false;
    state_ = State::Inactive;
  }

 private:
  enum class PositionType : u8 { Center, Bottom };
  enum class State : u8 { Inactive, Entering, Active, Leaving };
  void show(StrView text, Color color, bool with_animation, const TextFont* font, PositionType pos, Color back);
  Array<String> lines_;
  Array<Vector2> line_offsets_;
  Vector2 position_;
  const TextFont *font_ = nullptr, *font_medium_ = nullptr, *font_big_ = nullptr;
  State state_ = State::Inactive;
  Color color_;
  f32 text_stop_position_ = 0;
  f64 pause_ = 0, message_pause_ = 0, blink_time_ = 0;
  BoundingSquare stage_area_;
  bool visible_ = false, with_animation_ = true;
  Rectangle bounding_rect_;
  Ref<Sample> inc_start_sample_, inc_end_sample_;
};

class ToolsMenu {
 public:
  ~ToolsMenu();
  BoundingSquare tools_area;
  Array<ToolObject*>& tools() { return tools_; }
  bool has_tools_to_select() const;
  i32 width() const { return sprite_ ? sprite_->width : 0; }
  void load_content();
  void increment_selection() { set_increment_selection(1); }
  void decrement_selection() { set_increment_selection(-1); }
  void update(const BrainGameTime& t);
  void draw();
  void add_tool(ToolObject* tool);  // takes ownership
  void remove_tool(ToolObject* tool);
  ToolObject* selected_tool() const;
  bool is_over(Vector2 p) const { return tools_area.contains(p); }
  void click_over_tool(Vector2 p);
  bool allow_tool_pick_up(ToolObjectType type) const;
  bool allow_add_tool_quantity(ToolObjectType type, i32 quantity);
  i32 total_tools() const;
  i32 unused_tools_count() const { return total_tools(); }
  ToolObject* any_tool_shortcut_key_pressed();  // Steam: a tool hotkey also starts the stage

 private:
  void controller_events();
  void set_increment_selection(i32 v);
  void compute_tool_positions();
  void update_tools_index();
  void select_tool();
  ToolObject* find(ToolObjectType type) const;
  i32 selected_ = -1, previous_selected_ = -1;
  Vector2 tools_area_margins_;
  Array<ToolObject*> tools_, removed_;  // removed tools stay alive: the cursor may still point at one this tick
  const Sprite* sprite_ = nullptr;
  Vector2 position_;
  i32 tools_area_sprite_bb_idx_ = 0;
  f32 tool_bottom_margin_ = 0;
};

class FastForwardStrips {
 public:
  static constexpr i32 VERTICAL_STRIP_COUNT = 5;
  static constexpr f32 STRIPS_SPEED = 0.05f;
  bool visible = false;
  void load_content(const BoundingSquare& stage_area);
  void update(const BrainGameTime& t);
  void draw(SpriteBatch& sb);

 private:
  const Sprite* sprite_ = nullptr;
  Rectangle rects_[VERTICAL_STRIP_COUNT];
  f32 x_[VERTICAL_STRIP_COUNT] = {};
  Ref<ColorEffect> blink_;
  f32 stage_right_ = 0;
};

class StageHUD {
 public:
  StageHUD();
  ~StageHUD();
  ToolsMenu tools_menu;
  BoundingSquare stage_area;
  Vector2 hud_center;
  bool is_interacting_with_cursor = false;
  bool control_buttons_visible() const { return item_controls_ && item_controls_->visible; }
  ToolObject* tool() const { return tools_menu.selected_tool(); }
  const Sprite* sprite_xbox_help() const { return sprite_xbox_help_; }

  void initialize();
  void load_content();
  void update(const BrainGameTime& t);
  void update_incoming_message(const BrainGameTime& t);
  void draw(SpriteBatch& sb);
  void stop_timer() {
    if (item_timer_) item_timer_->stop_timer();
  }
  void snails_stage_stats_changed();
  void mission_state_changed();
  void show_incoming_message(IncomingMessage::MessageType m);
  void on_stage_started();
  void time_warp_changed();
  void toggle_time_warp_button() {
    if (item_controls_) item_controls_->toggle_time_warp();
  }

 private:
  void clear_items();
  Array<HUDItem*> info_items_;
  IncomingMessage* incoming_message_ = nullptr;
  const Sprite* sprite_xbox_help_ = nullptr;
  HUDItemTimer* item_timer_ = nullptr;
  HUDItemControls* item_controls_ = nullptr;
  FastForwardStrips ff_strips_;
};

}  // namespace snails
