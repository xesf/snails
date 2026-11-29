#pragma once
// Port of SnailsEngine/StageObjects: Explosion (and StageObject.Explode) and Dynamite.

#include "graphics/sprite_animation.h"
#include "stage_objects/moving_object.h"

namespace snails {

class Explosion : public StageObject {
 public:
  enum class ExplosionSize : i32 { Small, Medium };
  enum class ExplosionRadiusType : i32 { Circle, Square };
  enum ObjectTypeAffected : i32 { Tiles = 0x01, Snails = 0x02, Objects = 0x04, All = Tiles | Snails | Objects };
  static constexpr const char* ID = "EXPLOSION";
  static constexpr i32 CAMERA_SHAKE_TIME = 800, CAMERA_SHAKE_TIME_LIQUID = 500, CAMERA_SHAKE_STRENGHT = 10,
                       CAMERA_SHAKE_STRENGHT_LIQUID = 3;

  ExplosionSize tile_kill_bb_size = ExplosionSize::Small, object_kill_bb_size = ExplosionSize::Small;
  i32 affected_objects = All;
  ExplosionRadiusType radius_type = ExplosionRadiusType::Circle;
  bool destroy_unbreakable_tiles = false, throw_particles = false;
  const Sprite* smoke_sprite = nullptr;
  StageObject* explosion_source = nullptr;  // the stage keeps removed objects alive

  Explosion() : StageObject(StageObjectType::Explosion) {}
  BoundingSquare quadtree_collision_bb() const override { return obj_collision_bb_; }
  BoundingSquare obj_collision_bb() const;  // GetObjCollisionBB
  void copy(const StageObject& other) override;
  void load_content() override;
  void on_added_to_stage() override;
  void on_collide(QuadtreeContainable& obj, i32 list_idx) override;
  void update(const BrainGameTime& t) override;
  void on_last_frame() override;
  void set_under_liquid(bool v) { draw_in_foreground = !v; }
  bool source_is_box() const;
  bool source_is_dynamite() const;

 private:
  void check_collision_with_tiles();
  Ref<Sample> explosion_sample_[3], underwater_sample_;
  BoundingCircle tiles_collision_bs_, obj_collision_bs_;
  BoundingSquare tiles_collision_bb_, obj_collision_bb_;
  bool exploded_ = false, smoking_ = false;
  i32 count_snails_exploded_ = 0;
};

class Dynamite : public MovingObject {
 public:
  static constexpr const char* ID = "DYNAMITE";
  static constexpr i32 EXPLOSION_TIME = 1300;
  Dynamite();
  void copy(const StageObject& other) override;
  void load_content() override;
  void initialize() override;
  void on_added_to_stage() override;
  void explode();
  void kill_by_fire() override { explode(); }
  void stop_samples() override;
  void update(const BrainGameTime& t) override;
  void draw(bool shadow) override;
  void foreground_draw() override;
  void on_enter_liquid(StageObject* liquid) override;
  void extinguish();

 private:
  void fuse_on_last_frame() { explode(); }
  Ref<Sample> fuse_sample_, beep_sample_;
  const Sprite *radius_sprite_ = nullptr, *fuse_sprite_ = nullptr, *fuse_flame_sprite_ = nullptr;
  Ref<SpriteAnimation> fuse_anim_, fuse_flame_anim_;
  f64 blink_time_ = 300, blink_current_ = 0;
  bool radius_visible_ = true, burning_ = true;
};

}  // namespace snails
