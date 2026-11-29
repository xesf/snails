#pragma once
// Port of SnailsEngine/StageObjects/StageObject.cs: the base of everything placed on a stage.
// The original's `obj is X` tests become the virtual as_*() accessors (the port has no RTTI).

#include "audio/audio_managers.h"
#include "consts.h"
#include "graphics/object2d.h"
#include "space/quadtree.h"
#include "stages/board.h"

namespace snails {

using namespace brain;

enum class StageObjectType : u8 {
  None = 0, Snail = 1, StageEntrance = 2, StageExit = 3, Apple = 4, Vitamin = 5, SnailCounter = 6, Dynamite = 7, Box = 8,
  Copper = 9, CollisionTester = 10, WalkTester = 11, Explosion = 12, Trampoline = 13, Spikes = 14, TriggerSwitch = 15,
  TeleportEntrance = 16, TeleportExit = 17, PickableObject = 18, Prop = 19, Fire = 20, Salt = 21, DynamiteBox = 22,
  DynamiteBoxTriggered = 23, SnailSacrifice = 24, SnailKing = 25, PopUpBox = 26, Lamp = 27, FlameLight = 28, Water = 29,
  Crystal = 30, StageProp = 31, InformationSign = 32, SnailShell = 33, FadeInOutBox = 34, C4 = 35, LaserBeam = 36,
  LaserBeamMirror = 37, ControllableLaserCannon = 38, LaserBeamSwitch = 39, Acid = 40, Lava = 41, WaterBubble = 42,
  LiquidPump = 43, LiquidPipe = 44, LiquidTap = 45, EvilSnail = 46, FixedLaserCannon = 47, DirectionalBox = 48,
  TutorialSign = 49, DynamiteBoxCounted = 50, Slime = 51, Last = Slime
};
StageObjectType parse_stage_object_type(StrView name, StageObjectType def = StageObjectType::None);
const char* stage_object_type_name(StageObjectType t);  // Enum.ToString()

namespace static_flags {  // [Flags] StageObjectStaticFlags
enum : u32 {
  None = 0x00, CanFall = 0x01, CanCollide = 0x02, CanHoover = 0x04, CanWalk = 0x08, CanWalkOnWalls = 0x10,
  CanDieWithExplosions = 0x20, CanDie = 0x40, CanDieWithFire = 0x80, CanDieWithAnyTypeOfExplosion = 0x100,
  CanDieWithCrates = 0x400, IgnoreLiquidCollisions = 0x800
};
}
namespace dynamic_flags {  // [Flags] StageObjectDynamicFlags
enum : u32 { None = 0x00, IsVisible = 0x01, IsVitaminized = 0x02, IsFalling = 0x04, IsDead = 0x08, IsDisposed = 0x10, IsEating = 0x20, IsUnderLiquid = 0x40 };
}

class Explosion;
class Liquid;
class MovingObject;
class Snail;
class TileObject;

// ISwitchable: objects a switch turns on and off.
class Switchable {
 public:
  virtual ~Switchable() = default;
  virtual void switch_on() = 0;
  virtual void switch_off() = 0;
  virtual bool is_on() const = 0;
};

class StageObject : public RefCounted, public Object2D, public QuadtreeContainable {
 public:
  static constexpr i32 TRANSF_EFFECT_GRAVITY = 2, TRANSF_EFFECT_HOOVER = 1, TRANSF_EFFECT_LIQUID_GRAVITY = 3,
                       TRANSF_EFFECT_ROTATION = 4;
  static constexpr f32 OBJ_HOOVER_SPEED = 0.06f, OBJ_HOOVER_POWER = 0.3f;
  static constexpr const char* SPRITE_DEATH_BY_FIRE = "FireDeath";
  static constexpr const char* SPRITE_DEATH_BY_SPIKES = "SpikesDeath";

  bool draw_in_foreground = false;
  u32 static_flags = static_flags::None;
  u32 dynamic_flags = dynamic_flags::IsVisible;
  bool is_stage_object = false;
  Vector2 previous_position;
  String content_manager_id;
  bool ignore_path_collisions = false;
  Array<StageObject*> linked_objects;  // the stage owns the objects
  String link_string;

  StageObject();
  explicit StageObject(StageObjectType type);
  ~StageObject() override = default;

  // Copy and Clone: Clone builds the type through StageObjectFactory, then copies.
  virtual void copy(const StageObject& other);
  virtual Ref<StageObject> clone() const;

  StageObjectType type() const { return type_; }
  void set_type(StageObjectType t) { type_ = t; }
  bool preload() const { return preload_; }

  // Type tests (`obj is X`).
  virtual Snail* as_snail() { return nullptr; }
  virtual MovingObject* as_moving_object() { return nullptr; }
  virtual Liquid* as_liquid() { return nullptr; }
  virtual TileObject* as_tile_object() { return nullptr; }
  virtual Switchable* as_switchable() { return nullptr; }
  virtual bool is_water() const { return false; }
  bool is_snail() const { return type_ == StageObjectType::Snail || type_ == StageObjectType::SnailKing || type_ == StageObjectType::EvilSnail; }

  bool can_fall() const { return static_flags & static_flags::CanFall; }
  bool can_collide() const { return static_flags & static_flags::CanCollide; }
  bool can_hoover() const { return static_flags & static_flags::CanHoover; }
  bool can_walk() const { return static_flags & static_flags::CanWalk; }
  bool can_walk_on_walls() const { return static_flags & static_flags::CanWalkOnWalls; }
  bool can_die_with_explosions() const { return static_flags & static_flags::CanDieWithExplosions; }
  bool can_die() const { return static_flags & static_flags::CanDie; }
  bool can_die_with_fire() const { return static_flags & static_flags::CanDieWithFire; }
  bool can_die_with_any_type_of_explosion() const { return static_flags & static_flags::CanDieWithAnyTypeOfExplosion; }
  bool can_die_with_crates() const { return static_flags & static_flags::CanDieWithCrates; }
  bool ignore_liquid_collisions() const { return static_flags & static_flags::IgnoreLiquidCollisions; }
  bool is_visible() const { return dynamic_flags & dynamic_flags::IsVisible; }
  bool is_vitaminized() const { return dynamic_flags & dynamic_flags::IsVitaminized; }
  bool is_falling() const { return dynamic_flags & dynamic_flags::IsFalling; }
  bool is_dead() const { return dynamic_flags & dynamic_flags::IsDead; }
  bool is_disposed() const { return dynamic_flags & dynamic_flags::IsDisposed; }
  bool is_under_liquid() const { return dynamic_flags & dynamic_flags::IsUnderLiquid; }
  bool is_under_water() const;
  bool use_quadtree() const { return can_collide(); }
  bool can_accept_cursor_interaction() const;

  virtual BoundingSquare quadtree_collision_bb() const { return aa_bounding_box; }
  BoundingSquare sound_emitter_bounding_box() const override { return quadtree_collision_bb(); }
  void set_rotation(f32 degrees) override;

  virtual void load_content();
  virtual void initialize() { fading_out_ = false; }
  virtual void stage_startup_phase_ended() {}
  void update_crate_collision_bounding_box();
  virtual void stage_initialize() {}
  virtual void after_board_initialize() {}
  void reposition_object_in_quadtree();
  virtual void hide();
  virtual void show();
  void update(const BrainGameTime& t) override;
  virtual void on_stage_removed() {}
  virtual void after_update(const BrainGameTime& t);
  void on_last_frame() override;
  virtual void kill();
  virtual void kill_by_touching_deadly_liquid() { kill_by_fire(); }
  virtual void kill_by_explosion(Explosion* exp) { kill_me(); }
  virtual void kill_by_fire();
  virtual void kill_me();
  Explosion* explode(i32 tile_kill_bb_size, i32 obj_kill_bb_size, i32 radius_type, i32 objects_affected, Vector2 center,
                     bool destroy_unbreakable_tiles, const Sprite* explosion_sprite, const Sprite* explosion_end_sprite,
                     bool dispose, bool is_under_liquid);  // in stage_objects/explosion.cpp
  void snap_it();
  i32 board_x() const;
  void set_board_x(i32 v);
  i32 board_y() const;
  void set_board_y(i32 v);
  BoundingSquare current_frame_rect_transformed() const;
  String build_link_string() const;
  void draw_parent_child(bool shadow, const Sprite* parent_sprite, const Sprite* child_sprite);
  virtual void draw(bool shadow);
  virtual void foreground_draw() {}
  virtual void dispose_from_stage();
  virtual void on_explosion(Explosion*) {}
  virtual void on_added_to_stage() {}
  virtual void stop_samples() {}
  void fade_out(f32 speed);
  virtual void on_enter_liquid(StageObject* liquid);  // OnEnterLiquid(Liquid)
  virtual void on_exit_liquid();
  bool line_collides(Vector2 p0, Vector2 p1) const;
  bool collides(const StageObject& obj) const { return aa_bounding_box.collides(obj.aa_bounding_box); }
  virtual void on_collide(StageObject*) {}
  bool with_links() const { return !linked_objects.empty(); }
  virtual void add_linked_object(StageObject* obj) { linked_objects.push(obj); }
  void remove_linked_object(StageObject* obj);
  void clear_linked_objects() { linked_objects.clear(); }
  bool is_linked_to(const StageObject* obj) const;
  void link_to(StageObject* obj);
  void init_from_record(const Record& r) override;
  virtual bool check_collision_with_liquid(StageObject* liquid) { return collides(liquid->quadtree_collision_bb()); }
  void do_quadtree_collisions(i32 list_idx);
  virtual bool crate_tool_is_valid(const BoundingSquare& crate_bs);
  // Stage.GetTotalSnailsToRelease reads StageEntrance.TotalSnailsToRelease (0 for evil-snail entrances).
  virtual i32 snails_to_release_for_stats() const { return 0; }
  virtual f32 get_depth(Vector2) const { return 0; }  // Liquid.GetDepth

  // IQuadtreeContainable
  bool should_test_collisions() const override { return !is_dead() && is_visible() && can_collide(); }
  bool collides(const QuadtreeContainable& obj) const override;
  bool collides(const BoundingSquare& bb) const override;
  bool collides(Vector2 p0, Vector2 p1) const override;
  bool is_contained(const QuadtreeNode& node) const override { return node.bounding_box.contains(quadtree_collision_bb()); }
  void on_collide(QuadtreeContainable& obj, i32 list_idx) override {}  // OnCollide(IQuadtreeContainable, int)
  bool contains(Vector2 p) const override { return quadtree_collision_bb().contains(p); }

 protected:
  Color shadow_color();
  void move_to_foreground();
  void move_to_background();

  bool killed_ = false;
  Matrix rotation_z_matrix_ = Matrix::identity();
  StageObject* in_liquid_ref_ = nullptr;
  BoundingSquare crate_collision_bb_;
  bool project_when_killed_by_crate_ = true;
  Ref<Sample> killed_by_fire_;
  bool auto_dispose_if_dead_on_animation_end_ = true;

 private:
  BoundingSquare frame_collision_box() const;
  StageObjectType type_ = StageObjectType::None;
  bool can_animate_ = true;
  bool fading_out_ = false;
  f32 fade_alpha_ = 0, fade_speed_ = 0;
  Color shadow_color_;
  i32 crate_collision_bb_idx_ = -1;
  String death_fire_sprite_res_;
  const Sprite* death_fire_sprite_ = nullptr;
  bool preload_ = false;
};

}  // namespace snails
