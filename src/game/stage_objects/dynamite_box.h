#pragma once
// Port of SnailsEngine/StageObjects: DynamiteBox, DynamiteBoxTriggered, DynamiteBoxCounted and DirectionalBox.

#include "effects/game_effects.h"
#include "stage_objects/box.h"

namespace snails {

class Explosion;
class Snail;

class DynamiteBox : public Box {
 public:
  static constexpr const char* ID = "DYNAMITE_BOX";
  static constexpr i32 EXPLOSION_TIME = 9000;
  DynamiteBox() : DynamiteBox(StageObjectType::DynamiteBox) {}
  explicit DynamiteBox(StageObjectType type);
  void copy(const StageObject& other) override;
  void load_content() override;
  void initialize() override;
  void stage_initialize() override;
  void on_last_frame() override;
  void update(const BrainGameTime& t) override;
  void draw(bool shadow) override;
  void on_collide(QuadtreeContainable& obj, i32 list_idx) override;
  void kill_by_explosion(Explosion*) override { explode(); }
  void init_from_record(const Record& r) override;
  void pre_compute_counter_data(i32 seconds);

 protected:
  enum class Status : u8 { BoxDrop, Counting, Explode, Deployed, ExplosionDelay, Idle };
  void box_deployed(bool add_tile, bool add_paths, bool check_collisions) override;
  virtual void snail_collided(Snail*) {}
  void explode();
  Status status_ = Status::BoxDrop;
  f64 elapsed_to_explode_ = 0;
  bool counter_visible_ = true;
  Ref<Sample> tick_sample_;
  i32 current_second_ = 0;
  i32 explosion_time_ = EXPLOSION_TIME;  // `new const` EXPLOSION_TIME in the triggered box; see the .cpp

 private:
  const Sprite* sprite_counter_ = nullptr;
  String counter_string_;
  i32 char1_ = 0, char2_ = -1;
  Vector2 counter_position_, counter_char2_position_;
  String implosion_sprite_res_, implosion_end_sprite_res_;
  const Sprite *implosion_sprite_ = nullptr, *implosion_end_sprite_ = nullptr;
  Explosion* explosion_ = nullptr;
};

class DynamiteBoxTriggered : public DynamiteBox {
 public:
  static constexpr const char* ID = "DYNAMITE_BOX_TRIGGERED";
  DynamiteBoxTriggered();
  void update(const BrainGameTime& t) override;

 protected:
  void snail_collided(Snail*) override;
  void box_deployed(bool add_tile, bool add_paths, bool check_collisions) override;
};

class DynamiteBoxCounted : public DynamiteBox {
 public:
  static constexpr i32 EXPLOSTION_DELAY_TIME = 3500;
  i32 snails_allowed = 0;
  DynamiteBoxCounted() : DynamiteBox(StageObjectType::DynamiteBoxCounted) {}
  void copy(const StageObject& other) override;
  void initialize() override;
  void update(const BrainGameTime& t) override;
  void init_from_record(const Record& r) override;

 protected:
  void snail_collided(Snail* snail) override;
  void box_deployed(bool add_tile, bool add_paths, bool check_collisions) override;

 private:
  Color save_crate_color_;
  Array<Snail*> current_colliding_, colliding_;
  Ref<BlinkEffect> counter_blink_;
  f64 flash_timer_ = -1;  // UITimer(100 ms)
};

class DirectionalBox : public Box {
 public:
  static constexpr const char* ID_CW = "DIRECTIONAL_BOX_CW";
  static constexpr const char* ID_CCW = "DIRECTIONAL_BOX_CCW";
  DirectionalBox() : Box(StageObjectType::DirectionalBox) {}
  void copy(const StageObject& other) override;
  void on_last_frame() override;
  void init_from_record(const Record& r) override;

 private:
  bool counter_clockwise_ = false;  // walkDirection
};

}  // namespace snails
