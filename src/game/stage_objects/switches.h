#pragma once
// Port of SnailsEngine/StageObjects: Switch, SnailTriggerSwitch, SnailSacrificeSwitch, Fire, Spikes,
// PopUpBox, FadeInOutBox, InformationSign and C4.

#include "effects/game_effects.h"
#include "graphics/sprite_animation.h"
#include "resources/text_font.h"
#include "stage_objects/box.h"
#include "stage_objects/moving_object.h"

namespace snails {

class Snail;

class Switch : public StageObject {
 public:
  enum class SwitchState : u8 { Off, On };
  enum class SwitchOnActionType : u8 { SwitchOn, SwitchOff, Invert };
  SwitchState state = SwitchState::Off;
  SwitchOnActionType switch_on_action = SwitchOnActionType::SwitchOn;
  explicit Switch(StageObjectType type) : StageObject(type) {}
  bool is_on() const { return state == SwitchState::On; }
  bool is_off() const { return state == SwitchState::Off; }
  BoundingSquare quadtree_collision_bb() const override { return snail_collision_bb_; }
  void copy(const StageObject& other) override;
  void switch_on();
  void switch_off();
  void update_bounding_box() override;
  void on_collide(QuadtreeContainable& obj, i32 list_idx) override;
  void init_from_record(const Record& r) override;

 protected:
  virtual void on_snail_collided(Snail*) {}
  BoundingSquare snail_collision_bb_;
};

class SnailTriggerSwitch : public Switch {
 public:
  static constexpr const char* ID = "TRIGGER_SWITCH";
  SnailTriggerSwitch() : Switch(StageObjectType::TriggerSwitch) { state = SwitchState::On; }
  void load_content() override;
  void initialize() override;
  void update(const BrainGameTime& t) override;
  void draw(bool shadow) override;
  bool crate_tool_is_valid(const BoundingSquare& bs) override { return !bs.collides(crate_collision_bb_); }
  void init_from_record(const Record& r) override;

 protected:
  void on_snail_collided(Snail* snail) override;

 private:
  enum class LeverState : u8 { Idle, SwitchingOn, SwitchingOff };
  bool collides_with_snail(Snail* s) const;
  i32 activation_direction() const;  // MovingObject.WalkDirection
  const Sprite *handle_sprite_ = nullptr, *light_sprite_ = nullptr;
  Ref<Sample> lever_moving_sound_, lever_activating_sound_;
  Vector2 handle_position_, light_position_;
  LeverState lever_ = LeverState::Idle;
  f32 handle_rotation_ = 0;
  i32 handle_direction_ = 1;
  Array<Snail*> snails_inside_;
};

class SnailSacrificeSwitch : public Switch {
 public:
  static constexpr const char* ID = "SNAIL_SACRIFICE";
  i32 snails_to_sacrifice = 0;
  SnailSacrificeSwitch() : Switch(StageObjectType::SnailSacrifice) {}
  void copy(const StageObject& other) override;
  void load_content() override;
  void initialize() override;
  void update(const BrainGameTime& t) override;
  void draw(bool shadow) override;
  void init_from_record(const Record& r) override;

 protected:
  void on_snail_collided(Snail* snail) override;

 private:
  void buttons_animation_ended();
  void animations_on_ended() { compute_soop_rect(); }
  void compute_soop_rect();
  void update_counter_string() { counter_string_ = String::format("%d", snails_to_sacrifice - num_sacrifices_); }
  i32 num_sacrifices_ = 0;
  String counter_string_;
  SpriteAnimationQueue animations_{false, false};
  Ref<SpriteAnimationQueueItem> soop_item_, snail_item_;
  Vector2 storage_position_, red_light_position_, green_light_position_;
  const Sprite *storage_sprite_ = nullptr, *soop_sprite_ = nullptr, *red_light_sprite_ = nullptr, *green_light_sprite_ = nullptr;
  BoundingSquare bs_soop_, bs_collision_right_, bs_collision_left_;
  Rectangle rc_soop_, rc_counter_;
  Snail* current_snail_ = nullptr;
  const TextFont* font_ = nullptr;
  Ref<SpriteAnimation> on_text_anim_;
  Ref<Sample> switch_sound_, suck_sound_, processing_sound_, throw_sound_, soup_sound_;
};

class Fire : public StageObject {
 public:
  Fire() : StageObject(StageObjectType::Fire) {}
  void initialize() override;
  void on_collide(QuadtreeContainable& obj, i32 list_idx) override;
  void update(const BrainGameTime& t) override;
  bool crate_tool_is_valid(const BoundingSquare& bs) override { return !bs.collides(crate_collision_bb_); }
};

class Spikes : public StageObject, public Switchable {
 public:
  static constexpr const char* ID = "SPIKES";
  static constexpr i32 ACTIVATION_TIME = 3000, STARTUP_DELAY = 2000, RETREAT_TIME = 2000;
  i32 activation_time = ACTIVATION_TIME, startup_delay = STARTUP_DELAY;
  bool turned_on = true;
  Spikes() : StageObject(StageObjectType::Spikes) {}
  Switchable* as_switchable() override { return this; }
  void copy(const StageObject& other) override;
  void load_content() override;
  void initialize() override;
  void update(const BrainGameTime& t) override;
  void on_last_frame() override;
  void on_collide(QuadtreeContainable& obj, i32 list_idx) override;
  bool crate_tool_is_valid(const BoundingSquare& bs) override { return !bs.collides(crate_collision_bb_); }
  void init_from_record(const Record& r) override;
  void switch_on() override { turned_on = true; }
  void switch_off() override { turned_on = false; }
  bool is_on() const override { return turned_on; }

 private:
  enum class SpikesState : u8 { StartingUp, Idle, Activated, Releasing, WaitToRelease, Off };
  void place_snail_on_spikes();
  SpikesState state_ = SpikesState::StartingUp;
  f64 elapsed_to_activate_ = 0, elapsed_to_release_ = 0;
  const Sprite *idle_sprite_ = nullptr, *up_sprite_ = nullptr, *down_sprite_ = nullptr;
  Snail* empaled_snail_ = nullptr;
  Ref<Sample> spike_sample_, hit_snail_sound_, closing_sound_;
};

class PopUpBox : public StageObject, public Switchable {
 public:
  PopUpBox() : StageObject(StageObjectType::PopUpBox) {}
  Switchable* as_switchable() override { return this; }
  void initialize() override;
  void update(const BrainGameTime& t) override;
  void init_from_record(const Record& r) override;
  void switch_on() override;
  void switch_off() override {}
  bool is_on() const override { return false; }  // once on, it deploys and is no longer a pop-up box

 private:
  Box::BoxType box_type_ = Box::BoxType::WoodBox;
  i32 scale_direction_ = 1;
  f32 scale_ = 1;
};

class FadeInOutBox : public Box, public Switchable {
 public:
  enum class FadeState : u8 { FadedIn, FadedOut, FadingIn, FadingOut };
  FadeState state = FadeState::FadedIn;
  FadeInOutBox() : Box(StageObjectType::FadeInOutBox) {}
  Switchable* as_switchable() override { return this; }
  void load_content() override;
  void initialize() override;
  void stage_initialize() override;
  void update(const BrainGameTime& t) override;
  void draw(bool shadow) override;
  void init_from_record(const Record& r) override;
  void switch_on() override { switch_changed(); }
  void switch_off() override { switch_changed(); }
  bool is_on() const override { return state == FadeState::FadedIn; }

 private:
  void switch_changed();
  f32 alpha_ = 0;
  Ref<Sample> fade_in_sound_, fade_out_sound_;
};

class InformationSign : public StageObject {
 public:
  static constexpr const char* ID = "INFORMATION_SIGN";
  String sign_id;
  InformationSign() : StageObject(StageObjectType::InformationSign) {}
  void copy(const StageObject& other) override;
  void load_content() override;
  void initialize() override;
  void update(const BrainGameTime& t) override;
  void draw(bool shadow) override;
  void init_from_record(const Record& r) override;

 private:
  struct SignItem {
    String id, resource, sprite;
  };
  static Array<SignItem> items_;  // SignItems (static in the original)
  const Sprite *pool_sprite_ = nullptr, *sign_sprite_ = nullptr;
  f32 pool_rotation_ = 0, angle_ = 0;
  Vector2 pool_position_;
  i32 direction_ = 1;
};

class C4 : public MovingObject, public Switchable {
 public:
  C4() : MovingObject(StageObjectType::C4) {}
  Switchable* as_switchable() override { return this; }
  void load_content() override;
  void initialize() override;
  void update(const BrainGameTime& t) override;
  void draw(bool shadow) override;
  void kill_by_explosion(Explosion*) override { explode_c4(); }
  void switch_on() override { explode_c4(); }
  void switch_off() override {}
  bool is_on() const override { return false; }  // once on, it has exploded

 private:
  void explode_c4();
  const Sprite* light_sprite_ = nullptr;
  Vector2 light_position_;
  Ref<BlinkEffect> light_effect_;
  Ref<Sample> beep_sound_;
};

}  // namespace snails
