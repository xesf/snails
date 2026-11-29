#include "stage_objects/moving_object.h"

#include <math.h>

#include "configuration/game_settings.h"
#include "resources/resource_manager.h"
#include "stages/stage.h"

namespace snails {

static constexpr f32 WATER_GRAVITY = 5.0f;  // Water.WATER_GRAVITY

static bool same_box(const OOBoundingBox& a, const OOBoundingBox& b) {  // OOBoundingBox.Equals
  return a.p0 == b.p0 && a.p1 == b.p1 && a.p2 == b.p2 && a.p3 == b.p3;
}

void MovingObject::copy(const StageObject& other) {
  StageObject::copy(other);
  const MovingObject& o = static_cast<const MovingObject&>(other);
  walk_sprite = o.walk_sprite;
  inner_turn_sprite = o.inner_turn_sprite;
  outer_turn_sprite = o.outer_turn_sprite;
  direction = o.direction;
  speed = o.speed;
}

PathSegment::SegmentType MovingObject::walk_segment_type() const {
  return is_attached_to_path() ? path_node_->value->wall_type() : PathSegment::SegmentType::None;
}

void MovingObject::load_content() {
  StageObject::load_content();
  ResourceManager& rm = *services().resources;
  walk_sprite = sprite();
  if (can_walk_on_walls()) {
    inner_turn_sprite = rm.sprite(resource_id, SPRITE_SNAIL_TURN_UP, CACHE_TEMPORARY);
    outer_turn_sprite = rm.sprite(resource_id, SPRITE_SNAIL_TURN_DOWN, CACHE_TEMPORARY);
  }
  bubbles_movement_anim_ = make_ref<SpriteAnimation>(rm.sprite("spriteset/water", "Bubbles", CACHE_TEMPORARY));
  bubbles_movement_anim_->visible = false;
  bubbles_sound_ = rm.sample(audio_tags::UNDERWATER_BUBBLES, CACHE_TEMPORARY);
  if (Stage* stage = Stage::current()) {
    const char* theme = stage->level_stage.theme();  // AudioTags.TILE_IMPACT / BREAKBLE_TILE_IMPACT
    impact_on_tile_sound_ = rm.sample(String::format("sfx/%s/tile_impact", theme), CACHE_TEMPORARY, this);
    impact_on_breakable_tile_sound_ = rm.sample(String::format("sfx/%s/breakable_tile_impact", theme), CACHE_TEMPORARY, this);
    impact_on_tile_underwater_ = rm.sample(audio_tags::TILE_IMPACT_UNDERWATER, CACHE_TEMPORARY, this);
  }
}

void MovingObject::initialize() {
  StageObject::initialize();
  if (!effects_blender.contains(TRANSF_EFFECT_GRAVITY)) {
    gravity_effect_ = make_ref<MotionEffect>(settings().gravity, Vector2());
    gravity_effect_->active = false;
    effects_blender.add(gravity_effect_, TRANSF_EFFECT_GRAVITY);
  }
  liquid_gravity_effect_ = make_ref<LiquidGravityEffect>(WATER_GRAVITY);
  liquid_gravity_effect_->active = false;
  effects_blender.add(liquid_gravity_effect_, TRANSF_EFFECT_LIQUID_GRAVITY);
}

void MovingObject::end_turning() {
  set_sprite(walk_sprite);
  current_frame = 0;
  state_ = MovingState::Walking;
  if (is_attached_to_path()) {
    set_rotation(path_node_->value->rotation());
    update_bounding_box();
    place_object_in_begining_path();
  }
  update_bounding_box();
}

void MovingObject::hide() {
  StageObject::hide();
  hide_bubbles();
}

void MovingObject::on_last_frame() {
  if (is_dead()) {  // a death animation may be playing
    StageObject::on_last_frame();
    return;
  }
  if (is_turning()) end_turning();
}

void MovingObject::on_enter_liquid(StageObject* liquid) {
  StageObject::on_enter_liquid(liquid);
  if (is_falling()) add_gravity_effect(Vector2());
}

void MovingObject::on_exit_liquid() {
  StageObject::on_exit_liquid();
  hide_bubbles();
}

void MovingObject::place_object_in_begining_path() {
  const PathSegment& s = *path_node_->value;
  if (direction == WalkDirection::Clockwise) {
    set_position(s.p0());
    set_position(position() + s.normal() * -sprite()->bounding_box().left());
  } else {
    set_position(s.p1());
    set_position(position() - s.normal() * -sprite()->bounding_box().left());
  }
}

Array<BoardPathNode*> MovingObject::colliding_paths(const BoundingSquare& bs) {
  Array<QuadtreeContainable*> found;
  Stage::current()->board().quadtree().colliding_objects(bs, Stage::QUADTREE_PATH_LIST_IDX, found);
  Array<BoardPathNode*> out;
  for (QuadtreeContainable* c : found) out.push(static_cast<BoardPathNode*>(c));
  return out;
}

void MovingObject::check_collisions_with_paths(OOBoundingBox bb_old) {
  if (!can_collide()) return;
  Board& board = Stage::current()->board();
  if (same_box(bb_old, bounding_box)) {
    Array<BoardPathNode*> nodes = colliding_paths(bb_old.to_bounding_square());
    for (BoardPathNode* n : nodes) {
      adjust_object_to_path(*n->value, 1.0f, 1.0f, 1.0f, 0.0f);
      update_bounding_box();
    }
    bb_old = bounding_box;
  }
  Vector2 pi, bb_point;
  BoardPathNode* path = nullptr;
  CollidingCorner corner;
  i32 loops = 0, collisions = 0;  // nLoop
  while (board.collides(this, bb_old, bounding_box, pi, path, corner, bb_point) > 0) {
    react_to_colision(pi, path, corner, bb_point);
    collisions++;
    if (is_attached_to_path()) break;
    // The original's release build never counted these loops (only DEBUG threw after 10); the port stops
    // a loop that would never end.
    if (++loops > 1000) break;
  }
  if (collisions == 0) {
    loops = 0;
    if (quadtree) quadtree->object_moved(this);
    while (board.collides(this, bb_old, bounding_box, pi, path, corner, bb_point) > 0) {
      react_to_colision(pi, path, corner, bb_point);
      if (is_attached_to_path()) break;
      if (++loops > 1000) break;
    }
  }
}

void MovingObject::update(const BrainGameTime& t) {
  previous_position = position();
  OOBoundingBox bb_old = bounding_box;
  StageObject::update(t);
  if (killed_) {
    set_sprite(walk_sprite);  // "TODO this should be the kill animation"
    current_frame = 0;
    if (bounding_box_changed) reposition_object_in_quadtree();
    return;
  }
  if (is_disposed() || is_dead()) return;
  if (is_attached_to_path() && can_walk() && state_ == MovingState::Walking) do_walk(t);
  if (!is_attached_to_path()) {
    if (can_fall() && !is_falling()) set_state_to_airborne();
    if (!ignore_path_collisions && can_collide()) check_collisions_with_paths(bb_old);
  }
  if (bubbles_movement_anim_->visible) bubbles_movement_anim_->update(t);
  if (is_falling() && previous_position.y < position().y) falling_height_ += position().y - previous_position.y;
}

void MovingObject::remove_gravity_effect() {
  gravity_effect_->active = false;
  liquid_gravity_effect_->active = false;
  hide_bubbles();
}

void MovingObject::add_gravity_effect(Vector2 initial_speed) {
  if (is_under_liquid()) {
    gravity_effect_->active = false;
    liquid_gravity_effect_->active = true;
    liquid_gravity_effect_->reset();
    bubbles_movement_anim_->visible = true;
    if (bubbles_sound_) bubbles_sound_->play(true);
  } else {
    liquid_gravity_effect_->active = false;
    gravity_effect_->active = true;
    gravity_effect_->reset(initial_speed);
  }
}

void MovingObject::hide_bubbles() {
  if (bubbles_movement_anim_) bubbles_movement_anim_->visible = false;
  if (bubbles_sound_) bubbles_sound_->stop();
}

void MovingObject::play_hit_floor_impact_sound(bool breakable) {
  if (falling_height_ <= Stage::TILE_HEIGHT / 2) return;
  // The original computed a volume here and never used it.
  if (is_under_liquid()) {
    if (impact_on_tile_underwater_) impact_on_tile_underwater_->play();
  } else if (breakable) {
    if (impact_on_breakable_tile_sound_) impact_on_breakable_tile_sound_->play();
  } else if (impact_on_tile_sound_) {
    impact_on_tile_sound_->play();
  }
}

void MovingObject::on_hit_floor(bool breakable) {
  play_hit_floor_impact_sound(breakable);
  if (can_walk()) set_state_to_walk();
}

void MovingObject::react_to_colision(Vector2 point, BoardPathNode* node, CollidingCorner, Vector2) {
  const PathSegment& seg = *node->value;
  using ST = PathSegment::SegmentType;
  if (seg.wall_type() == ST::Floor || (can_walk_on_walls() && seg.wall_type() != ST::Floor && seg.behavior != PathSegmentBehavior::ReverseWalk)) {
    path_node_ = node;
    if (seg.wall_type() == ST::Floor) on_hit_floor(seg.floor_is_breakable);
    else if (seg.wall_type() == ST::Ceiling) invert_direction();
    set_rotation(path_node_->value->rotation());
    adjust_object_to_path(0.0f);
    remove_hoover_effect();
    remove_gravity_effect();
    dynamic_flags &= ~dynamic_flags::IsFalling;
    if (can_hoover()) add_hoover_effect();
    on_tile_collision(seg.wall_type());
  } else {  // a wall or ceiling for objects that can't walk on walls
    const BoundingSquare& sbb = sprite()->bounding_box();
    switch (seg.wall_type()) {
      case ST::Ceiling:
        add_gravity_effect(Vector2(gravity_effect_->current_speed.x, 0.0f));
        set_position(Vector2(position().x, point.y - sbb.top() + 1.0f));
        break;
      case ST::LeftWall:
        add_gravity_effect(Vector2(-gravity_effect_->current_speed.x * BOUNCE_XSPEED_DECAY, gravity_effect_->current_speed.y));
        set_position(Vector2(position().x - (aa_bounding_box.left() - point.x) + 1.0f, position().y));
        if (direction == WalkDirection::CounterClockwise) invert_direction();
        break;
      case ST::RightWall:
        add_gravity_effect(Vector2(-gravity_effect_->current_speed.x * BOUNCE_XSPEED_DECAY, gravity_effect_->current_speed.y));
        set_position(Vector2(point.x - sbb.width() - sbb.left() - 1.0f, position().y));
        if (direction == WalkDirection::Clockwise) invert_direction();
        break;
      default: break;
    }
  }
  update_bounding_box();
  if (quadtree) quadtree->object_moved(this);
}

void MovingObject::set_direction(WalkDirection d) {
  direction = d;
  sprite_effect = d == WalkDirection::Clockwise ? SPRITE_NONE : SPRITE_FLIP_H;
}

bool MovingObject::can_walk_on_path(const BoardPathNode* node) const {
  if (!node) return false;
  const PathSegment& s = *node->value;
  if (s.behavior == PathSegmentBehavior::WalkableCW && direction != WalkDirection::Clockwise) return false;
  if (s.behavior == PathSegmentBehavior::WalkableCCW && direction != WalkDirection::CounterClockwise) return false;
  if (s.behavior == PathSegmentBehavior::ReverseWalk || s.behavior == PathSegmentBehavior::None) return false;
  if (s.wall_type() != PathSegment::SegmentType::Floor && !can_walk_on_walls()) return false;
  return true;
}

void MovingObject::set_state_to_inner_turn(f32 excess) {
  state_ = MovingState::InnerTurning;
  set_sprite(inner_turn_sprite);
  current_frame = (i32)(excess * (f32)sprite()->frame_count() / sprite()->bounding_box().width());
  if (current_frame >= (i32)sprite()->frame_count()) current_frame = (i32)sprite()->frame_count() - 1;
  set_position(direction == WalkDirection::Clockwise ? path_node_->value->p0() : path_node_->value->p1());
  update_bounding_box();
}

void MovingObject::set_state_to_outer_turn(f32 excess) {
  state_ = MovingState::OuterTurning;
  set_sprite(outer_turn_sprite);
  current_frame = (i32)(excess * (f32)sprite()->frame_count() / sprite()->bounding_box().width());
  if (current_frame >= (i32)sprite()->frame_count()) current_frame = (i32)sprite()->frame_count() - 1;
  set_position(direction == WalkDirection::Clockwise ? path_node_->value->p0() : path_node_->value->p1());
  update_bounding_box();
}

void MovingObject::set_state_to_airborne() {
  falling_height_ = 0;
  remove_hoover_effect();
  if (is_turning()) set_state_to_walk();
  if (!gravity_effect_->active) add_gravity_effect(Vector2());
  dynamic_flags |= dynamic_flags::IsFalling;
  dettach_from_path();
  update_bounding_box();
  state_ = MovingState::Airbone;
}

void MovingObject::set_state_to_walk() {
  current_frame = 0;
  set_sprite(walk_sprite);
  state_ = MovingState::Walking;
  sprite_playback_mode = PlaybackMode::Loop;
  dynamic_flags &= ~dynamic_flags::IsFalling;
  if (is_attached_to_path() && path_node_->value->wall_type() == PathSegment::SegmentType::Floor) adjust_object_to_floor();
}

void MovingObject::project(f32 spd) {
  f32 angle = (f32)services().rand.next(360) * 3.14159265358979f / 180.0f;
  project(Matrix::rotation_z(angle).transform(Vector2(1.0f, 0.0f)), spd);
}

void MovingObject::project(Vector2 dir, f32 spd) {
  f32 len = dir.length();
  dir = len != 0 ? Vector2(dir.x / len, dir.y / len) : Vector2(NAN, NAN);
  add_gravity_effect(dir * spd);
}

void MovingObject::project_with_rotation(Vector2 dir, f32 projection_speed, f32 rotation_speed) {
  project(dir, projection_speed);
  effects_blender.add(make_ref<RotationEffect>(rotation_speed));
}

void MovingObject::kill_with_gravity_effect() {
  dynamic_flags = dynamic_flags::IsDead | dynamic_flags::IsVisible;
  static_flags = static_flags::CanFall;
  add_gravity_effect(Vector2());
  move_to_foreground();
}

void MovingObject::kill() {
  if (!can_die()) return;
  StageObject::kill();
  current_frame = 0;
  set_sprite(walk_sprite);
  state_ = MovingState::Stopped;
}

void MovingObject::kill_with_projection() {
  kill_me();
  set_rotation(0);
  f32 angle = (f32)(services().rand.next(90) - 135) * 3.14159265358979f / 180.0f;
  project(Vector2((f32)cos((f64)angle), (f32)sin((f64)angle)), 30.0f);
  auto_dispose_if_dead_on_animation_end_ = false;
}

void MovingObject::kill_by_crate() {
  if (project_when_killed_by_crate_) kill_with_projection();
  else dettach_from_path();
}

void MovingObject::draw(bool shadow) {
  StageObject::draw(shadow);
  if (bubbles_movement_anim_ && bubbles_movement_anim_->visible && in_liquid_ref_ &&
      in_liquid_ref_->get_depth(position()) > (f32)bubbles_movement_anim_->height())
    bubbles_movement_anim_->draw(Stage::current()->sprite_batch(), position());
}

void MovingObject::add_hoover_effect() {
  if (!hoover_effect_) {
    hoover_effect_ = make_ref<HooverEffect>(OBJ_HOOVER_SPEED, OBJ_HOOVER_POWER, 0.0f);
    effects_blender.add(hoover_effect_, TRANSF_EFFECT_HOOVER);
  }
  hoover_effect_->active = true;
  hoover_effect_->reset();
  set_position(Vector2(position().x, position().y - 5));
}

void MovingObject::remove_hoover_effect() {
  if (!hoover_effect_) return;
  hoover_effect_->active = false;
  if (is_attached_to_path() && path_node_->value->wall_type() == PathSegment::SegmentType::Floor) {
    adjust_object_to_floor();
    update_bounding_box();
  }
}

void MovingObject::set_tail_in_end_of_path() {
  if (!is_attached_to_path()) return;
  using ST = PathSegment::SegmentType;
  const PathSegment& s = *path_node_->value;
  if (direction == WalkDirection::CounterClockwise) {
    switch (s.wall_type()) {
      case ST::Floor: set_object_lr_corner_to_point(s.p1()); break;
      case ST::RightWall: set_object_ur_corner_to_point(s.p1()); break;
      case ST::LeftWall: set_object_ll_corner_to_point(s.p1()); break;
      case ST::Ceiling: set_object_ul_corner_to_point(s.p1()); break;
      default: break;
    }
  } else {
    switch (s.wall_type()) {
      case ST::Floor: set_object_ll_corner_to_point(s.p0()); break;
      case ST::RightWall: set_object_lr_corner_to_point(s.p0()); break;
      case ST::LeftWall: set_object_ul_corner_to_point(s.p0()); break;
      case ST::Ceiling: set_object_ur_corner_to_point(s.p0()); break;
      default: break;
    }
  }
}

void MovingObject::set_object_ll_corner_to_point(Vector2 p) {
  set_position(Vector2(position().x + (p.x - aa_bounding_box.left()), position().y + (p.y - aa_bounding_box.bottom())));
}
void MovingObject::set_object_lr_corner_to_point(Vector2 p) {
  set_position(Vector2(position().x - (aa_bounding_box.right() - p.x), position().y + (p.y - aa_bounding_box.bottom())));
}
void MovingObject::set_object_ul_corner_to_point(Vector2 p) {
  set_position(Vector2(position().x + (p.x - aa_bounding_box.left()), position().y - (aa_bounding_box.top() - p.y)));
}
void MovingObject::set_object_ur_corner_to_point(Vector2 p) {
  set_position(Vector2(position().x - (aa_bounding_box.right() - p.x), position().y - (aa_bounding_box.top() - p.y)));
}

void MovingObject::adjust_object_to_path(f32 side_walls_margin) {
  if (!is_attached_to_path()) return;
  update_bounding_box();
  adjust_object_to_path(*path_node_->value, side_walls_margin, 0, 0, 0);
}

void MovingObject::place_object_inside_path() {
  if (!is_attached_to_path()) return;
  const PathSegment& path = *path_node_->value;
  bool prev_turn = path_node_->previous->value->rotation() != path.rotation();
  bool next_turn = path_node_->next->value->rotation() != path.rotation();
  if (!prev_turn && !next_turn) return;  // not on a turn
  const BoundingSquare& bb = aa_bounding_box;
  using ST = PathSegment::SegmentType;
  switch (path.wall_type()) {
    case ST::LeftWall:
      if (bb.upper_left.y < path.p0().y && prev_turn) set_object_ul_corner_to_point(path.p0());
      if (bb.lower_left.y > path.p1().y && next_turn) set_object_ll_corner_to_point(path.p1());
      break;
    case ST::RightWall:
      if (bb.upper_right.y < path.p1().y && next_turn) set_object_ur_corner_to_point(path.p1());
      if (bb.lower_right.y > path.p0().y && prev_turn) set_object_lr_corner_to_point(path.p0());
      break;
    case ST::Floor:
      if (bb.lower_left.x < path.p0().x && prev_turn) set_object_ll_corner_to_point(path.p0());
      if (bb.lower_right.x > path.p1().x && next_turn) set_object_lr_corner_to_point(path.p1());
      break;
    case ST::Ceiling:
      if (bb.upper_left.x < path.p1().x && next_turn) set_object_ul_corner_to_point(path.p1());
      if (bb.upper_right.x > path.p0().x && prev_turn) set_object_ur_corner_to_point(path.p0());
      break;
    default: break;
  }
}

void MovingObject::adjust_object_to_path(const PathSegment& seg, f32 side, f32 top, f32, f32 floor) {
  using ST = PathSegment::SegmentType;
  switch (seg.wall_type()) {
    case ST::RightWall: set_position(Vector2(position().x + (seg.p0().x - aa_bounding_box.right()) - side, position().y)); break;
    case ST::LeftWall: set_position(Vector2(position().x - (aa_bounding_box.left() - seg.p0().x) + side, position().y)); break;
    case ST::Ceiling: set_position(Vector2(position().x, position().y - (aa_bounding_box.top() - seg.p0().y) + top)); break;
    case ST::Floor: set_position(Vector2(position().x, position().y + (seg.p0().y - aa_bounding_box.bottom()) - floor)); break;
    default: break;
  }
}

void MovingObject::adjust_object_to_floor() {
  set_position(Vector2(position().x, position().y + (path_node_->value->p0().y - aa_bounding_box.bottom())));
}

void MovingObject::make_fall() {
  if (!is_attached_to_path()) return;
  switch (path_node_->value->wall_type()) {
    case PathSegment::SegmentType::Floor: return;
    case PathSegment::SegmentType::LeftWall:
      set_sprite(walk_sprite);
      set_position(Vector2(position().x + 50, position().y));
      update_bounding_box();
      break;
    default: break;
  }
  dettach_from_path();
}

}  // namespace snails
