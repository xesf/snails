#pragma once
// Port of SnailsEngine/StageObjects: Salt, Trampoline and PickableObject (coins and tool bubbles).

#include "graphics/sprite_animation.h"
#include "resources/text_font.h"
#include "stage_objects/moving_object.h"
#include "stages/hud/stage_hud.h"

namespace snails {

class Salt : public MovingObject {
 public:
  enum class SaltPosition : u8 { Left, Floor, Right, Ceiling, None };
  static constexpr const char* ID = "SALT";
  SaltPosition tile_position = SaltPosition::None;
  Salt() : MovingObject(StageObjectType::Salt) {}
  void load_content() override;
  void initialize() override;
  void after_board_initialize() override;
  void on_last_frame() override;
  void on_collide(QuadtreeContainable& obj, i32 list_idx) override;
  void update(const BrainGameTime& t) override;
  void on_enter_liquid(StageObject* liquid) override;
  void on_exit_liquid() override { dispose_from_stage(); }
  void place_on_path(f32 x, f32 y, SaltPosition pos, BoardPathNode* node);

 private:
  const Sprite* dissolving_sprite_ = nullptr;
  bool dissolving_ = false;
};

class Trampoline : public MovingObject, public CursorInteractable {
 public:
  static constexpr const char* ID = "TRAMPOLINE";
  static constexpr f32 MAX_SPEED = 90, MAX_ANGLE = 75, MIN_ANGLE = -75, MIN_SPEED_PERCENT = 30;
  static constexpr i32 NUM_TRAJECTORY_DOTS = 20, TRAJECTORY_DOTS_START_FADE_TIME = 1000;
  Trampoline();
  f32 angle() const { return angle_; }
  f32 jump_speed() const { return jump_speed_; }
  void copy(const StageObject& other) override;
  void load_content() override;
  void initialize() override;
  void update_bounding_box() override;
  void update(const BrainGameTime& t) override;
  void on_last_frame() override;
  void on_collide(QuadtreeContainable& obj, i32 list_idx) override;
  void draw(bool shadow) override;
  void foreground_draw() override;
  void init_from_record(const Record& r) override;

  CursorType query_cursor() override;
  bool query_interacting() override { return cursor_down_ || cursor_inside(); }
  void cursor_action_pressed(Vector2 cursor_pos) override;
  void cursor_action_released() override { cursor_down_ = false; }
  void cursor_action_selected() override {}
  bool can_accept_cursor_interaction() override { return true; }

 private:
  enum class DotsFade : u8 { Idle, Computing, StartFading, Fading };
  void update_controller_bb();
  void compute_jump_speed();
  void compute_trajectory_dots();
  void draw_trajectory_dots();
  bool cursor_inside() const;
  f32 angle_ = 0, jump_speed_ = 0, jump_speed_percent_ = 50, power_sprite_scale_ = 0, power_base_len_ = 0, hot_spot_rotation_ = 0,
      hot_spot_offset_len_ = 0, traj_frame_elapsed_ = 0, traj_fade_elapsed_ = 0;
  const Sprite *power_sprite_ = nullptr, *dots_sprite_ = nullptr, *base_sprite_ = nullptr, *shoot_sprite_ = nullptr,
               *idle_sprite_ = nullptr, *traj_dots_sprite_ = nullptr, *hot_spot_sprite_ = nullptr;
  bool shooting_ = false, cursor_down_ = false;
  BoundingCircle bs_controller_, bs_controller_transf_;
  Vector2 power_base_vector_, dots_position_;
  Ref<Sample> jump_sample_, throw_sample_;
  Vector2 traj_dots_[NUM_TRAJECTORY_DOTS];
  i32 traj_frame_idx_ = 0, last_dot_ = 0;
  DotsFade dots_fade_ = DotsFade::Idle;
  Color traj_dot_color_ = Color::white();
};

class PickableObject : public MovingObject {
 public:
  enum class PickableType : u8 {
    Proxy, GoldCoin, SilverCoin, CopperCoin, Dynamite, Vitamin, Apple, Box, Copper, DynamiteBoxTriggered, DynamiteBox,
    Trampoline, Salt
  };
  static constexpr f64 QUANTITY_ANIMATION_TIME = 800;
  PickableType pickable_type = PickableType::Proxy;
  i32 quantity = 1;
  PickableObject() : MovingObject(StageObjectType::PickableObject) {}
  void copy(const StageObject& other) override;
  void load_content() override;
  void initialize() override;
  void on_last_frame() override;
  void update(const BrainGameTime& t) override;
  void on_collide(QuadtreeContainable& obj, i32 list_idx) override;
  void draw(bool shadow) override;
  void init_from_record(const Record& r) override;
  static bool is_tool(PickableType t);

 private:
  void init_sprite_set();
  bool is_coin() const {
    return pickable_type == PickableType::GoldCoin || pickable_type == PickableType::SilverCoin || pickable_type == PickableType::CopperCoin;
  }
  bool picked_up_ = false, is_tool_ = false, is_coin_ = false, animate_quantity_ = false;
  const Sprite *tool_sprite_ = nullptr, *picked_sprite_ = nullptr, *bubble_sprite_ = nullptr;
  Ref<SpriteAnimation> bubble_anim_;
  const TextFont* font_ = nullptr;
  Vector2 font_position_;
  String quantity_string_;
  f64 quantity_anim_time_ = 0;
  Ref<Sample> tool_found_sample_, coin_found_sample_;
};

}  // namespace snails
