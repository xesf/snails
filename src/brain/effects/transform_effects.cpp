#include "effects/transform_effects.h"

#include <math.h>

#include "game_services.h"

namespace brain {

using math_helper::to_radians;

// --- TransformEffectBase ---------------------------------------------------------------------------

void TransformEffect::set_ended(bool value) {
  if (ended_ == value) return;
  ended_ = value;
  if (ended_ && on_end) on_end(on_end_param);
}

void TransformEffect::internal_update(const BrainGameTime& t) {
  if (expiration_time > 0) {
    elapsed_expiration_time += t.elapsed_game().total_ms();
    if (elapsed_expiration_time >= expiration_time) {
      set_ended(true);
      return;
    }
  }
  update(t);
}

void TransformEffect::reset() {
  set_ended(false);
  position = Vector3();
  rotation = 0;
  virtual_position = Vector3();
  virtual_rotation = 0;
  color_vector = Vector4(1, 1, 1, 1);
  elapsed_expiration_time = 0;
  scale = Vector2(1, 1);
  last_scale = scale;
}

// --- BlinkEffect -----------------------------------------------------------------------------------

BlinkEffect::BlinkEffect(f64 visible, f64 hidden, Hideable* control, Playable* sound, Color color)
    : visible_time_(visible), hidden_time_(hidden), control_(control), blink_sound_(sound) {
  reset();
  color_vector = color.to_vector4();
}

void BlinkEffect::update(const BrainGameTime& t) {
  elapsed_ += t.elapsed_game().total_ms();
  if (elapsed_ > visible_time_ && visible_) {
    elapsed_ -= visible_time_;
    visible_ = false;
    if (control_) control_->set_hidden(true);
  } else if (elapsed_ > hidden_time_ && !visible_) {
    elapsed_ -= hidden_time_;
    visible_ = !visible_;
    if (blink_sound_) blink_sound_->play();
    if (control_) control_->set_hidden(false);
  }
}

void BlinkEffect::reset() {
  TransformEffect::reset();
  elapsed_ = 0;
  visible_ = true;
}

// --- ColorEffect -----------------------------------------------------------------------------------

ColorEffect::ColorEffect(Color start, Color end, f32 speed, bool loop, Color final, f64 expiration)
    : final_color(final), start_(start.to_vector4()), end_(end.to_vector4()), current_(start_), speed_(speed),
      loop_(loop) {
  color_vector = start_;
  expiration_time = expiration;
}

void ColorEffect::set_ended(bool value) {
  TransformEffect::set_ended(value);
  if (value) color_vector = final_color.to_vector4();
}

void ColorEffect::reset() {
  TransformEffect::reset();
  current_ = start_;
}

void ColorEffect::reset(Color start, Color end) {
  TransformEffect::reset();
  set_start_color(start);
  set_end_color(end);
  current_ = start_;
  set_ended(false);
}

void ColorEffect::reverse() {
  Vector4 save = start_;
  start_ = current_;
  end_ = save;
  set_ended(false);
}

void ColorEffect::update(const BrainGameTime& t) {
  f32 msecs = (f32)(use_real_time ? t.elapsed_real().total_ms() : t.elapsed_game().total_ms());
  f32 speed = speed_ * msecs / 10.0f;
  current_.x += (end_.x - start_.x) * speed;
  current_.y += (end_.y - start_.y) * speed;
  current_.z += (end_.z - start_.z) * speed;
  current_.w += (end_.w - start_.w) * speed;
  f32* c[4] = {&current_.x, &current_.y, &current_.z, &current_.w};
  const f32 s[4] = {start_.x, start_.y, start_.z, start_.w}, e[4] = {end_.x, end_.y, end_.z, end_.w};
  for (int i = 0; i < 4; ++i)
    if (e[i] > s[i] && *c[i] > e[i]) *c[i] = e[i];
  for (int i = 0; i < 4; ++i)
    if (e[i] < s[i] && *c[i] < e[i]) *c[i] = e[i];
  if (end_ == current_) {
    if (loop_) {
      Vector4 save = end_;
      end_ = start_;
      start_ = save;
      current_ = start_;
    } else {
      set_ended(true);
    }
  }
  color_vector = current_;
}

// --- FlickEffect -----------------------------------------------------------------------------------

void FlickEffect::update(const BrainGameTime& t) {
  set_position_v2(speed * (f32)t.elapsed_real().total_seconds());
  speed *= fabsf(0.95f - (FRICTION * (f32)t.elapsed_game().total_seconds()));
  if ((fabsf(speed.x) <= 25.0f && fabsf(speed.y) <= 25.0f) || speed == Vector2()) {
    speed = Vector2();
    active = false;
  }
}

void FlickEffect::reset() {
  TransformEffect::reset();
  speed = initial_speed_;
}

void FlickEffect::reset(Vector2 s) {
  TransformEffect::reset();
  speed = initial_speed_ = s;
}

// --- Transform effects -----------------------------------------------------------------------------

void GravityEffect::update(const BrainGameTime& t) {
  t_ += t.elapsed_game().total_ms() / 100;
  f32 y = (f32)((initial_speed_ * t_) - 0.5f * gravity_ * (t_ * t_));
  position = Vector3(0, -(y - prev_), 0);
  prev_ = y;
}

void HooverEffect::update(const BrainGameTime& t) {
  f32 y = sinf(to_radians(angle_)) * power_ * 10.0f;
  current_ = Matrix::rotation_z(to_radians(hoover_angle_)).transform(Vector3(0, y, 0));
  angle_ += 1.0f * (f32)t.elapsed_game().total_ms() * speed_ / power_;
  if (angle_ > 360) angle_ -= 360;
  position = current_ - previous_;
  previous_ = current_;
}

LinearMoveEffect::LinearMoveEffect(f32 speed, f32 angle) : speed_(speed) {
  f32 s = sinf(to_radians(angle)), c = cosf(to_radians(angle));
  direction_ = Vector3(c, -s, 0);
}

void LinearMoveEffect::update(const BrainGameTime& t) {
  f32 speed = speed_ * (f32)t.elapsed_game().milliseconds() / 10;  // TimeSpan.Milliseconds, as in the original
  position = direction_ * speed;
}

void MotionEffect::update(const BrainGameTime& t) {
  t_ += (f32)t.elapsed_game().total_ms() / 120.0f;
  f32 y = (initial_speed.y * t_) + 0.5f * gravity * (t_ * t_);
  f32 x = initial_speed.x * t_;
  position = Vector3(x - prev_.x, y - prev_.y, 0);
  prev_ = Vector2(x, y);
  current_speed = Vector2(initial_speed.x, initial_speed.y + gravity * t_);
}

void MotionEffect::reset(Vector2 initial) {
  TransformEffect::reset();
  initial_speed = initial;
  t_ = 0;
  prev_ = Vector2();
}

PathFollowEffect::PathFollowEffect(const Array<Vector3>& points, f32 speed, bool) : points_(points), speed_(speed) {
  if (!points_.empty()) current_position_ = previous_position_ = points_[0];
}

PathFollowEffect::PathFollowEffect(Vector2 a, Vector2 b, f32 speed, bool connect)
    : PathFollowEffect(Array<Vector3>(), speed, connect) {
  points_.push(Vector3(a.x, a.y, 0));
  points_.push(Vector3(b.x, b.y, 0));
  current_position_ = previous_position_ = points_[0];
}

void PathFollowEffect::update(const BrainGameTime& t) {
  previous_position_ = current_position_;
  const Vector3& from = points_[(u32)current_];
  const Vector3& to = points_[(u32)current_ + 1];
  if (from == to) {
    set_ended(true);
    return;
  }
  f32 speed = speed_ * (f32)t.elapsed_game().milliseconds() / 10;
  Vector3 path = to - from;
  Vector3 dir = path;
  dir.normalize();
  current_position_ += Vector3(dir.x * speed, dir.y * speed, 0);
  Vector3 travelled = from - current_position_;
  if (travelled.length() - path.length() > 0) {
    set_ended(true);
    current_position_ = to;
  }
  position = current_position_ - previous_position_;
}

void RotationEffect::update(const BrainGameTime& t) {
  f32 rot = speed * (f32)t.elapsed_game().milliseconds() / 100;
  rotation = rot;
  rotation_sum += rot;
}

void ScaleEffect::reset(Vector2 initial, f32 speed, Vector2 final_scale, bool loop, f32 decay, f32 threshold) {
  initial_ = initial;
  speed_ = speed;
  final_ = final_scale;
  loop_ = loop;
  decay_ = decay;
  decay_threshold_ = threshold;
  min_x_ = initial_.x;
  max_x_ = final_.x;
  if (min_x_ > max_x_) { min_x_ = final_.x; max_x_ = initial_.x; }
  min_y_ = initial_.y;
  max_y_ = final_.y;
  if (min_y_ > max_y_) { min_y_ = final_.y; max_y_ = initial_.y; }
  reset();
}

void ScaleEffect::reset() {
  TransformEffect::reset();
  dir_x_ = initial_.x > final_.x ? -1.0f : 1.0f;
  dir_y_ = initial_.y > final_.y ? -1.0f : 1.0f;
  scale = initial_;
}

void ScaleEffect::update(const BrainGameTime& t) {
  f32 inc = speed_ * (f32)t.elapsed_game().total_ms() / 1000;
  f32 sx = scale.x + inc * dir_x_, sy = scale.y + inc * dir_y_;
  if (decay_ > 0) {
    bool decaying = dir_x_ > 0 ? (scale.x > decay_threshold_ || scale.y > decay_threshold_)
                               : (scale.x < decay_threshold_ || scale.y < decay_threshold_);
    if (decaying) speed_ *= fabsf(0.95f - (decay_ * (f32)t.elapsed_game().total_seconds()));
    if (fabsf(speed_) <= 0.05f) {
      sx = dir_x_ > 0 ? max_x_ : min_x_;
      sy = dir_y_ > 0 ? max_y_ : min_y_;
    }
  }
  if (sx > max_x_) { sx = max_x_; if (loop_) dir_x_ = -1.0f; }
  if (sx < min_x_) { sx = min_x_; if (loop_) dir_x_ = 1.0f; }
  if (sy > max_y_) { sy = max_y_; if (loop_) dir_y_ = -1.0f; }
  if (sy < min_x_) { sy = min_x_; if (loop_) dir_y_ = 1.0f; }  // As in the original: compares y with min x
  scale = Vector2(sx, sy);
  if (sx == final_.x && sy == final_.y && !loop_) set_ended(true);
}

void ShakeEffect::update(const BrainGameTime& t) {
  if (current_time_ <= 0) {
    set_ended(true);
    active = false;
    return;
  }
  i32 strength = current_time_ * strength_ / time_;
  DotNetRandom& rand = services().rand;
  i32 sx = strength - rand.next(strength * 2);
  i32 sy = strength - rand.next(strength * 2);
  current_time_ -= t.elapsed_game().milliseconds();
  virtual_position = Vector3((f32)sx - previous_.x, (f32)sy - previous_.y, 0);
  previous_ = Vector2((f32)sx, (f32)sy);
}

void ShakeEffect::reset(i32 time, i32 strength) {
  TransformEffect::reset();
  time_ = time;
  strength_ = strength;
  current_time_ = time;
}

SquashEffect::SquashEffect(f32 limit, f32 speed, f32 decay, Color color, Vector2 target)
    : target_scale(target), initial_limit_(limit), limit_(limit), decay_(decay), speed_(speed) {
  set_blend_color(color);
  reset();
}

void SquashEffect::update(const BrainGameTime& t) {
  f32 delta = ((f32)t.elapsed_game().total_ms() * speed_ / 1000) * direction_;
  f32 x = scale.x + delta, y = scale.y - delta;
  if (x < limit_) {
    direction_ *= -1.0f;
    limit_ += decay_;
    x = limit_;
    y = (target_scale.y - limit_) + target_scale.y;
  } else if (y < limit_) {
    direction_ *= -1.0f;
    limit_ += decay_;
    y = limit_;
    x = (target_scale.x - limit_) + target_scale.x;
  }
  scale = Vector2(x, y);
  if (limit_ >= target_scale.x) {
    set_ended(true);
    scale = target_scale;
  }
}

void SquashEffect::reset() {
  TransformEffect::reset();
  limit_ = initial_limit_;
  direction_ = -1.0f;
  color_vector = blend_color_.to_vector4();
  scale = target_scale;
}

// --- TransformBlender ------------------------------------------------------------------------------

void TransformBlender::add(Ref<TransformEffect> effect, i32 id) {
  Entry& e = effects_.push();
  e.id = id;
  e.effect = move(effect);
}

void TransformBlender::disable_all() {
  for (Entry& e : effects_) e.effect->active = false;
  position_ = Vector3();
  rotation = 0;
  color_ = Vector4(1, 1, 1, 1);
}

void TransformBlender::clear() {
  for (Entry& e : effects_) e.deleted = true;
  position_ = Vector3();
  rotation = 0;
  color_ = Vector4(1, 1, 1, 1);
}

void TransformBlender::delete_effect(Entry& e) {
  e.deleted = true;
  e.effect->set_ended(true);
}

void TransformBlender::delete_effects(EffectType type) {
  for (Entry& e : effects_)
    if (e.effect->type() == type) delete_effect(e);
}

void TransformBlender::delete_effects(i32 id) {
  for (Entry& e : effects_)
    if (e.id == id) delete_effect(e);
}

void TransformBlender::delete_effects_except(i32 id) {
  for (Entry& e : effects_)
    if (e.id != id) delete_effect(e);
}

void TransformBlender::delete_all_effects() {
  for (Entry& e : effects_) delete_effect(e);
}

void TransformBlender::update(const BrainGameTime& t) {
  position_ = Vector3();
  rotation = 0;
  color_ = Vector4(1, 1, 1, 1);
  scale = Vector2();
  virtual_position = Vector3();
  virtual_rotation = 0;
  if (effects_.empty() || !active) return;
  // Effects may add effects to this blender from OnEnd; index-based like the original.
  for (u32 i = 0; i < effects_.size(); ++i) {
    Ref<TransformEffect> fx = effects_[i].effect;  // keep it alive through callbacks
    if (effects_[i].deleted || !fx->active) continue;
    fx->last_scale = fx->scale;
    fx->internal_update(t);
    position_ += fx->position;
    rotation += fx->rotation;
    color_ *= fx->color_vector;
    scale += fx->scale - fx->last_scale;
    virtual_position += fx->virtual_position;
    virtual_rotation += fx->virtual_rotation;
    if (fx->ended() && fx->auto_delete_on_end) effects_[i].deleted = true;
  }
  // RemoveDeletedEffects
  u32 w = 0;
  for (u32 r = 0; r < effects_.size(); ++r)
    if (!effects_[r].deleted) {
      if (w != r) effects_[w] = move(effects_[r]);
      ++w;
    }
  effects_.resize(w);
}

bool TransformBlender::with_active_effects() const {
  for (const Entry& e : effects_)
    if (!e.deleted && e.effect->active && !e.effect->ended()) return true;
  return false;
}

TransformEffect* TransformBlender::find_effect(i32 id) const {
  for (const Entry& e : effects_)
    if (e.id == id && !e.deleted) return e.effect.get();
  return nullptr;
}

// --- ExplosionEffect -------------------------------------------------------------------------------

ExplosionEffect::ExplosionEffect(f32 x, f32 y, const Sprite* frag, f32 layer_depth, f32 gravity)
    : min_speed(services().settings.explosion_min_velocity), max_speed(services().settings.explosion_max_velocity),
      x0_(x), y0_(y), layer_depth_(layer_depth), frag_sprite_(frag) {
  num_particles = services().settings.explosion_particles;
  compute_particles(gravity);
}

void ExplosionEffect::compute_particles(f32 gravity) {
  DotNetRandom& rand = services().rand;
  particles_.clear();
  for (i32 p = 0; p < num_particles; ++p) {
    Particle& e = particles_.push();
    e.sprite = frag_sprite_;
    e.frame = rand.next(0, (i32)frag_sprite_->frame_count() - 1);
    f32 speed = (f32)rand.next((i32)min_speed * 100, (i32)max_speed * 100) / 100.0f;
    f32 angle = (f32)rand.next(min_angle, max_angle);
    Vector2 dir(cosf(to_radians(angle)), -sinf(to_radians(angle)));
    e.blender.add(make_ref<MotionEffect>(gravity, dir * speed));
    e.blender.add(make_ref<RotationEffect>((f32)rand.next(-15, 15)));
    e.position = Vector2(x0_, y0_);
  }
}

void ExplosionEffect::update(const BrainGameTime& t) {
  if (explosion_time_ <= 0) {
    ended = true;
    return;
  }
  for (Particle& p : particles_) {
    p.blender.update(t);
    p.position += p.blender.position_v2();
    p.rotation += p.blender.rotation;
  }
  t_ += (f32)t.elapsed_game().milliseconds() / 1000.0f;
  explosion_time_ -= t.elapsed_game().milliseconds();
}

void ExplosionEffect::draw(SpriteBatch& sb) {
  if (ended) return;
  for (Particle& p : particles_) p.sprite->draw(sb, p.position, p.frame, p.rotation, SPRITE_NONE, color, 1);
}

}  // namespace brain
