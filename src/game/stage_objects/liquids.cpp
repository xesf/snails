#include "stage_objects/liquids.h"

#include <math.h>
#include <stdlib.h>
#include <strings.h>

#include "consts.h"
#include "game_services.h"
#include "resources/resource_manager.h"
#include "brain_game.h"
#include "stage_objects/snail.h"
#include "stage_objects/stage_prop.h"
#include "stages/stage.h"
#include "stages/stage_data.h"

namespace snails {

static ResourceManager& rm() { return *services().resources; }
static constexpr f32 DEG = 3.14159265358979f / 180.0f;
static constexpr i32 LIQUID_MARGINS = 10;

// --- Liquid ------------------------------------------------------------------------------------------

void Liquid::copy(const StageObject& other) {
  StageObject::copy(other);
  const Liquid& o = static_cast<const Liquid&>(other);
  wave_sprite_res_id_ = o.wave_sprite_res_id_;
  with_splashes_ = o.with_splashes_;
  splash_prop_id_ = o.splash_prop_id_;
  size_ = o.size_;
  set_blend_color(o.blend_color());
  waves_blend_color_ = o.waves_blend_color_;
  liquid_color_string_ = o.liquid_color_string_;
  kill_objects_on_touch_ = o.kill_objects_on_touch_;
  allow_crates_on_top_ = o.allow_crates_on_top_;
}

void Liquid::initialize() {
  StageObject::initialize();
  // The per-theme liquid color was parsed but only used by an empty OnBeforeObjectsDraw handler.
  liquid_splashes_.clear();
  resize();
}

void Liquid::load_content() {
  StageObject::load_content();
  if (wave_sprite_res_id_.empty()) return;
  wave_sprite_ = rm().sprite(wave_sprite_res_id_, CACHE_TEMPORARY);
  if (!wave_sprite_) return;
  wave_anim_ = make_ref<SpriteAnimation>(wave_sprite_);
  wave_anim_->blend_color = waves_blend_color_;
}

void Liquid::resize() {
  i32 offset = with_waves() ? wave_sprite_->frames[0].rect.height : 0;
  f32 h = liquid_level_ * size_in_pixels_.y;
  liquid_aabb_ = BoundingSquare(Vector2(x() - LIQUID_MARGINS, y() + offset + size_in_pixels_.y - h), size_in_pixels_.x + LIQUID_MARGINS * 2,
                                h - offset + LIQUID_MARGINS);
  draw_rectangle_ = liquid_aabb_.to_rect();
  waves_position_ = Vector2(x(), (f32)draw_rectangle_.top() - offset);
  if (with_splashes_)
    for (StageProp* p : liquid_splashes_)
      if (p->is_visible()) p->set_position(Vector2(p->x(), liquid_aabb_.top()));
  if (!allow_crates_on_top_) crate_collision_bb_ = liquid_aabb_;
}

void Liquid::on_collide(QuadtreeContainable& obj, i32) {
  StageObject* o = static_cast<StageObject*>(&obj);
  if (o->ignore_liquid_collisions() || !o->check_collision_with_liquid(this) || o->is_under_liquid()) return;
  if (!kill_objects_on_touch_) {
    o->on_enter_liquid(this);
    if (o->is_falling() && with_splashes_) add_splash_effect(o->position());
  } else if (o->can_die()) {
    kill_object(o);
  }
}

void Liquid::add_splash_effect(Vector2 p) {
  StageProp* splash = nullptr;
  for (StageProp* sp : liquid_splashes_)
    if (!sp->is_visible()) {
      splash = sp;
      break;
    }
  if (!splash) {
    Ref<StageProp> created = StageProp::create(splash_prop_id_);
    splash = created.get();
    liquid_splashes_.push(splash);  // the stage keeps it alive
    Stage::current()->add_object_in_runtime(created);
  }
  splash->set_position(Vector2(p.x, liquid_aabb_.top()));
  splash->show();  // StageProp.Show only plays the sound (see stage_prop.cpp)
}

void Liquid::update(const BrainGameTime& t) {
  StageObject::update(t);
  if (is_empty()) return;
  if (with_waves()) wave_anim_->update(t);
  do_quadtree_collisions(Stage::QUADTREE_SNAIL_LIST_IDX);
  do_quadtree_collisions(Stage::QUADTREE_STAGEOBJ_LIST_IDX);
}

void Liquid::draw(bool) {
  if (!is_visible()) return;
  SpriteBatch& sb = Stage::current()->sprite_batch();
  Color c = blend_color();
  if (with_waves() && !is_empty())
    for (i32 i = 0; i < (i32)size_.x; ++i) {
      wave_anim_->blend_color = c;
      wave_anim_->draw(sb, waves_position_ + Vector2((f32)(i * Stage::current()->board().tile_width()), 0));
    }
  BrainGame::draw_rectangle_filled(sb, draw_rectangle_, c);
}

void Liquid::pump_liquid(f32 q) {
  liquid_level_ += q;
  if (liquid_level_ > LIQUID_LEVEL_FULL) liquid_level_ = LIQUID_LEVEL_FULL;
  if (liquid_level_ < LIQUID_LEVEL_EMPTY) liquid_level_ = LIQUID_LEVEL_EMPTY;
  resize();
}

void Liquid::init_from_record(const Record& r) {
  StageObject::init_from_record(r);
  i32 sx = r.get_int("sizeX", (i32)size_.x), sy = r.get_int("sizeY", (i32)size_.y);
  wave_sprite_res_id_ = r.get_string("waveSpriteResId", wave_sprite_res_id_);
  liquid_level_ = r.get_float("liquidLevel", liquid_level_);
  size_ = Vector2((f32)sx, (f32)sy);
  size_in_pixels_ = Vector2((f32)(sx * Stage::TILE_WIDTH), (f32)(sy * Stage::TILE_HEIGHT));
  splash_prop_id_ = r.get_string("splashPropId", splash_prop_id_);
  with_splashes_ = !splash_prop_id_.empty();
  waves_blend_color_ = r.get_color("wavesBlendColor", waves_blend_color_);
  kill_objects_on_touch_ = r.get_bool("killObjectsOnTouch", kill_objects_on_touch_);
  liquid_color_string_ = r.get_string("liquidColor", liquid_color_string_);
  allow_crates_on_top_ = r.get_bool("allowCrates", allow_crates_on_top_);
}

// --- Water -------------------------------------------------------------------------------------------

void Water::load_content() {
  Liquid::load_content();
  water_sample_ = rm().sample(audio_tags::WATER, CACHE_TEMPORARY, this);
}

void Water::stage_startup_phase_ended() {
  Liquid::stage_startup_phase_ended();
  if (water_sample_) water_sample_->play(true);
}

void Water::stop_samples() {
  if (water_sample_) water_sample_->stop();
  Liquid::stop_samples();
}

// --- Acid --------------------------------------------------------------------------------------------

static constexpr f32 BUBBLES_SPEED = 50, NO_BUBBLES_LEVEL = 0.1f;

void Acid::load_content() {
  Liquid::load_content();
  bubble_sprite_ = rm().sprite("spriteset/acid", "Bubble", CACHE_TEMPORARY);
  pop_sounds_[0] = rm().sample(audio_tags::BUBBLE_POP, CACHE_TEMPORARY, this);
  pop_sounds_[1] = rm().sample(audio_tags::BUBBLE_POP_2, CACHE_TEMPORARY, this);
  pop_sounds_[2] = rm().sample(audio_tags::BUBBLE_POP_3, CACHE_TEMPORARY, this);
}

void Acid::randomize_scale(Bubble& b) { b.scale = (f32)(5 + services().rand.next(5)) / 10.0f; }

void Acid::initialize() {
  Liquid::initialize();
  bubbles_.clear();
  i32 n = (i32)(size_.x * size_.y);  // BUBBLES_PER_TILE = 1
  DotNetRandom& r = services().rand;
  for (i32 i = 0; i < n; ++i) {
    Bubble b;
    b.pop = make_ref<SpriteAnimation>(rm().sprite("spriteset/acid", "BubblePop", CACHE_TEMPORARY));
    b.pop->visible = false;
    b.pop->autohide = true;
    b.position = Vector2((f32)r.next((i32)liquid_aabb_.width()), size_in_pixels_.y - r.next((i32)liquid_aabb_.height())) + position();
    randomize_scale(b);
    bubbles_.push(b);
  }
  refresh_bubble_count();
}

void Acid::update(const BrainGameTime& t) {
  Liquid::update(t);
  if (is_empty()) return;
  refresh_bubble_count();
  if (liquid_level_ < NO_BUBBLES_LEVEL) bubble_count_ = 0;
  for (i32 i = 0; i < bubble_count_; ++i) {
    Bubble& b = bubbles_[(u32)i];
    b.position.y -= BUBBLES_SPEED * (f32)t.elapsed_game().total_ms() / 1000.0f * b.scale;
    if (b.position.y < draw_rectangle_.y) {
      Ref<Sample> s = pop_sounds_[services().rand.next(3)];
      if (s) s->play_volume(b.scale);
      b.pop->position = Vector2(b.position.x, (f32)draw_rectangle_.y);
      b.pop->visible = true;
      b.pop->scale = Vector2(b.scale, b.scale);
      b.position = Vector2((f32)services().rand.next((i32)size_in_pixels_.x), size_in_pixels_.y) + position();
      randomize_scale(b);
    }
    if (b.pop->visible) {
      b.pop->update(t);
      b.pop->position.y = (f32)draw_rectangle_.y;
    }
  }
}

void Acid::draw(bool shadow) {
  Liquid::draw(shadow);
  if (is_empty() || !bubble_sprite_) return;
  SpriteBatch& sb = Stage::current()->sprite_batch();
  for (i32 i = 0; i < bubble_count_; ++i) {
    const Bubble& b = bubbles_[(u32)i];
    bubble_sprite_->draw(sb, b.position, 0, 0, SPRITE_NONE, Color::white(), b.scale);
    if (b.pop->visible) b.pop->draw(sb);
  }
}

// --- LiquidPipe --------------------------------------------------------------------------------------

static i32 parse_links(StrView s) {  // "Up, Right" (a flags enum)
  i32 v = 0;
  u32 start = 0;
  for (u32 i = 0; i <= s.len; ++i)
    if (i == s.len || s[i] == ',') {
      String w(s.sub(start, i - start).trim());
      if (strcasecmp(w.c_str(), "Up") == 0) v |= LiquidPipe::Up;
      else if (strcasecmp(w.c_str(), "Down") == 0) v |= LiquidPipe::Down;
      else if (strcasecmp(w.c_str(), "Left") == 0) v |= LiquidPipe::Left;
      else if (strcasecmp(w.c_str(), "Right") == 0) v |= LiquidPipe::Right;
      start = i + 1;
    }
  return v;
}

void LiquidPipe::copy(const StageObject& other) {
  StageObject::copy(other);
  const LiquidPipe& p = static_cast<const LiquidPipe&>(other);
  pipe_parts_ = p.pipe_parts_;
  pump_attachment = p.pump_attachment;
  terminator = p.terminator;
}

void LiquidPipe::initialize() {
  StageObject::initialize();
  build_pipe();
}

const LiquidPipe::PipePart* LiquidPipe::part_by_link(i32 prev, i32 next) const {
  const PipePart* found = nullptr;
  for (const PipePart& p : pipe_parts_)
    if (p.links == (prev | next)) {
      found = &p;
      if (p.pump_attachment == pump_attachment && p.pump_attachment != None && prev == None) break;
      if (p.terminator == terminator && p.terminator != None && next == None) break;
    }
  return found;
}

void LiquidPipe::build_pipe() {
  sprites_.clear();
  if (pipe_string.empty() || !sprite()) return;
  struct Section {
    i32 dir, quantity;
  };
  Array<Section> sections;
  StrView s = pipe_string;
  u32 start = 0;
  for (u32 i = 0; i <= s.len; ++i)
    if (i == s.len || s[i] == ';') {
      StrView w = s.sub(start, i - start);
      if (w.len) {
        char d = w[0] & ~0x20;
        i32 dir = d == 'R' ? Right : d == 'L' ? Left : d == 'U' ? Up : d == 'D' ? Down : None;
        sections.push(Section{dir, atoi(String(w.sub(1)).c_str())});
      }
      start = i + 1;
    }
  Vector2 p = position();
  i32 prev = None;
  for (u32 i = 0; i < sections.size(); ++i)
    for (i32 j = 0; j < sections[i].quantity; ++j) {
      i32 next = sections[i].dir;
      if (j + 1 == sections[i].quantity) next = i + 1 < sections.size() ? sections[i + 1].dir : None;
      const PipePart* part = part_by_link(prev, next);
      if (!part) return;  // the original threw (DEBUG) or crashed
      sprites_.push(PartSprite{p, part->frame});
      const Rectangle& rc = sprite()->frames[(u32)part->frame].rect;
      switch (next) {
        case Right: p.x += rc.width; prev = Left; break;
        case Left: p.x -= rc.width; prev = Right; break;
        case Down: p.y += rc.height; prev = Up; break;
        case Up: p.y -= rc.height; prev = Down; break;
        default: break;
      }
    }
}

void LiquidPipe::draw(bool shadow) {
  SpriteBatch& sb = Stage::current()->sprite_batch();
  for (const PartSprite& ps : sprites_) {
    if (!shadow) sprite()->draw(sb, ps.position, ps.frame, 0, SPRITE_NONE, blend_color());
    else sprite()->draw(sb, ps.position + generic_consts::SHADOW_DEPTH, ps.frame, 0, SPRITE_NONE, shadow_color());
  }
}

void LiquidPipe::init_from_record(const Record& r) {
  StageObject::init_from_record(r);
  pipe_string = r.get_string("pipeString", pipe_string);
  terminator = parse_links(r.get_string("terminator", "None"));
  pump_attachment = parse_links(r.get_string("pumpAttachment", "None"));
  Array<const Record*> parts;
  r.select("PipePart", parts);
  if (parts.empty()) return;
  pipe_parts_.clear();
  for (const Record* pr : parts)
    pipe_parts_.push(PipePart{parse_links(pr->get_string("links")), pr->get_int("frame"), parse_links(pr->get_string("pumpAttachment", "None")),
                              parse_links(pr->get_string("terminator", "None"))});
}

// --- LiquidPump --------------------------------------------------------------------------------------

void LiquidPump::load_content() {
  StageObject::load_content();
  wheel1_ = rm().sprite("spriteset/liquid-pump", "Wheel1", CACHE_TEMPORARY);
  wheel2_ = rm().sprite("spriteset/liquid-pump", "Wheel2", CACHE_TEMPORARY);
  chain_anim_ = make_ref<SpriteAnimation>(rm().sprite("spriteset/liquid-pump", "Chain", CACHE_TEMPORARY));
  engine_sound_ = rm().sample(audio_tags::WATER_PUMP_ENGINE, CACHE_TEMPORARY, this);
}

void LiquidPump::initialize() {
  StageObject::initialize();
  wheel1_pos_ = transform_sprite_frame_bb(0).to_bounding_square().center();
  wheel2_pos_ = transform_sprite_frame_bb(1).to_bounding_square().center();
  chain_anim_->position = wheel1_pos_;
  wheel_rotation_ = 0;
  working_ = false;
}

void LiquidPump::update(const BrainGameTime& t) {
  StageObject::update(t);
  if (!working_) return;
  f32 ms = (f32)t.elapsed_game().total_ms();
  chain_anim_->update(t);
  wheel_rotation_ += 150.0f * ms / 1000.0f;
  bool done = true;
  for (StageObject* o : linked_objects) {
    Liquid* l = o->as_liquid();
    if (!l) continue;
    if (pump_type == PumpType::PumpIn) {
      if (!l->is_full()) {
        l->pump_liquid(pump_speed * ms / 1000.0f);
        done = false;
      }
    } else if (!l->is_empty()) {
      l->pump_liquid(-pump_speed * 0.03f * ms / 1000.0f);
      done = false;
    }
  }
  if (done) stop_pump();
}

void LiquidPump::draw(bool shadow) {
  StageObject::draw(shadow);
  SpriteBatch& sb = Stage::current()->sprite_batch();
  chain_anim_->draw(sb);
  if (wheel1_) wheel1_->draw(sb, wheel1_pos_, 0, wheel_rotation_);
  if (wheel2_) wheel2_->draw(sb, wheel2_pos_, 0, wheel_rotation_);
}

void LiquidPump::stop_pump() {
  working_ = false;
  if (engine_sound_) engine_sound_->stop();
}

void LiquidPump::switch_on() {
  working_ = true;
  if (engine_sound_) engine_sound_->play(true);
}

void LiquidPump::init_from_record(const Record& r) {
  StageObject::init_from_record(r);
  String t = r.get_string("pumpType", pump_type == PumpType::PumpIn ? "PumpIn" : "PumpOut");
  pump_type = strcasecmp(t.c_str(), "PumpOut") == 0 ? PumpType::PumpOut : PumpType::PumpIn;
  pump_speed = r.get_float("pumpSpeed", pump_speed);
}

// --- LiquidTap ---------------------------------------------------------------------------------------

static constexpr f32 TAP_ROTATION_SPEED = 0.1f;
static constexpr f64 TAP_PUMPING_TIME = 1000;

void LiquidTap::copy(const StageObject& other) {
  Switch::copy(other);
  const LiquidTap& o = static_cast<const LiquidTap&>(other);
  open_direction = o.open_direction;
  sign_to_show = o.sign_to_show;
  pump_speed = o.pump_speed;
}

void LiquidTap::load_content() {
  Switch::load_content();
  handle_sprite_ = rm().sprite("spriteset/water", "TapHandle", CACHE_TEMPORARY);
  sign_in_ = rm().sprite("spriteset/water", "TapSignPumpIn", CACHE_TEMPORARY);
  sign_out_ = rm().sprite("spriteset/water", "TapSignPumpOut", CACHE_TEMPORARY);
  tap_sound_ = rm().sample(audio_tags::WATER_TAP, CACHE_TEMPORARY, this);
}

void LiquidTap::initialize() {
  Switch::initialize();
  handle_position_ = transform_sprite_frame_bb(1).to_bounding_square().center();
  sign_ = sign_to_show == Sign::PumpIn ? sign_in_ : sign_out_;
  sign_position_ = transform_sprite_frame_bb(2).to_bounding_square().center();
  if (open_direction == OpenDirection::CounterClockwise) sign_effect_ = SPRITE_FLIP_H;
}

void LiquidTap::update(const BrainGameTime& t) {
  Switch::update(t);
  if (!pumping_) {
    do_quadtree_collisions(Stage::QUADTREE_SNAIL_LIST_IDX);
    return;
  }
  f64 dt = t.elapsed_game().total_ms();
  if (elapsed_ + dt > TAP_PUMPING_TIME) {
    dt = TAP_PUMPING_TIME - elapsed_;  // the remaining time
    elapsed_ = 0;
    pumping_ = false;
    if (tap_sound_) tap_sound_->stop();
  } else {
    elapsed_ += dt;
  }
  if (dt <= 0) return;
  tap_rotation_ += TAP_ROTATION_SPEED * (f32)dt * direction_ * (open_direction == OpenDirection::CounterClockwise ? -1 : 1);
  for (StageObject* o : linked_objects)
    if (Liquid* l = o->as_liquid()) l->pump_liquid(pump_speed * 0.03f * (f32)dt / 1000.0f * direction_);
}

void LiquidTap::draw(bool shadow) {
  SpriteBatch& sb = Stage::current()->sprite_batch();
  if (sign_) {
    if (!shadow) sign_->draw(sb, sign_position_, 0, 0, sign_effect_);
    else sign_->draw(sb, sign_position_ + generic_consts::SHADOW_DEPTH, 0, 0, sign_effect_, shadow_color(), 1);
  }
  Switch::draw(shadow);
  if (handle_sprite_) {
    handle_sprite_->draw(sb, handle_position_ + Vector2(3, 3), 0, tap_rotation_, SPRITE_NONE, shadow_color(), 1);
    handle_sprite_->draw(sb, handle_position_, 0, tap_rotation_);
  }
}

void LiquidTap::on_snail_collided(Snail* snail) {
  if (pumping_ || !snail->collided_with_liquid_tap(snail_collision_bb_)) return;
  pumping_ = true;
  elapsed_ = 0;
  direction_ = snail->direction == WalkDirection::Clockwise ? -1 : 1;
  if (open_direction == OpenDirection::CounterClockwise) direction_ *= -1;
  bool nothing = true;
  for (StageObject* o : linked_objects)
    if (Liquid* l = o->as_liquid()) {
      if (direction_ == 1 ? !l->is_full() : !l->is_empty()) nothing = false;
    }
  if (nothing) {
    pumping_ = false;  // nothing to pump
    return;
  }
  if (tap_sound_) tap_sound_->play();
}

void LiquidTap::init_from_record(const Record& r) {
  Switch::init_from_record(r);
  pump_speed = r.get_float("pumpSpeed", 0);  // LiquidSwitch: no default once read, as in the original
  open_direction = strcasecmp(r.get_string("openDirection", "Clockwise").c_str(), "CounterClockwise") == 0
                       ? OpenDirection::CounterClockwise
                       : OpenDirection::Clockwise;
  sign_to_show = strcasecmp(r.get_string("signToShow", "PumpIn").c_str(), "PumpOut") == 0 ? Sign::PumpOut : Sign::PumpIn;
}

// --- FloatingEffect ----------------------------------------------------------------------------------

FloatingEffect::FloatingEffect(f32 speed, Vector2 obj_pos, Liquid* liquid, bool has_hoover, i32 hoover_value)
    : speed_(speed), aux_object_position_(obj_pos), liquid_(liquid), has_hoover_(has_hoover), hoover_value_(hoover_value) {
  DotNetRandom& r = services().rand;
  amplitude = r.next(1, 3);
  interval = r.next(1, 3);
  signal = r.next(1, 2);  // always 1: Next(1, 2) never returns 2, as in the original
  if (signal == 2) signal = -1;
  angle = (f32)r.next(0, 360);
}

Rectangle FloatingEffect::float_area() const {
  Rectangle rc = liquid_->quadtree_collision_bb().to_rect();
  if (has_hoover_) {
    rc.y += hoover_value_;
    rc.height -= hoover_value_;
  }
  return rc;
}

void FloatingEffect::update(const BrainGameTime& t) {
  TransformEffect::update(t);
  f32 ms = (f32)t.elapsed_game().total_ms();
  f32 x = signal * amplitude * sinf(interval * angle * DEG);
  angle += ms * speed_;
  if (angle > 360) angle = 1;
  f32 nx = position.x + x * ms * speed_;
  f32 ny = position.y - ms * speed_;
  position = Vector3(nx * speed_, ny * speed_, 0);  // `direction * _speed`, as in the original
  aux_object_position_ = aux_object_position_ + position_v2();
  Vector2 tmp = aux_object_position_ + position_v2();
  if (liquid_ && !float_area().contains((i32)tmp.x, (i32)tmp.y)) set_ended(true);
}

// --- WaterBubble -------------------------------------------------------------------------------------

void WaterBubble::load_content() {
  MovingObject::load_content();
  bubble_out_sprite_ = rm().sprite(resource_id, "BubblePickUp", CACHE_TEMPORARY);
}

void WaterBubble::float_to_surface(Liquid* water, f32 speed) {
  status_ = Status::Floating;
  float_effect_ = make_ref<FloatingEffect>(speed, position(), water);
  float_effect_->amplitude = 2;
  float_effect_->interval = 4;
  effects_blender.add(float_effect_);
}

void WaterBubble::on_last_frame() {
  MovingObject::on_last_frame();
  if (status_ == Status::BubbleOut) fade_out(5.0f);
}

void WaterBubble::update(const BrainGameTime& t) {
  MovingObject::update(t);
  if (status_ == Status::Floating && float_effect_->ended()) {
    status_ = Status::BubbleOut;
    set_sprite(bubble_out_sprite_);
    current_frame = 0;
  }
}

// --- SnailShell --------------------------------------------------------------------------------------

static constexpr i32 HOOVER_UNDWATER = 5;
static constexpr f32 ROTATION_LIMIT = 180;

void SnailShell::load_content() {
  MovingObject::load_content();
  shell_sprite_ = sprite();
  hidding_in_shell_sprite_ = rm().sprite("spriteset/anim-snails", Snail::SPRITE_SNAIL_HIDDING_IN_SHELL, CACHE_TEMPORARY);
}

void SnailShell::float_death(StageObject* liquid_obj, f32 speed, bool with_hide_animation) {
  Liquid* liquid = liquid_obj ? liquid_obj->as_liquid() : nullptr;
  in_liquid_ref_ = liquid_obj;
  float_effect_ = make_ref<FloatingEffect>(speed, position(), liquid, true, HOOVER_UNDWATER);
  float_effect_->amplitude = 1;
  float_effect_->interval = 2;
  float_effect_->active = false;
  effects_blender.add(float_effect_);
  i32 dir = rotation() != 0 && rotation() - ROTATION_LIMIT > 0 ? -1 : 1;
  rotation_effect_ = make_ref<RotationEffect>(6.0f * dir);
  effects_blender.add(rotation_effect_, TRANSF_EFFECT_ROTATION);
  rotation_effect_->active = false;
  if (with_hide_animation) {
    status_ = Status::Hidding;
    set_sprite(hidding_in_shell_sprite_);
    current_frame = 0;
  } else {
    set_floating_shell_status();
  }
  if (!liquid) kill_with_projection();
}

void SnailShell::set_floating_shell_status() {
  status_ = Status::Floating;
  set_sprite(shell_sprite_);
  current_frame = 0;
  float_effect_->active = true;
  rotation_effect_->active = true;
}

void SnailShell::on_last_frame() {
  MovingObject::on_last_frame();
  if (status_ == Status::Hidding) set_floating_shell_status();
}

void SnailShell::update(const BrainGameTime& t) {
  Liquid* liquid = in_liquid_ref_ ? in_liquid_ref_->as_liquid() : nullptr;
  if (!liquid) {
    MovingObject::update(t);
    return;
  }
  if (liquid->liquid_level() == Liquid::LIQUID_LEVEL_EMPTY) {
    effects_blender.delete_effects(TRANSF_EFFECT_ROTATION);
    effects_blender.delete_effects(TRANSF_EFFECT_HOOVER);
  }
  MovingObject::update(t);
  if (status_ == Status::Hidding) return;
  f32 top = liquid->quadtree_collision_bb().top();
  if ((status_ == Status::Floating && float_effect_->ended()) ||
      (!effects_blender.contains(TRANSF_EFFECT_HOOVER) && liquid->liquid_level() != Liquid::LIQUID_LEVEL_EMPTY)) {
    status_ = Status::Hoovering;
    effects_blender.add(make_ref<HooverEffect>(0.06f, 0.3f, 0.0f), TRANSF_EFFECT_HOOVER);
    previous_position_y_ = top;
  }
  if ((rotation_effect_->speed < 0 && rotation() < ROTATION_LIMIT) || (rotation_effect_->speed > 0 && rotation() > ROTATION_LIMIT)) {
    rotation_effect_->set_ended(true);
    set_rotation(ROTATION_LIMIT);
    effects_blender.delete_effects(TRANSF_EFFECT_ROTATION);
  }
  if (status_ == Status::Hoovering && previous_position_y_ != top) set_y(y() + top - previous_position_y_);
  previous_position_y_ = top;
}

}  // namespace snails
