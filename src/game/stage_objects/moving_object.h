#pragma once
// Port of SnailsEngine/StageObjects/MovingObject.cs: objects that fall, collide with the board's paths,
// walk along them and turn corners.

#include "effects/game_effects.h"
#include "stages/stage_object.h"

namespace snails {

enum class WalkDirection : i8 { None = 0, Clockwise = 1, CounterClockwise = -1 };

class MovingObject : public StageObject {
 public:
  enum class MovingState : u8 { None, Stopped, Walking, InnerTurning, OuterTurning, Airbone };
  static constexpr f32 BOUNCE_XSPEED_DECAY = 0.8f;
  static constexpr const char* SPRITE_SNAIL_TURN_UP = "SnailTurnUp";
  static constexpr const char* SPRITE_SNAIL_TURN_DOWN = "SnailTurnDown";

  WalkDirection direction = WalkDirection::None;
  f32 speed = 0;
  const Sprite* inner_turn_sprite = nullptr;
  const Sprite* outer_turn_sprite = nullptr;
  const Sprite* walk_sprite = nullptr;

  explicit MovingObject(StageObjectType type) : StageObject(type) {}
  MovingObject* as_moving_object() override { return this; }
  void copy(const StageObject& other) override;

  PathSegment::SegmentType walk_segment_type() const;
  Vector2 head_point() const { return direction == WalkDirection::Clockwise ? bounding_box.p2 : bounding_box.p3; }
  Vector2 tail_point() const { return direction == WalkDirection::Clockwise ? bounding_box.p3 : bounding_box.p2; }
  bool is_attached_to_path() const { return path_node_ && path_node_->value; }
  bool is_turning() const { return state_ == MovingState::InnerTurning || state_ == MovingState::OuterTurning; }
  bool is_outer_turning() const { return state_ == MovingState::OuterTurning; }
  bool is_inner_turning() const { return state_ == MovingState::InnerTurning; }
  MovingState moving_state() const { return state_; }
  BoardPathNode* path_node() const { return path_node_; }

  void load_content() override;
  void initialize() override;
  void hide() override;
  void on_last_frame() override;
  void on_enter_liquid(StageObject* liquid) override;
  void on_exit_liquid() override;
  Array<BoardPathNode*> colliding_paths(const BoundingSquare& bs);
  virtual void do_walk(const BrainGameTime&) {}
  void update(const BrainGameTime& t) override;
  void invert_direction() { set_direction((WalkDirection)(-(i32)direction)); }
  void set_direction(WalkDirection d);
  void set_state_to_airborne();
  void set_state_to_walk();
  void project(f32 speed);
  virtual void project(Vector2 direction, f32 speed);
  void project_with_rotation(Vector2 direction, f32 projection_speed, f32 rotation_speed);
  virtual void kill_with_gravity_effect();
  void kill() override;
  virtual void kill_with_projection();
  void kill_by_explosion(Explosion*) override { kill_with_projection(); }
  virtual void kill_by_crate();
  void draw(bool shadow) override;
  void add_hoover_effect();
  void remove_hoover_effect();
  void adjust_object_to_path(f32 side_walls_margin);
  void place_object_inside_path();
  void adjust_object_to_path(const PathSegment& seg, f32 side, f32 top, f32 ceiling, f32 floor);
  void make_fall();
  void dettach_from_path() { path_node_ = nullptr; }
  void attach_to_path(BoardPathNode* node) { path_node_ = node; }

 protected:
  void end_turning();
  void place_object_in_begining_path();
  void remove_gravity_effect();
  void add_gravity_effect(Vector2 initial_speed);
  void play_hit_floor_impact_sound(bool breakable);
  virtual void on_hit_floor(bool floor_is_breakable);
  virtual void on_tile_collision(PathSegment::SegmentType) {}
  virtual void react_to_colision(Vector2 point, BoardPathNode* node, CollidingCorner corner, Vector2 bb_point);
  virtual bool can_walk_on_path(const BoardPathNode* node) const;
  virtual bool can_walk_on_next_segment() const { return can_walk_on_path(path_node_->next); }
  virtual bool can_walk_on_prev_segment() const { return can_walk_on_path(path_node_->previous); }
  void set_state_to_inner_turn(f32 excess_walk);
  void set_state_to_outer_turn(f32 excess_walk);
  void set_tail_in_end_of_path();
  void set_object_ll_corner_to_point(Vector2 p);
  void set_object_lr_corner_to_point(Vector2 p);
  void set_object_ul_corner_to_point(Vector2 p);
  void set_object_ur_corner_to_point(Vector2 p);
  void adjust_object_to_floor();

  Vector2 pivot_point_;
  MovingState state_ = MovingState::None;
  BoardPathNode* path_node_ = nullptr;
  Ref<MotionEffect> gravity_effect_;
  Ref<LiquidGravityEffect> liquid_gravity_effect_;
  Ref<HooverEffect> hoover_effect_;
  Ref<SpriteAnimation> bubbles_movement_anim_;
  Ref<Sample> bubbles_sound_;
  f32 falling_height_ = 0;
  Ref<Sample> impact_on_tile_sound_, impact_on_breakable_tile_sound_, impact_on_tile_underwater_;

 private:
  void check_collisions_with_paths(OOBoundingBox bb_old);
  void hide_bubbles();
};

}  // namespace snails
