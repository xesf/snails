#pragma once
// Port of SnailsEngine/StageObjects: Liquid, Water, Acid, Lava, LiquidPipe, LiquidPump, LiquidSwitch,
// LiquidTap, WaterBubble and SnailShell, with Effects/FloatingEffect.

#include "graphics/sprite_animation.h"
#include "stage_objects/moving_object.h"
#include "stage_objects/switches.h"

namespace snails {

class StageProp;

class Liquid : public StageObject {
 public:
  static constexpr f32 LIQUID_LEVEL_FULL = 1, LIQUID_LEVEL_EMPTY = 0;
  explicit Liquid(StageObjectType type) : StageObject(type) {}
  Liquid* as_liquid() override { return this; }
  BoundingSquare quadtree_collision_bb() const override { return liquid_aabb_; }
  Vector2 size() const { return size_; }
  bool is_empty() const { return liquid_level_ == LIQUID_LEVEL_EMPTY; }
  bool is_full() const { return liquid_level_ == LIQUID_LEVEL_FULL; }
  f32 liquid_level() const { return liquid_level_; }
  void copy(const StageObject& other) override;
  void initialize() override;
  void load_content() override;
  void on_collide(QuadtreeContainable& obj, i32 list_idx) override;
  void update(const BrainGameTime& t) override;
  void draw(bool shadow) override;
  void pump_liquid(f32 quantity);
  f32 get_depth(Vector2 p) const override { return p.y - liquid_aabb_.top(); }
  bool crate_tool_is_valid(const BoundingSquare& bs) override { return allow_crates_on_top_ || !bs.collides(crate_collision_bb_); }
  void init_from_record(const Record& r) override;

 protected:
  virtual void resize();
  virtual void kill_object(StageObject* o) { o->kill_by_touching_deadly_liquid(); }
  Vector2 size_{1, 1}, size_in_pixels_;
  BoundingSquare liquid_aabb_;
  f32 liquid_level_ = LIQUID_LEVEL_FULL;
  Rectangle draw_rectangle_;
  bool allow_crates_on_top_ = false;

 private:
  void add_splash_effect(Vector2 position);
  bool with_waves() const { return wave_anim_.get() != nullptr; }
  String wave_sprite_res_id_, splash_prop_id_, liquid_color_string_;
  Ref<SpriteAnimation> wave_anim_;
  const Sprite* wave_sprite_ = nullptr;
  Vector2 waves_position_;
  Color waves_blend_color_ = Color::white();
  Array<StageProp*> liquid_splashes_;
  bool with_splashes_ = false, kill_objects_on_touch_ = false;
};

class Water : public Liquid {
 public:
  Water() : Liquid(StageObjectType::Water) {}
  bool is_water() const override { return true; }
  void load_content() override;
  void stage_startup_phase_ended() override;
  void stop_samples() override;

 private:
  Ref<Sample> water_sample_;
};

class Acid : public Liquid {
 public:
  Acid() : Liquid(StageObjectType::Acid) {}
  void load_content() override;
  void initialize() override;
  void update(const BrainGameTime& t) override;
  void draw(bool shadow) override;

 private:
  struct Bubble {
    Vector2 position;
    f32 scale = 1;
    Ref<SpriteAnimation> pop;
  };
  void refresh_bubble_count() { bubble_count_ = (i32)(liquid_level_ * bubbles_.size()); }
  void randomize_scale(Bubble& b);
  const Sprite* bubble_sprite_ = nullptr;
  Array<Bubble> bubbles_;
  i32 bubble_count_ = 0;
  Ref<Sample> pop_sounds_[3];
};

class Lava : public Liquid {
 public:
  Lava() : Liquid(StageObjectType::Lava) {}

 protected:
  void resize() override {
    Liquid::resize();
    crate_collision_bb_ = liquid_aabb_;
  }
};

class LiquidPipe : public StageObject {
 public:
  enum Link : i32 { None = 0, Up = 1, Down = 2, Left = 4, Right = 8 };
  String pipe_string;
  i32 terminator = None, pump_attachment = None;
  LiquidPipe() : StageObject(StageObjectType::LiquidPipe) {}
  void copy(const StageObject& other) override;
  void initialize() override;
  void draw(bool shadow) override;
  void init_from_record(const Record& r) override;

 private:
  struct PipePart {
    i32 links = None, frame = 0, pump_attachment = None, terminator = None;
  };
  struct PartSprite {
    Vector2 position;
    i32 frame = 0;
  };
  void build_pipe();
  const PipePart* part_by_link(i32 prev, i32 next) const;
  Array<PipePart> pipe_parts_;
  Array<PartSprite> sprites_;
};

class LiquidPump : public StageObject, public Switchable {
 public:
  enum class PumpType : u8 { PumpIn, PumpOut };
  PumpType pump_type = PumpType::PumpIn;
  f32 pump_speed = 0;
  LiquidPump() : StageObject(StageObjectType::LiquidPump) {}
  Switchable* as_switchable() override { return this; }
  void load_content() override;
  void initialize() override;
  void update(const BrainGameTime& t) override;
  void draw(bool shadow) override;
  bool crate_tool_is_valid(const BoundingSquare& bs) override { return !bs.collides(crate_collision_bb_); }
  void init_from_record(const Record& r) override;
  void switch_on() override;
  void switch_off() override { stop_pump(); }
  bool is_on() const override { return working_; }

 private:
  void stop_pump();
  const Sprite *wheel1_ = nullptr, *wheel2_ = nullptr;
  Ref<SpriteAnimation> chain_anim_;
  Vector2 wheel1_pos_, wheel2_pos_;
  f32 wheel_rotation_ = 0;
  bool working_ = false;
  Ref<Sample> engine_sound_;
};

class LiquidTap : public Switch {
 public:
  enum class OpenDirection : u8 { Clockwise, CounterClockwise };
  enum class Sign : u8 { PumpIn, PumpOut };
  f32 pump_speed = 5;  // LiquidSwitch.PumpSpeed
  OpenDirection open_direction = OpenDirection::Clockwise;
  Sign sign_to_show = Sign::PumpIn;
  LiquidTap() : Switch(StageObjectType::LiquidTap) {}
  void copy(const StageObject& other) override;
  void load_content() override;
  void initialize() override;
  void update(const BrainGameTime& t) override;
  void draw(bool shadow) override;
  void init_from_record(const Record& r) override;

 protected:
  void on_snail_collided(Snail* snail) override;

 private:
  i32 direction_ = 0;
  f32 tap_rotation_ = 0;
  const Sprite *handle_sprite_ = nullptr, *sign_in_ = nullptr, *sign_out_ = nullptr, *sign_ = nullptr;
  Vector2 handle_position_, sign_position_;
  bool pumping_ = false;
  f64 elapsed_ = 0;
  u8 sign_effect_ = SPRITE_NONE;
  Ref<Sample> tap_sound_;
};

class FloatingEffect : public TransformEffect {
 public:
  i32 amplitude, interval, signal;
  f32 angle;
  FloatingEffect(f32 speed, Vector2 obj_pos, Liquid* liquid, bool has_hoover = false, i32 hoover_value = 0);
  void update(const BrainGameTime& t) override;

 private:
  Rectangle float_area() const;
  f32 speed_;
  Vector2 aux_object_position_;
  Liquid* liquid_;
  bool has_hoover_;
  i32 hoover_value_;
};

class WaterBubble : public MovingObject {
 public:
  WaterBubble() : MovingObject(StageObjectType::WaterBubble) {}
  void load_content() override;
  void float_to_surface(Liquid* water, f32 speed);
  void on_last_frame() override;
  void update(const BrainGameTime& t) override;

 private:
  enum class Status : u8 { None, Floating, BubbleOut };
  Ref<FloatingEffect> float_effect_;
  const Sprite* bubble_out_sprite_ = nullptr;
  Status status_ = Status::None;
};

class SnailShell : public MovingObject {
 public:
  static constexpr const char* ID = "SNAIL_SHELL";
  SnailShell() : MovingObject(StageObjectType::SnailShell) {}
  void load_content() override;
  void float_death(StageObject* liquid, f32 speed, bool with_hide_in_shell_animation);
  void on_last_frame() override;
  void update(const BrainGameTime& t) override;

 private:
  enum class Status : u8 { None, Hidding, Floating, Hoovering };
  void set_floating_shell_status();
  Ref<FloatingEffect> float_effect_;
  Ref<RotationEffect> rotation_effect_;
  Status status_ = Status::None;
  const Sprite *hidding_in_shell_sprite_ = nullptr, *shell_sprite_ = nullptr;
  f32 previous_position_y_ = 0;
};

}  // namespace snails
