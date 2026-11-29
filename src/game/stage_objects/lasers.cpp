#include "stage_objects/lasers.h"

#include <math.h>
#include <strings.h>

#include "configuration/game_settings.h"
#include "consts.h"
#include "core/log.h"
#include "game_services.h"
#include "resources/resource_manager.h"
#include "stage_objects/snail.h"
#include "stages/board.h"
#include "stages/stage.h"
#include "stages/stage_cursor.h"
#include "stages/stage_data.h"

namespace snails {

static ResourceManager& rm() { return *services().resources; }
static constexpr f32 DEG = 3.14159265358979f / 180.0f;
static const Sprite* laser_sprite(const char* name) {
  return rm().sprite(String::format("spriteset/laser-beam/%s", name), CACHE_TEMPORARY);
}

Color laser_xna_color(LaserBeamColor c) {
  switch (c) {
    case LaserBeamColor::Cyan: return Color(26, 201, 255);
    case LaserBeamColor::Green: return Color(95, 255, 30);
    case LaserBeamColor::Magenta: return Color(255, 0, 255);
  }
  return Color::white();
}

LaserBeamColor parse_laser_color(StrView s, LaserBeamColor def) {
  String v(s);
  if (strcasecmp(v.c_str(), "Cyan") == 0) return LaserBeamColor::Cyan;
  if (strcasecmp(v.c_str(), "Magenta") == 0) return LaserBeamColor::Magenta;
  if (strcasecmp(v.c_str(), "Green") == 0) return LaserBeamColor::Green;
  return def;
}

static const char* laser_color_name(LaserBeamColor c) {
  switch (c) {
    case LaserBeamColor::Magenta: return "Magenta";
    case LaserBeamColor::Green: return "Green";
    default: return "Cyan";
  }
}

// --- LaserBeam ---------------------------------------------------------------------------------------

static constexpr i32 BEAM_THICKNESS = 5;

void LaserBeam::copy(const StageObject& other) {
  laser_color = static_cast<const LaserBeam&>(other).laser_color;
  MovingObject::copy(other);
}

void LaserBeam::set_beam_rotation(f32 v) {
  beam_rotation_ = v;
  if (beam_rotation_ > 180.0f) beam_rotation_ -= 360.0f;
  else if (beam_rotation_ < -180.0f) beam_rotation_ += 360.0f;
}

void LaserBeam::set_visible(bool v) {
  if (is_visible() == v) return;
  if (v) {
    dynamic_flags |= dynamic_flags::IsVisible;
  } else {
    dynamic_flags &= ~dynamic_flags::IsVisible;
    if (next_beam_) next_beam_->set_visible(false);
  }
}

void LaserBeam::load_content() {
  MovingObject::load_content();
  laser_sprite_ = laser_sprite("Laser");
}

void LaserBeam::initialize() {
  MovingObject::initialize();
  beam_end_point_ = beam_origin_ = Vector2();
  beam_color_effect_ = make_ref<ColorEffect>(Color::white(), laser_xna_color(laser_color), 0.1f, true);
  beam_color_effect_->active = false;
  compute_beam();
}

LaserBeam* LaserBeam::create_and_activate(LaserCannonBase* source) {
  Ref<StageObject> obj = Stage::current()->stage_data().object_no_initialize(LASER_BEAM_ID);
  if (!obj || obj->type() != StageObjectType::LaserBeam) {
    BRAIN_LOG_ERROR("LaserBeam: no %s object in the stage data", LASER_BEAM_ID);
    return nullptr;
  }
  LaserBeam* beam = static_cast<LaserBeam*>(obj.get());
  beam->beam_source_ = source;
  beam->laser_color = source->laser_color;
  beam->load_content();
  beam->initialize();
  Stage::current()->add_object_in_runtime(obj);
  return beam;
}

void LaserBeam::hide() {
  MovingObject::hide();
  if (next_beam_) next_beam_->hide();
}

void LaserBeam::compute_beam() {
  if (next_beam_) next_beam_->hide();
  Vector2 origin = position();
  Vector2 end = origin + mathematics::rotate_vector(Vector2(0, -999999), beam_rotation_);
  Vector2 p1;
  if (Stage::current()->board().bounding_box().intersects_line(origin, end, p1)) end = p1;
  beam_end_point_ = end;
  beam_origin_ = origin;
  beam_length_ = (beam_end_point_ - beam_origin_).length();
}

void LaserBeam::compute_beam_bb() {
  BoundingSquare bs(Vector2(), (f32)BEAM_THICKNESS, -beam_length_);
  beam_bs2_ = Rectangle((i32)position().x, (i32)position().y, BEAM_THICKNESS, (i32)beam_length_);
  beam_bs_ = transform_bounding_box(bs);
  quadtree_beam_bs_ = beam_bs_.to_bounding_square();
  reposition_object_in_quadtree();
}

void LaserBeam::on_collide(QuadtreeContainable& obj, i32 list_idx) {
  switch (list_idx) {
    case Stage::QUADTREE_SNAIL_LIST_IDX: {
      Snail* snail = static_cast<StageObject*>(&obj)->as_snail();
      if (snail && snail->check_collision_with_laser_beam(beam_origin_, beam_end_point_)) snail->kill_by_laser();
      break;
    }
    case Stage::QUADTREE_STAGEOBJ_LIST_IDX: {
      StageObject* o = static_cast<StageObject*>(&obj);
      if (o->type() == StageObjectType::LaserBeamMirror) {
        collided_with_mirror(static_cast<LaserBeamMirror*>(o));
      } else if (o->type() == StageObjectType::LaserBeamSwitch) {
        Vector2 p;
        if (static_cast<LaserBeamSwitch*>(o)->on_laser_beam_collided(*this, p)) crop_beam(p);
      }
      break;
    }
    case Stage::QUADTREE_PATH_LIST_IDX: {
      BoardPathNode* node = static_cast<BoardPathNode*>(&obj);
      Vector2 v;
      if (node->value &&
          mathematics::line_line_intersection(beam_origin_, beam_end_point_, node->value->p0(), node->value->p1(), v))
        crop_beam(v);
      break;
    }
  }
}

void LaserBeam::crop_beam(Vector2 p) {
  beam_end_point_ = p;
  beam_length_ = (beam_end_point_ - beam_origin_).length();
}

void LaserBeam::collided_with_mirror(LaserBeamMirror* mirror) {
  Vector2 colliding_point;
  // The second test avoids colliding with the mirror the beam starts on.
  if (!mirror->collides_with_beam(*this, colliding_point) || reflecting_mirror_ == mirror) return;
  Vector2 reflector_point;
  if (!mirror->beam_collides_with_reflector(*this, reflector_point)) {
    crop_beam(colliding_point);
    return;
  }
  crop_beam(reflector_point);
  if (!beam_source_ || beam_source_->count_beam_mirror_collisions(mirror) > 0) return;
  f32 mirror_rotation = mirror->mirror_absolute_rotation < 0 ? mirror->mirror_absolute_rotation + 180 : mirror->mirror_absolute_rotation;
  if (fabsf(mirror_rotation - beam_rotation_) > 10.0f) {
    if (!next_beam_) next_beam_ = create_and_activate(beam_source_);
    if (!next_beam_) return;
    next_beam_->set_beam_rotation(-beam_rotation_ + mirror_rotation * 2);
    next_beam_->reflecting_mirror_ = mirror;
    next_beam_->set_visible(true);
    next_beam_->set_position(reflector_point);
  }
}

void LaserBeam::update(const BrainGameTime& t) {
  MovingObject::update(t);
  if (!is_visible()) return;
  set_rotation(beam_rotation_);
  compute_beam();
  compute_beam_bb();
  do_quadtree_collisions(Stage::QUADTREE_PATH_LIST_IDX);
  do_quadtree_collisions(Stage::QUADTREE_STAGEOBJ_LIST_IDX);
  do_quadtree_collisions(Stage::QUADTREE_SNAIL_LIST_IDX);
  compute_beam_bb();
  if (is_visible()) beam_color_effect_->update(t);
}

void LaserBeam::draw(bool) {
  if (!is_visible() || !laser_sprite_ || laser_sprite_->frames.empty()) return;
  // Sprite.Draw(position, frame, rcDest, color, rotation): the destination rectangle rotated about the offset.
  Stage::current()->sprite_batch().draw(laser_sprite_->texture, beam_bs2_, &laser_sprite_->frames[0].rect,
                                        beam_color_effect_->color(), (beam_rotation_ + 180.0f) * DEG,
                                        laser_sprite_->offset, SPRITE_NONE);
}

// --- RotationController ------------------------------------------------------------------------------

static constexpr i32 CONTROLLER_HOTSPOT_IDX = 1, CONTROLLER_HOTSPOT_IDX_TOUCH = 2;
static constexpr f32 SENSIVITY_HD = 0.04f, MAX_OFFSET = 10.0f;

void RotationController::load_content() {
  arrows_sprite_ = laser_sprite("ControllerArrows");
  controller_sprite_ = laser_sprite("LaserController");
  tick_sound_ = rm().sample(audio_tags::ROTAION_CONTROLLER_TICK, CACHE_TEMPORARY, parent_->controlled_object());
}

void RotationController::initialize() {
  arrows_anim_ = make_ref<SpriteAnimation>(arrows_sprite_);
  controller_frame_ = 0;
  arrow_fade_effect_ = make_ref<ColorEffect>(Color::white(), Color(0, 0, 0, 0), 0.05f, false);
  arrow_fade_effect_->active = false;
  sensivity_ = SENSIVITY_HD;  // the port always runs the HD presentation
  controller_bb_idx_ = settings().use_touch ? CONTROLLER_HOTSPOT_IDX_TOUCH : CONTROLLER_HOTSPOT_IDX;
  refresh();
}

void RotationController::update(const BrainGameTime& t) {
  if (arrows_anim_) arrows_anim_->update(t);
  if (arrow_fade_effect_ && arrow_fade_effect_->active) arrow_fade_effect_->update(t);
}

void RotationController::draw() {
  if (!controller_sprite_) return;
  StageObject* o = parent_->controlled_object();
  controller_sprite_->draw(Stage::current()->sprite_batch(), controller_position_, controller_frame_, o->rotation(),
                           o->sprite_effect);
}

void RotationController::draw_foreground() {
  if (!arrows_anim_) return;
  StageObject* o = parent_->controlled_object();
  arrows_anim_->draw(Stage::current()->sprite_batch(), left_arrow_position_, o->rotation(), arrows_anim_->sprite_effect,
                     arrow_fade_effect_->color());
}

void RotationController::refresh() {
  if (!controller_sprite_ || controller_sprite_->bounding_boxes.empty()) return;
  StageObject* o = parent_->controlled_object();
  BoundingSquare bs = controller_sprite_->bounding_box().transform(position_);
  OOBoundingBox oobb = o->transform_bounding_box(bs);
  controller_position_ = o->is_horizontally_flipped() ? oobb.p1 : oobb.p0;
  left_arrow_position_ = oobb.center();
  u32 idx = (u32)controller_bb_idx_ < controller_sprite_->bounding_boxes.size() ? (u32)controller_bb_idx_ : 0;
  bs = controller_sprite_->bounding_boxes[idx].transform(position_);
  bb_hot_spot_ = o->transform_bounding_box(bs).to_bounding_square();
}

bool RotationController::query_interacting() const {
  Stage& st = *Stage::current();
  if (st.cursor().screen_position() == Vector2()) return false;
  if (cursor_down_) return true;
  return contains(st.cursor().position());
}

void RotationController::cursor_action_pressed(Vector2 cursor_pos) {
  if (!cursor_down_) {
    interacting_initial_pos_ = cursor_pos;
    cursor_down_ = true;
    arrow_fade_effect_->active = true;
    arrow_fade_effect_->set_start_color(arrow_fade_effect_->current_color());
    arrow_fade_effect_->set_end_color(Color(0, 0, 0, 0));
    return;
  }
  if (cursor_pos == interacting_initial_pos_) return;
  i32 dir = 0;
  switch ((i32)parent_->controlled_object()->rotation()) {
    case 0: dir = cursor_pos.x > interacting_initial_pos_.x ? 1 : -1; break;
    case 90: dir = cursor_pos.y > interacting_initial_pos_.y ? 1 : -1; break;
    case 180: dir = cursor_pos.x > interacting_initial_pos_.x ? -1 : 1; break;
    case 270: dir = cursor_pos.y > interacting_initial_pos_.y ? -1 : 1; break;
  }
  f32 length_moved = (interacting_initial_pos_ - cursor_pos).length_squared();
  f32 offset = -(length_moved * sensivity_ * (f32)dir);
  if (offset > MAX_OFFSET) offset = MAX_OFFSET;  // As in the original: only the upper bound is clamped.
  if (parent_->controller_value_changed(offset)) {
    controller_frame_++;
    if (controller_frame_ >= (i32)controller_sprite_->frame_count()) controller_frame_ = 0;
    if (tick_sound_) tick_sound_->play();
  }
  interacting_initial_pos_ = cursor_pos;
}

void RotationController::cursor_action_released() {
  cursor_down_ = false;
  arrow_fade_effect_->set_start_color(arrow_fade_effect_->current_color());
  arrow_fade_effect_->set_end_color(Color::white());
}

// --- LaserCannonBase ---------------------------------------------------------------------------------

void LaserCannonBase::copy(const StageObject& other) {
  const LaserCannonBase& o = static_cast<const LaserCannonBase&>(other);
  blink_time_on = o.blink_time_on;
  blink_time_off = o.blink_time_off;
  with_blink = o.with_blink;
  turned_on = o.turned_on;
  laser_color = o.laser_color;
  state_ = o.state_;
  MovingObject::copy(other);
}

void LaserCannonBase::load_content() {
  MovingObject::load_content();
  laser_sound_ = rm().sample(audio_tags::LASER, CACHE_TEMPORARY, this);
}

void LaserCannonBase::initialize() {
  MovingObject::initialize();
  laser_xna_color_ = laser_xna_color(laser_color);
  // As in the original: BlinkTimeOn is passed for both the visible and the hidden time.
  blink_effect_ = make_ref<BlinkEffect>(blink_time_on, blink_time_on);
  blink_effect_->active = false;
  blink_effect_->auto_delete_on_end = false;
  effects_blender.add(blink_effect_);
  if (!laser_beam_) laser_beam_ = LaserBeam::create_and_activate(this);
  if (!laser_beam_) return;
  if (turned_on) set_turning_on_state(false);
  else laser_beam_->hide();
}

i32 LaserCannonBase::count_beam_mirror_collisions(LaserBeamMirror* mirror) const {
  i32 count = 0;
  for (LaserBeam* b = laser_beam_; b && b->is_visible(); b = b->next_beam())
    if (b->reflecting_mirror() == mirror) count++;
  return count;
}

void LaserCannonBase::update(const BrainGameTime& t) {
  MovingObject::update(t);
  if (state_ == State::On && with_blink && laser_beam_) {
    laser_beam_->set_visible(blink_effect_->visible());
    blink_effect_->update(t);
  }
}

void LaserCannonBase::set_turning_on_state(bool) {
  state_ = State::On;
  if (laser_beam_) laser_beam_->set_visible(true);
}

void LaserCannonBase::switch_off() {
  if (laser_beam_) laser_beam_->set_visible(false);
  turned_on = false;
  if (blink_effect_) blink_effect_->active = false;
  state_ = State::Off;
}

void LaserCannonBase::init_from_record(const Record& r) {
  MovingObject::init_from_record(r);
  turned_on = r.get_bool("turnedOn", turned_on);
  state_ = turned_on ? State::TurningOn : State::Off;
  blink_time_on = r.get_double("blinkTimeOn", blink_time_on);
  blink_time_off = r.get_double("blinkTimeOff", blink_time_off);
  with_blink = r.get_bool("withBlink", with_blink);
  laser_color = parse_laser_color(r.get_string("colorType", laser_color_name(laser_color)), laser_color);
}

// --- FixedLaserCannon --------------------------------------------------------------------------------

void FixedLaserCannon::initialize() {
  LaserCannonBase::initialize();
  if (!laser_beam_) return;
  laser_beam_->set_beam_rotation(rotation());
  laser_beam_->set_position(transform_sprite_frame_bb(0).center());
}

// --- ControllableLaserCannon -------------------------------------------------------------------------

static constexpr i32 CANNON_POSITION_BS_IDX = 0, ON_OFF_BUTTON_IDX = 1, CONTROLLER_IDX = 2, BEAM_ORIGIN_BS_IDX = 0,
                     GLOW_BS_IDX = 1;
static constexpr f64 TURNING_ON_TIME = 1000;

void ControllableLaserCannon::copy(const StageObject& other) {
  cannon_rotation = static_cast<const ControllableLaserCannon&>(other).cannon_rotation;
  LaserCannonBase::copy(other);
}

void ControllableLaserCannon::load_content() {
  LaserCannonBase::load_content();
  cannon_sprite_ = laser_sprite("LaserBeamCannon");
  on_off_sprite_ = laser_sprite("CannonState");
  sphere_sprite_ = laser_sprite("CannonSphere");
  laser_start_anim_ = make_ref<SpriteAnimation>(laser_sprite("LaserBeamStart"));
  laser_glow_anim_ = make_ref<SpriteAnimation>(laser_sprite("CannonGlow"));
  controller_.load_content();
  start_up_sound_ = rm().sample(audio_tags::LASER_POWER_UP, CACHE_TEMPORARY, this);
}

void ControllableLaserCannon::initialize() {
  LaserCannonBase::initialize();
  laser_start_anim_->blend_color = laser_xna_color_;
  laser_glow_anim_->blend_color = laser_xna_color_;
  update_cannon();
  controller_.initialize();
}

void ControllableLaserCannon::update_cannon() {
  if (cannon_rotation > MAX_ROTATION) cannon_rotation = MAX_ROTATION;
  if (cannon_rotation < MIN_ROTATION) cannon_rotation = MIN_ROTATION;
  const Sprite* s = sprite();
  if (!s || s->bounding_boxes.size() <= (u32)CONTROLLER_IDX || !cannon_sprite_ || cannon_sprite_->bounding_boxes.size() <= (u32)GLOW_BS_IDX ||
      !laser_beam_)
    return;
  f32 flip = is_horizontally_flipped() ? -1.0f : 1.0f;  // flips the bounding boxes
  auto flipped_center = [&](const BoundingSquare& b) { return Vector2(b.center().x * flip, b.center().y); };
  on_off_button_position_ = mathematics::transform_vector(flipped_center(s->bounding_boxes[ON_OFF_BUTTON_IDX]), rotation(), position());
  cannon_position_ = transform_sprite_frame_bb(CANNON_POSITION_BS_IDX).center();
  Vector2 cannon_center = flipped_center(s->bounding_boxes[CANNON_POSITION_BS_IDX]);
  Vector2 pos = mathematics::transform_vector(flipped_center(cannon_sprite_->bounding_boxes[BEAM_ORIGIN_BS_IDX]), cannon_rotation, cannon_center);
  laser_beam_->set_position(mathematics::transform_vector(pos, rotation(), position()));
  laser_beam_->sprite_effect = sprite_effect;
  laser_beam_->set_beam_rotation(cannon_rotation + rotation() + 90.0f + (is_horizontally_flipped() ? 180.0f : 0.0f));
  pos = mathematics::transform_vector(flipped_center(cannon_sprite_->bounding_boxes[GLOW_BS_IDX]), cannon_rotation, cannon_center);
  glow_position_ = mathematics::transform_vector(pos, rotation(), position());
  controller_.set_position(s->bounding_boxes[CONTROLLER_IDX].upper_left);
}

void ControllableLaserCannon::stage_startup_phase_ended() {
  LaserCannonBase::stage_startup_phase_ended();
  if (state_ == State::TurningOn && start_up_sound_) start_up_sound_->play();
}

void ControllableLaserCannon::update(const BrainGameTime& t) {
  LaserCannonBase::update(t);
  if (state_ == State::TurningOn && laser_beam_) {
    laser_beam_->set_visible(false);
    laser_start_anim_->visible = true;
    laser_start_anim_->update(t);
    turning_on_time_ -= t.elapsed_game().total_ms();
    if (turning_on_time_ <= 0) {
      state_ = State::On;
      laser_beam_->set_visible(true);
    }
  }
  Stage& st = *Stage::current();
  if (st.input() && controller_.contains(st.cursor().position()) && !st.cursor().is_interacting_with_object())
    st.cursor().set_interacting_object(this);
  controller_.update(t);
}

void ControllableLaserCannon::draw(bool shadow) {
  LaserCannonBase::draw(shadow);
  SpriteBatch& sb = Stage::current()->sprite_batch();
  f32 rot = cannon_rotation + rotation();
  if (on_off_sprite_) on_off_sprite_->draw(sb, on_off_button_position_, (i32)state_, rotation(), sprite_effect);
  if (state_ == State::TurningOn && laser_beam_)
    laser_start_anim_->draw(sb, laser_beam_->position(), rot, sprite_effect, laser_start_anim_->blend_color);
  if (!shadow) {
    if (sphere_sprite_) sphere_sprite_->draw(sb, glow_position_, 0, rot, sprite_effect, laser_xna_color_, 1);
    if (cannon_sprite_) cannon_sprite_->draw(sb, cannon_position_, 0, rot, sprite_effect);
  } else {
    if (sphere_sprite_) sphere_sprite_->draw(sb, glow_position_ + generic_consts::SHADOW_DEPTH, 0, rot, sprite_effect, shadow_color(), 1);
    if (cannon_sprite_) cannon_sprite_->draw(sb, cannon_position_ + generic_consts::SHADOW_DEPTH, 0, rot, sprite_effect, shadow_color(), 1);
  }
  controller_.draw();
  if (turned_on) laser_glow_anim_->draw(sb, glow_position_, 0.0f, sprite_effect, laser_glow_anim_->blend_color);
}

void ControllableLaserCannon::foreground_draw() {
  LaserCannonBase::foreground_draw();
  controller_.draw_foreground();
}

void ControllableLaserCannon::set_turning_on_state(bool play_sound) {
  turned_on = true;
  laser_start_anim_->visible = false;
  turning_on_time_ = TURNING_ON_TIME;
  blink_effect_->active = false;
  state_ = State::TurningOn;
  if (play_sound && start_up_sound_) start_up_sound_->play();
}

CursorType ControllableLaserCannon::query_cursor() { return CursorType::Select; }

bool ControllableLaserCannon::can_accept_cursor_interaction() {
  return Stage::current()->state == Stage::StageState::Playing;
}

bool ControllableLaserCannon::controller_value_changed(f32 value) {
  f32 prev = cannon_rotation;
  cannon_rotation -= value;
  update_cannon();
  return prev != cannon_rotation;
}

void ControllableLaserCannon::init_from_record(const Record& r) {
  LaserCannonBase::init_from_record(r);
  cannon_rotation = r.get_float("cannonRotation", cannon_rotation);
}

// --- LaserBeamMirror ---------------------------------------------------------------------------------

static constexpr i32 MIRROR_BS_IDX = 0, MIRROR_REFLECTOR_BS_IDX = 1, MIRROR_POSITION_BS_IDX = 0, MIRROR_CONTROLLER_IDX = 1;

void LaserBeamMirror::copy(const StageObject& other) {
  mirror_rotation_ = static_cast<const LaserBeamMirror&>(other).mirror_rotation_;
  MovingObject::copy(other);
}

void LaserBeamMirror::load_content() {
  MovingObject::load_content();
  controller_.load_content();
}

void LaserBeamMirror::initialize() {
  MovingObject::initialize();
  mirror_sprite_ = laser_sprite("Mirror");
  update_mirror();
  controller_.initialize();
}

void LaserBeamMirror::update_mirror() {
  if (mirror_rotation_ > MAX_ROTATION) mirror_rotation_ = MAX_ROTATION;
  if (mirror_rotation_ < MIN_ROTATION) mirror_rotation_ = MIN_ROTATION;
  mirror_absolute_rotation = mirror_rotation_ + mathematics::convert_angle_to_180(rotation());
  const Sprite* s = sprite();
  if (!s || s->bounding_boxes.size() <= (u32)MIRROR_CONTROLLER_IDX || !mirror_sprite_ ||
      mirror_sprite_->bounding_boxes.size() <= (u32)MIRROR_REFLECTOR_BS_IDX)
    return;
  mirror_reflector_position_ = mathematics::transform_vector(s->bounding_boxes[MIRROR_POSITION_BS_IDX].center(), rotation(), position());
  mirror_oobb_ = mirror_sprite_->bounding_boxes[MIRROR_BS_IDX].transform(mirror_absolute_rotation, mirror_reflector_position_);
  mirror_bb_ = mirror_oobb_.to_bounding_square();
  mirror_reflector_bb_ = mirror_sprite_->bounding_boxes[MIRROR_REFLECTOR_BS_IDX].transform(mirror_absolute_rotation, mirror_reflector_position_);
  reflector_center = mirror_reflector_bb_.center();
  controller_.set_position(s->bounding_boxes[MIRROR_CONTROLLER_IDX].upper_left);
}

bool LaserBeamMirror::collides_with_beam(const LaserBeam& beam, Vector2& p) const {
  return mirror_oobb_.intersects_line(beam.beam_origin(), beam.beam_end_point(), p) != OOBoundingBox::Segment::None;
}

bool LaserBeamMirror::beam_collides_with_reflector(const LaserBeam& beam, Vector2& p) const {
  return mirror_reflector_bb_.intersects_line(beam.beam_origin(), beam.beam_end_point(), p) == OOBoundingBox::Segment::P3P0;
}

void LaserBeamMirror::update(const BrainGameTime& t) {
  MovingObject::update(t);
  Stage& st = *Stage::current();
  if (st.input() && !st.cursor().is_interacting_with_object() && query_interacting()) st.cursor().set_interacting_object(this);
  controller_.update(t);
}

void LaserBeamMirror::draw(bool shadow) {
  SpriteBatch& sb = Stage::current()->sprite_batch();
  if (mirror_sprite_) {
    if (!shadow) mirror_sprite_->draw(sb, mirror_reflector_position_, 0, mirror_rotation_ + rotation(), SPRITE_NONE);
    else mirror_sprite_->draw(sb, mirror_reflector_position_ + generic_consts::SHADOW_DEPTH, 0, mirror_rotation_ + rotation(), SPRITE_NONE, shadow_color(), 1);
  }
  MovingObject::draw(shadow);
  controller_.draw();
}

void LaserBeamMirror::foreground_draw() {
  MovingObject::foreground_draw();
  controller_.draw_foreground();
}

CursorType LaserBeamMirror::query_cursor() { return CursorType::Select; }

bool LaserBeamMirror::can_accept_cursor_interaction() { return Stage::current()->state == Stage::StageState::Playing; }

bool LaserBeamMirror::controller_value_changed(f32 value) {
  f32 prev = mirror_rotation_;
  set_mirror_rotation(mirror_rotation_ - value);
  update_mirror();
  return prev != mirror_rotation_;
}

void LaserBeamMirror::init_from_record(const Record& r) {
  MovingObject::init_from_record(r);
  set_mirror_rotation(r.get_float("mirrorRotation", mirror_rotation_));
}

// --- LaserBeamSwitch ---------------------------------------------------------------------------------

static constexpr i32 RECEIVER_POS_BS_IDX = 0, POINTER_POS_BB_IDX = 0, RED_POS_BB_IDX = 1, GREEN_POS_BB_IDX = 2;
static constexpr f64 SWITCH_ACTIVATION_TIME = 5000;
static constexpr f32 MAX_POINTER_ANGLE = 310.0f;

void LaserBeamSwitch::copy(const StageObject& other) {
  laser_color = static_cast<const LaserBeamSwitch&>(other).laser_color;
  Switch::copy(other);
}

void LaserBeamSwitch::load_content() {
  Switch::load_content();
  lightning_sprite_ = laser_sprite("SwitchLightning");
  lights_sprite_ = laser_sprite("SwitchLights");
  pointer_sprite_ = laser_sprite("SwitchPointer");
  sphere_sprite_ = laser_sprite("SwitchSphere");
  electricity_sound_ = rm().sample(audio_tags::ELECTRICITY, CACHE_TEMPORARY, this);
  switch_sound_ = rm().sample(audio_tags::SWITCH_LEVER_ACTIVATING, CACHE_TEMPORARY, this);
}

void LaserBeamSwitch::initialize() {
  Switch::initialize();
  lightning_anim_ = make_ref<SpriteAnimation>(lightning_sprite_);
  lightning_anim_->visible = false;
  color_effect_ = make_ref<ColorEffect>(laser_xna_color(laser_color), Color(180, 180, 180), 0.01f, false);
  refresh();
}

void LaserBeamSwitch::refresh() {
  const Sprite* s = sprite();
  if (!s || s->bounding_circles.empty() || s->bounding_boxes.size() <= (u32)GREEN_POS_BB_IDX) return;
  bs_receiver_ = s->bounding_circles[RECEIVER_POS_BS_IDX].transform(position());
  switch_bb_ = bs_receiver_.containing_square();
  lightning_anim_->position = bs_receiver_.center;
  pointer_position_ = transform_sprite_frame_bb(POINTER_POS_BB_IDX).center();
  light_position_ = transform_sprite_frame_bb(RED_POS_BB_IDX).p0;
}

void LaserBeamSwitch::update(const BrainGameTime& t) {
  Switch::update(t);
  if (is_on()) {
    if (!color_effect_->ended()) color_effect_->update(t);
    return;
  }
  if (lightning_anim_->visible) lightning_anim_->update(t);
}

void LaserBeamSwitch::after_update(const BrainGameTime& t) {
  Switch::after_update(t);
  if (is_on()) return;
  f32 elapsed = (f32)t.elapsed_game().total_ms();
  if (beam_collided_) {
    if (electricity_sound_ && !electricity_sound_->is_playing()) electricity_sound_->play(true);
    charge_ += (f32)(elapsed * 100.0f / SWITCH_ACTIVATION_TIME);
    if (charge_ > 100) {
      charge_ = 100;
      light_frame_ = 1;
      light_position_ = transform_sprite_frame_bb(GREEN_POS_BB_IDX).p0;
      lightning_anim_->visible = false;
      switch_on();
      if (electricity_sound_) electricity_sound_->stop();
      if (switch_sound_) switch_sound_->play();
    }
    pointer_angle_ = charge_ * MAX_POINTER_ANGLE / 100.0f;
  } else {
    if (electricity_sound_) electricity_sound_->stop();
    charge_ -= (f32)(elapsed * 100.0f / SWITCH_ACTIVATION_TIME * 3);  // discharges 3 times faster
    if (charge_ < 0) charge_ = 0;
    pointer_angle_ = charge_ * MAX_POINTER_ANGLE / 100.0f;
    lightning_anim_->visible = false;
  }
  beam_collided_ = false;
}

void LaserBeamSwitch::draw(bool shadow) {
  SpriteBatch& sb = Stage::current()->sprite_batch();
  if (sphere_sprite_) {
    if (shadow) sphere_sprite_->draw(sb, bs_receiver_.center + generic_consts::SHADOW_DEPTH, 0, 0, SPRITE_NONE, shadow_color(), 1);
    else sphere_sprite_->draw(sb, bs_receiver_.center, 0, 0, SPRITE_NONE, color_effect_->color(), 1);
  }
  Switch::draw(shadow);
  if (lightning_anim_->visible) lightning_anim_->draw(sb);
  if (lights_sprite_) lights_sprite_->draw(sb, light_position_, light_frame_);
  if (pointer_sprite_) pointer_sprite_->draw(sb, pointer_position_, 0, pointer_angle_);
}

bool LaserBeamSwitch::on_laser_beam_collided(const LaserBeam& beam, Vector2& colliding_point) {
  colliding_point = Vector2();
  if (!is_off()) return false;
  if (!bs_receiver_.intersects_line(beam.beam_origin(), beam.beam_end_point(), colliding_point)) return false;
  if (beam.laser_color != laser_color) return true;  // a beam of another color is blocked but does not charge it
  beam_collided_ = true;
  lightning_anim_->visible = true;
  return true;
}

void LaserBeamSwitch::init_from_record(const Record& r) {
  Switch::init_from_record(r);
  laser_color = parse_laser_color(r.get_string("colorType", laser_color_name(laser_color)), laser_color);
}

}  // namespace snails
