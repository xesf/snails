#pragma once
// Port of SnailsEngine/StageObjects: LaserBeam, LaserCannonBase, FixedLaserCannon, ControllableLaserCannon,
// LaserBeamMirror, LaserBeamSwitch and RotationController (IRotationControllable).

#include "effects/game_effects.h"
#include "graphics/sprite_animation.h"
#include "stage_objects/moving_object.h"
#include "stage_objects/switches.h"
#include "stages/hud/stage_hud.h"

namespace snails {

class LaserCannonBase;
class LaserBeamMirror;
class LaserBeamSwitch;

enum class LaserBeamColor : u8 { Cyan, Magenta, Green };
Color laser_xna_color(LaserBeamColor c);
LaserBeamColor parse_laser_color(StrView s, LaserBeamColor def);

class LaserBeam : public MovingObject {
 public:
  static constexpr const char* LASER_BEAM_ID = "LASER_BEAM";
  LaserBeamColor laser_color = LaserBeamColor::Cyan;
  LaserBeam() : MovingObject(StageObjectType::LaserBeam) {}
  // Create() + Activate(): both callers activate right away, so the stage takes the beam at once.
  static LaserBeam* create_and_activate(LaserCannonBase* source);
  void copy(const StageObject& other) override;
  Vector2 beam_origin() const { return beam_origin_; }
  Vector2 beam_end_point() const { return beam_end_point_; }
  LaserBeamMirror* reflecting_mirror() const { return reflecting_mirror_; }
  LaserBeam* next_beam() const { return next_beam_; }
  f32 beam_rotation() const { return beam_rotation_; }
  void set_beam_rotation(f32 v);
  bool visible() const { return is_visible(); }
  void set_visible(bool v);
  BoundingSquare quadtree_collision_bb() const override { return quadtree_beam_bs_; }
  void load_content() override;
  void initialize() override;
  void hide() override;
  void on_collide(QuadtreeContainable& obj, i32 list_idx) override;
  void update(const BrainGameTime& t) override;
  void draw(bool shadow) override;

 private:
  void compute_beam();
  void compute_beam_bb();
  void crop_beam(Vector2 p);
  void collided_with_mirror(LaserBeamMirror* mirror);
  OOBoundingBox beam_bs_;
  Rectangle beam_bs2_;
  BoundingSquare quadtree_beam_bs_;
  Vector2 beam_origin_, beam_end_point_;
  f32 beam_length_ = 0, beam_rotation_ = 0;
  LaserBeam* next_beam_ = nullptr;  // the stage owns the beams
  LaserBeamMirror* reflecting_mirror_ = nullptr;
  LaserCannonBase* beam_source_ = nullptr;
  const Sprite* laser_sprite_ = nullptr;
  Ref<ColorEffect> beam_color_effect_;
};

class RotationControllable {
 public:
  virtual ~RotationControllable() = default;
  virtual StageObject* controlled_object() = 0;
  virtual bool controller_value_changed(f32 value) = 0;
};

class RotationController {
 public:
  explicit RotationController(RotationControllable* parent) : parent_(parent) {}
  void set_position(Vector2 p) { position_ = p; }
  void load_content();
  void initialize();
  void update(const BrainGameTime& t);
  void draw();
  void draw_foreground();
  void refresh();
  bool contains(Vector2 p) const { return bb_hot_spot_.contains(p); }
  bool query_interacting() const;
  void cursor_action_pressed(Vector2 cursor_pos);
  void cursor_action_released();

 private:
  RotationControllable* parent_;
  Ref<SpriteAnimation> arrows_anim_;
  const Sprite *arrows_sprite_ = nullptr, *controller_sprite_ = nullptr;
  Vector2 controller_position_, left_arrow_position_, interacting_initial_pos_, position_;
  i32 controller_frame_ = 0, controller_bb_idx_ = 1;
  BoundingSquare bb_hot_spot_;
  bool cursor_down_ = false;
  Ref<ColorEffect> arrow_fade_effect_;
  f32 sensivity_ = 0.04f;
  Ref<Sample> tick_sound_;
};

class LaserCannonBase : public MovingObject, public Switchable {
 public:
  f64 blink_time_on = 0, blink_time_off = 0;
  bool with_blink = false, turned_on = false;
  LaserBeamColor laser_color = LaserBeamColor::Cyan;
  explicit LaserCannonBase(StageObjectType type) : MovingObject(type) {}
  void copy(const StageObject& other) override;
  Switchable* as_switchable() override { return this; }
  void load_content() override;
  void initialize() override;
  void update(const BrainGameTime& t) override;
  i32 count_beam_mirror_collisions(LaserBeamMirror* mirror) const;
  void switch_on() override {
    if (!turned_on) set_turning_on_state(true);
  }
  void switch_off() override;
  bool is_on() const override { return state_ != State::Off; }
  void init_from_record(const Record& r) override;

 protected:
  enum class State : u8 { TurningOn, On, Off };
  virtual void set_turning_on_state(bool play_sound);
  LaserBeam* laser_beam_ = nullptr;
  State state_ = State::Off;
  f64 turning_on_time_ = 0;
  Ref<BlinkEffect> blink_effect_;
  Color laser_xna_color_;
  Ref<Sample> laser_sound_;
};

class FixedLaserCannon : public LaserCannonBase {
 public:
  FixedLaserCannon() : LaserCannonBase(StageObjectType::FixedLaserCannon) {}
  void initialize() override;
};

class ControllableLaserCannon : public LaserCannonBase, public CursorInteractable, public RotationControllable {
 public:
  static constexpr f32 MAX_ROTATION = 40, MIN_ROTATION = -40;
  f32 cannon_rotation = 0;
  ControllableLaserCannon() : LaserCannonBase(StageObjectType::ControllableLaserCannon), controller_(this) {}
  void copy(const StageObject& other) override;
  void load_content() override;
  void initialize() override;
  void stage_startup_phase_ended() override;
  void update(const BrainGameTime& t) override;
  void draw(bool shadow) override;
  void foreground_draw() override;
  void init_from_record(const Record& r) override;

  CursorType query_cursor() override;
  bool query_interacting() override { return controller_.query_interacting(); }
  void cursor_action_pressed(Vector2 p) override { controller_.cursor_action_pressed(p); }
  void cursor_action_released() override { controller_.cursor_action_released(); }
  void cursor_action_selected() override {}
  bool can_accept_cursor_interaction() override;
  StageObject* controlled_object() override { return this; }
  bool controller_value_changed(f32 value) override;

 protected:
  void set_turning_on_state(bool play_sound) override;

 private:
  void update_cannon();
  Vector2 cannon_position_, on_off_button_position_, glow_position_;
  const Sprite *cannon_sprite_ = nullptr, *on_off_sprite_ = nullptr, *sphere_sprite_ = nullptr;
  Ref<SpriteAnimation> laser_start_anim_, laser_glow_anim_;
  RotationController controller_;
  Ref<Sample> start_up_sound_;
};

class LaserBeamMirror : public MovingObject, public CursorInteractable, public RotationControllable {
 public:
  static constexpr f32 MAX_ROTATION = 160, MIN_ROTATION = 20;
  f32 mirror_absolute_rotation = 0;
  Vector2 reflector_center;
  LaserBeamMirror() : MovingObject(StageObjectType::LaserBeamMirror), controller_(this) {}
  void copy(const StageObject& other) override;
  f32 mirror_rotation() const { return mirror_rotation_; }
  void set_mirror_rotation(f32 v) { mirror_rotation_ = v > 180 ? 180 : v < -180 ? -180 : v; }
  BoundingSquare quadtree_collision_bb() const override { return mirror_bb_; }
  void load_content() override;
  void initialize() override;
  bool collides_with_beam(const LaserBeam& beam, Vector2& p) const;
  bool beam_collides_with_reflector(const LaserBeam& beam, Vector2& p) const;
  void update(const BrainGameTime& t) override;
  void draw(bool shadow) override;
  void foreground_draw() override;
  void init_from_record(const Record& r) override;

  CursorType query_cursor() override;
  bool query_interacting() override { return controller_.query_interacting(); }
  void cursor_action_pressed(Vector2 p) override { controller_.cursor_action_pressed(p); }
  void cursor_action_released() override { controller_.cursor_action_released(); }
  void cursor_action_selected() override {}
  bool can_accept_cursor_interaction() override;
  StageObject* controlled_object() override { return this; }
  bool controller_value_changed(f32 value) override;

 private:
  void update_mirror();
  OOBoundingBox mirror_oobb_, mirror_reflector_bb_;
  BoundingSquare mirror_bb_;
  f32 mirror_rotation_ = 90;  // horizontal
  Vector2 mirror_reflector_position_;
  const Sprite* mirror_sprite_ = nullptr;
  RotationController controller_;
};

class LaserBeamSwitch : public Switch {
 public:
  LaserBeamColor laser_color = LaserBeamColor::Cyan;
  LaserBeamSwitch() : Switch(StageObjectType::LaserBeamSwitch) {}
  void copy(const StageObject& other) override;
  BoundingSquare quadtree_collision_bb() const override { return switch_bb_; }
  void load_content() override;
  void initialize() override;
  void update(const BrainGameTime& t) override;
  void after_update(const BrainGameTime& t) override;
  void draw(bool shadow) override;
  bool on_laser_beam_collided(const LaserBeam& beam, Vector2& colliding_point);
  void init_from_record(const Record& r) override;

 private:
  void refresh();
  bool beam_collided_ = false;
  const Sprite *lightning_sprite_ = nullptr, *lights_sprite_ = nullptr, *pointer_sprite_ = nullptr, *sphere_sprite_ = nullptr;
  Ref<SpriteAnimation> lightning_anim_;
  BoundingCircle bs_receiver_;
  BoundingSquare switch_bb_;
  f32 charge_ = 0, pointer_angle_ = 0;
  Vector2 pointer_position_, light_position_;
  i32 light_frame_ = 0;
  Ref<ColorEffect> color_effect_;
  Ref<Sample> electricity_sound_, switch_sound_;
};

}  // namespace snails
