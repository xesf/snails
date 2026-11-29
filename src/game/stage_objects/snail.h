#pragma once
// Port of SnailsEngine/StageObjects/Snail.cs, SnailKing.cs, EvilSnail.cs and SpriteAccessories/.
//
// The snail calls into objects it meets. Where those are not ported yet the call takes the values it
// needs (trampoline angle and speed, laser end points) so the later ports can call it unchanged.

#include "stage_objects/moving_object.h"

namespace snails {

class Apple;
class Vitamin;
class StageExit;
class Prop;
class Snail;

class SnailSpriteAccessory {
 public:
  explicit SnailSpriteAccessory(Snail* snail) : snail_(snail) {}
  virtual ~SnailSpriteAccessory() = default;
  bool visible() const { return visible_; }
  virtual void set_visible(bool v) {
    visible_ = v;
    should_update_sprite_ = true;
  }
  void load_content(StrView sprite_set);
  virtual void load_content() {}
  virtual void initialize() { set_visible(false); }
  virtual void update(const BrainGameTime&) {}
  virtual void draw(bool shadow);
  virtual void on_enter_liquid() {}
  virtual void on_exit_liquid() {}
  virtual void update_active_sprite();
  virtual void project();
  virtual bool is_crown() const { return false; }

 protected:
  virtual Ref<Prop> create_prop() = 0;  // ISnailSpriteAccessory.CreateProp
  void project(Ref<Prop> prop);
  const Sprite *sprite_walk_ = nullptr, *sprite_turn_down_ = nullptr, *sprite_turn_up_ = nullptr;
  Snail* snail_;

 private:
  const Sprite *sprite_death_with_stage_exit_ = nullptr, *sprite_byte_ = nullptr, *sprite_chew_ = nullptr,
               *sprite_empaled_ = nullptr, *sprite_dead_broken_shell_ = nullptr, *sprite_hidding_in_shell_ = nullptr,
               *sprite_accessory_ = nullptr;
  bool visible_ = false, should_update_sprite_ = false;
};

class RocketAccessory : public SnailSpriteAccessory {
 public:
  using SnailSpriteAccessory::SnailSpriteAccessory;
  void load_content() override;
  void on_enter_liquid() override { update_active_sprite(); }
  void on_exit_liquid() override { update_active_sprite(); }
  void update_active_sprite() override;

 protected:
  Ref<Prop> create_prop() override;

 private:
  const Sprite *walk_air_ = nullptr, *turn_down_air_ = nullptr, *turn_up_air_ = nullptr, *walk_water_ = nullptr,
               *turn_down_water_ = nullptr, *turn_up_water_ = nullptr;
};

class HelmetAccessory : public SnailSpriteAccessory {
 public:
  using SnailSpriteAccessory::SnailSpriteAccessory;
  void load_content() override { SnailSpriteAccessory::load_content("spriteset/snail-helmet"); }

 protected:
  Ref<Prop> create_prop() override;
};

class CrownAccessory : public SnailSpriteAccessory {
 public:
  using SnailSpriteAccessory::SnailSpriteAccessory;
  void load_content() override { SnailSpriteAccessory::load_content("spriteset/snail-king"); }
  void project() override;
  bool is_crown() const override { return true; }

 protected:
  Ref<Prop> create_prop() override;
};

class Snail : public MovingObject {
 public:
  static constexpr const char* ID = "SNAIL";
  static constexpr const char* KING_ID = "SNAIL_KING";
  static constexpr f32 SNAIL_LAYER_DEPTH = 0.9f, WALKING_SPEED = 0.03f, WALKING_SPEED_VITAMINIZED = 0.06f,
                       WALKING_SPEED_UNDERWATER = 0.5f, FLOAT_SPEED = 0.15f;
  static constexpr const char* SPRITE_SNAIL_WALK = "SnailWalk";
  static constexpr const char* SPRITE_SNAIL_ENTERING_STAGE_EXIT = "ExitingStage";
  static constexpr const char* SPRITE_SNAIL_HIDDING_IN_SHELL = "HiddingInShell";
  static constexpr const char* SPRITE_SNAIL_EMPALED = "EmpaledSnail";
  static constexpr const char* SPRITE_SNAIL_DEAD_BROKEN_SHELL = "DeadSnailBrokenShell";
  static constexpr const char* SPRITE_DEATH_STAGE_EXIT = "DeathWithStageExit";
  static constexpr const char* SPRITE_SNAIL_BYTING = "Byte";
  static constexpr const char* SPRITE_SNAIL_CHEWING = "Chew";
  static constexpr const char* SPRITE_SNAIL_BREATHING_BUBBLES = "Bubbles";
  static constexpr i32 EATING_APPLE_TIME = 1700, UNDER_WATER_TIME = 40000, UNDER_WATER_BREATHING_MAX_TIME = 3000;
  static constexpr i32 SHELL_BB_INDEX = 0, HEAD_BB_INDEX = 1, TRAMPOLIM_BB_INDEX = 2, VITAMIN_BB_INDEX = 0;
  static constexpr i32 SNAIL_HIDDING_SCARE_TIME = 2000;
  enum class SnailStatus : u8 {
    Normal, Hidding, DeathByFire, DeathBySpikes, DeathWithStageExitEffect, Byting, Chewing, ExitingStage, Hibernate,
    DeathByFireSmoke, DeathByWater
  };

  bool allow_stage_statistics = true;
  bool death_accounted = false, inactive_accounted = false;
  SnailStatus snail_status = SnailStatus::Normal;
  const Sprite *sprite_hidding_in_shell = nullptr, *sprite_chewing = nullptr, *sprite_byting = nullptr,
               *death_with_stage_exit_sprite = nullptr, *sprite_empaled = nullptr, *sprite_dead_broken_shell = nullptr;

  explicit Snail(StageObjectType type = StageObjectType::Snail);
  ~Snail() override;
  Snail* as_snail() override { return this; }
  void copy(const StageObject& other) override;

  bool is_eating() const { return dynamic_flags & dynamic_flags::IsEating; }
  bool is_hidding() const { return snail_status == SnailStatus::Hibernate || snail_status == SnailStatus::Hidding; }
  bool can_be_sucked_by_switch() const { return can_activate_switch(); }
  bool can_activate_switch() const;
  bool can_pickup_object() const { return allow_object_pickup_; }
  bool can_eat_apple() const;
  bool can_be_affected_by_salt() const;
  virtual bool can_eat_vitamins() const;
  bool can_jump_trampoline() const;
  bool can_enter_stage() const;
  bool can_be_killed_by_evil_snail() const { return allow_killed_by_evil_snail_ && !is_dead() && is_visible(); }
  bool can_be_affected_by_water() const { return is_visible() && is_attached_to_path() && !is_dead(); }
  bool is_snail_king() const { return type() == StageObjectType::SnailKing; }
  bool is_evil_snail() const { return type() == StageObjectType::EvilSnail; }
  void set_sprite(const Sprite* s) override;

  void load_content() override;
  void on_last_frame() override;
  void do_walk(const BrainGameTime& t) override;
  bool current_path_reverses_walk() const;
  void update(const BrainGameTime& t) override;
  void after_update(const BrainGameTime& t) override;
  void on_enter_liquid(StageObject* liquid) override;
  void on_exit_liquid() override;
  void on_enter_stage() { release_slime(); }
  void on_stage_removed() override { remove_vitamin_if_needed(); }
  void draw(bool shadow) override;
  void kill_with_projection() override;
  void kill_by_crate() override;
  void kill_by_touching_deadly_liquid() override;
  void kill_by_evil_snail();
  void kill_by_laser();
  void kill_by_spikes(f32 spikes_rotation);  // KillBySpikes(Spikes)
  void kill_by_explosion(Explosion* e) override;
  void kill_by_fire() override;
  void kill_by_sacrifice_switch();
  void kill_by_water();
  void add_floating_shell();  // in stage_objects/snail_shell.cpp, with the liquids
  bool check_collision_with_head(const BoundingSquare& bs) const;
  bool check_line_collision_with_shell(Vector2 p0, Vector2 p1) const;
  bool check_collision_with_trampolim(const BoundingSquare& bs) const { return check_collision_with_bb(TRAMPOLIM_BB_INDEX, bs); }
  bool check_collision_with_vitamin(const BoundingSquare& bs) const { return check_collision_with_bb(VITAMIN_BB_INDEX, bs); }
  bool check_collision_with_laser_beam(Vector2 origin, Vector2 end) const { return check_line_collision_with_shell(origin, end); }
  bool check_collision_with_liquid(StageObject* liquid) override;
  bool check_collision_with_bb(i32 idx, const BoundingSquare& bs) const;
  void set_eating_apple(Apple* apple);
  void remove_eating_apple();
  void set_unvitaminized();
  void set_vitaminized(Vitamin* vitamin);
  void set_under_water();
  void adjust_snail_speed();
  void reset_under_water();
  void on_entering_stage_exit(Vector2 door_position);  // OnEnteringStageExit(StageExit)
  void jump_on_trampoline(f32 angle, f32 jump_speed);  // JumpOnTrampoline(Trampoline)
  void hibernate();
  void hide_in_shell(SnailStatus reason);
  bool collided_with_liquid_tap(const BoundingSquare& tap_bb) const;
  void collided_with_salt(const BoundingSquare& salt_bb);
  void death_with_projection(Vector2 direction, f32 speed);
  void unempale_from_spikes();
  void play_random_death_sound();
  void init_from_record(const Record& r) override;

 protected:
  void on_tile_collision(PathSegment::SegmentType wall_type) override;
  void on_hit_floor(bool breakable) override;
  void add_accessory(SnailSpriteAccessory* a);
  virtual void sprite_changed();
  virtual void project_accessories(bool project_crown);

 private:
  void release_slime();
  void remove_vitamin_if_needed();
  void on_kill() { remove_vitamin_if_needed(); }
  void kill_with_floating_shell();
  BoundingSquare bb_transformed(i32 idx) const;
  void set_biting_apple();
  void set_chewing_apple();
  bool is_climbing_a_wall() const;
  bool is_walking_on_ceiling() const;
  bool is_walking_on_floor() const;

  f64 eating_elapsed_ = 0, generic_timer_ = 0, in_water_elapsed_ = 0, show_bubbles_elapsed_ = 0;
  const Sprite* entering_stage_exit_sprite_ = nullptr;
  RocketAccessory* rocket_accessory_ = nullptr;
  HelmetAccessory* helmet_accessory_ = nullptr;
  Array<SnailSpriteAccessory*> accessories_;      // drawn and updated
  Array<SnailSpriteAccessory*> owned_accessories_;  // projected ones leave the list above but stay owned
  Ref<Sample> death_sounds_[4];
  Ref<Sample> entering_exit_sound_, breath_underwater_sound_;
  Ref<SpriteAnimation> bubbles_anim_;
  bool allow_rocket_pickup_ = false, allow_affected_by_salt_ = false, allow_eat_apple_ = false,
       allow_jump_on_trampoline_ = false, allow_object_pickup_ = false, allow_killed_by_evil_snail_ = false,
       allow_switch_activation_ = false, allow_enter_stage_exit_ = false;
  Apple* apple_ = nullptr;
  Vitamin* vitamin_ = nullptr;
};

class SnailKing : public Snail {
 public:
  SnailKing() : Snail(StageObjectType::SnailKing) {}
  void initialize() override;
};

class EvilSnail : public Snail {
 public:
  static constexpr const char* ID = "EVIL_SNAIL";
  EvilSnail() : Snail(StageObjectType::EvilSnail) {}
  bool can_kill_snail() const { return !is_eating() && !is_hidding(); }
  void update(const BrainGameTime& t) override;
  void on_collide(QuadtreeContainable& obj, i32 list_idx) override;
};

}  // namespace snails
