#pragma once
// Port of BrainEngine.Effects: ITransformEffect/TransformEffectBase, the transform effects
// (Blink, Color, Flick, Gravity, Hoover, LinearMove, Motion, PathFollow, Rotation, Scale, Shake,
// Squash), TransformBlender and the particle effects (ParticlesEffect, ExplosionEffect).
// Effects are reference counted: a blender and the code that made them may both hold one.

#include "core/delegate.h"
#include "core/game_time.h"
#include "core/math.h"
#include "core/ref.h"
#include "resources/sprite.h"

namespace brain {

// Stand-ins for UIControl and Sample until those are ported (they will implement these).
struct Hideable {
  virtual void set_hidden(bool hidden) = 0;
  virtual ~Hideable() = default;
};
struct Playable {
  virtual void play() = 0;
  virtual ~Playable() = default;
};

// Replaces the C# GetType() checks of TransformBlender.DeleteEffects(Type).
enum class EffectType : u8 {
  Base, Blink, Color, Flick, Gravity, Hoover, LinearMove, Motion, PathFollow, Rotation, Scale, Shake, Squash,
};

class TransformEffect : public RefCounted {
 public:
  Delegate<void(void*)> on_end;  // OnEnd(param)
  void* on_end_param = nullptr;  // _onEndEventParam
  f64 expiration_time = 0;       // ms, 0 = none
  f64 elapsed_expiration_time = 0;
  bool active = true;
  bool use_real_time = false;
  bool auto_delete_on_end = true;

  Vector3 position;
  Vector3 virtual_position;
  f32 rotation = 0;
  f32 virtual_rotation = 0;
  Vector4 color_vector{1, 1, 1, 1};
  Vector2 scale{1, 1};
  Vector2 last_scale{1, 1};

  TransformEffect() { reset(); }

  virtual EffectType type() const { return EffectType::Base; }
  bool ended() const { return ended_; }
  // Setting Ended to true fires OnEnd (once per change).
  virtual void set_ended(bool value);
  Vector2 position_v2() const { return position.xy(); }
  void set_position_v2(Vector2 v) { position = Vector3(v.x, v.y, 0); }
  Vector2 virtual_position_v2() const { return virtual_position.xy(); }
  Color color() const { return Color::from_vector4(color_vector); }

  virtual void update(const BrainGameTime& t) {}
  virtual void internal_update(const BrainGameTime& t);
  virtual void reset();

 protected:
  bool ended_ = false;
};

class BlinkEffect : public TransformEffect {
 public:
  BlinkEffect(f64 time_visible, f64 time_hidden, Hideable* control = nullptr, Playable* blink_sound = nullptr,
              Color color = Color::white());
  EffectType type() const override { return EffectType::Blink; }
  bool visible() const { return visible_; }
  void update(const BrainGameTime& t) override;
  void reset() override;

 private:
  f64 elapsed_ = 0, visible_time_, hidden_time_;
  Hideable* control_;
  Playable* blink_sound_;
  bool visible_ = true;
};

class ColorEffect : public TransformEffect {
 public:
  Color final_color;
  ColorEffect(Color start, Color end, f32 speed, bool loop) : ColorEffect(start, end, speed, loop, end, 0) {}
  ColorEffect(Color start, Color end, f32 speed, bool loop, Color final_color, f64 expiration = 0);
  EffectType type() const override { return EffectType::Color; }
  void set_ended(bool value) override;
  void update(const BrainGameTime& t) override;
  void reset() override;
  void reset(Color start, Color end);
  void reverse();
  Color start_color() const { return Color::from_vector4(start_); }
  Color end_color() const { return Color::from_vector4(end_); }
  Color current_color() const { return Color::from_vector4(current_); }
  void set_start_color(Color c) { start_ = c.to_vector4(); }
  void set_end_color(Color c) { end_ = c.to_vector4(); }
  void set_current_color(Color c) { current_ = c.to_vector4(); }

 private:
  Vector4 start_, end_, current_;
  f32 speed_;
  bool loop_;
};

class FlickEffect : public TransformEffect {
 public:
  static constexpr f32 FRICTION = 0.99f;
  explicit FlickEffect(Vector2 speed) { reset(speed); }
  EffectType type() const override { return EffectType::Flick; }
  Vector2 speed;
  void update(const BrainGameTime& t) override;
  void reset() override;
  void reset(Vector2 s);

 private:
  Vector2 initial_speed_;
};

class GravityEffect : public TransformEffect {
 public:
  GravityEffect(f32 gravity, f32 initial_speed) : gravity_(gravity), initial_speed_(initial_speed) {}
  EffectType type() const override { return EffectType::Gravity; }
  void update(const BrainGameTime& t) override;

 private:
  f32 gravity_;
  f64 t_ = 0;
  f32 initial_speed_;
  f32 prev_ = 0;
};

class HooverEffect : public TransformEffect {
 public:
  HooverEffect(f32 speed, f32 power, f32 angle) : speed_(speed), power_(power), hoover_angle_(angle) {}
  EffectType type() const override { return EffectType::Hoover; }
  void update(const BrainGameTime& t) override;

 private:
  f32 speed_, power_, angle_ = 0, hoover_angle_;
  Vector3 current_, previous_;
};

class LinearMoveEffect : public TransformEffect {
 public:
  LinearMoveEffect(f32 speed, f32 angle);
  EffectType type() const override { return EffectType::LinearMove; }
  void update(const BrainGameTime& t) override;

 private:
  f32 speed_;
  Vector3 direction_;
};

class MotionEffect : public TransformEffect {
 public:
  MotionEffect(f32 gravity, Vector2 initial_speed) : gravity(gravity) { reset(initial_speed); }
  EffectType type() const override { return EffectType::Motion; }
  f32 gravity;
  Vector2 initial_speed;
  Vector2 current_speed;
  void update(const BrainGameTime& t) override;
  void reset(Vector2 initial);
  using TransformEffect::reset;

 private:
  f32 t_ = 0;
  Vector2 prev_;
};

class PathFollowEffect : public TransformEffect {
 public:
  PathFollowEffect(const Array<Vector3>& points, f32 speed, bool connect_end_points);
  PathFollowEffect(Vector2 start, Vector2 end, f32 speed, bool connect_end_points);
  EffectType type() const override { return EffectType::PathFollow; }
  void update(const BrainGameTime& t) override;

 private:
  Array<Vector3> points_;
  f32 speed_;
  i32 current_ = 0;
  Vector3 current_position_, previous_position_;
};

class RotationEffect : public TransformEffect {
 public:
  explicit RotationEffect(f32 speed) : speed(speed) {}
  EffectType type() const override { return EffectType::Rotation; }
  f32 speed;
  f32 rotation_sum = 0;
  void update(const BrainGameTime& t) override;
};

class ScaleEffect : public TransformEffect {
 public:
  ScaleEffect() : ScaleEffect(Vector2(1, 1), 0.01f, Vector2(2, 2), false) {}
  ScaleEffect(Vector2 initial, f32 speed, Vector2 final_scale, bool loop, f32 decay = 0, f32 decay_threshold = 0) {
    reset(initial, speed, final_scale, loop, decay, decay_threshold);
  }
  EffectType type() const override { return EffectType::Scale; }
  void reset(Vector2 initial, f32 speed, Vector2 final_scale, bool loop, f32 decay, f32 decay_threshold);
  void reset() override;
  void update(const BrainGameTime& t) override;

 private:
  Vector2 initial_, final_;
  f32 speed_ = 0, dir_x_ = 1, dir_y_ = 1, min_x_ = 0, max_x_ = 0, min_y_ = 0, max_y_ = 0, decay_ = 0, decay_threshold_ = 0;
  bool loop_ = false;
};

class ShakeEffect : public TransformEffect {
 public:
  ShakeEffect() = default;
  ShakeEffect(i32 time, i32 strength) { reset(time, strength); }
  EffectType type() const override { return EffectType::Shake; }
  void update(const BrainGameTime& t) override;
  void reset(i32 time, i32 strength);
  using TransformEffect::reset;

 private:
  i32 current_time_ = 0, time_ = 0, strength_ = 0;
  Vector2 previous_;
};

class SquashEffect : public TransformEffect {
 public:
  SquashEffect(f32 limit, f32 speed, f32 decay) : SquashEffect(limit, speed, decay, Color::white(), Vector2(1, 1)) {}
  SquashEffect(f32 limit, f32 speed, f32 decay, Color color, Vector2 target_scale);
  EffectType type() const override { return EffectType::Squash; }
  Vector2 target_scale;
  Color blend_color() const { return blend_color_; }
  void set_blend_color(Color c) { blend_color_ = c; color_vector = c.to_vector4(); }
  void update(const BrainGameTime& t) override;
  void reset() override;

 private:
  f32 initial_limit_, limit_, decay_, speed_, direction_ = -1;
  Color blend_color_;
};

class TransformBlender {
 public:
  bool active = true;
  f32 rotation = 0;
  Vector2 scale;  // _scale: the sum of this update's scale changes
  Vector3 virtual_position;
  f32 virtual_rotation = 0;

  u32 count() const { return effects_.size(); }
  TransformEffect* operator[](u32 i) const { return effects_[i].effect.get(); }
  Vector3 position() const { return position_; }
  Vector2 position_v2() const { return position_.xy(); }
  Vector2 virtual_position_v2() const { return virtual_position.xy(); }
  Color color() const { return Color::from_vector4(color_); }
  void set_color(Color c) { color_ = c.to_vector4(); }

  void add(Ref<TransformEffect> effect, i32 id = 0);
  void disable_all();
  void clear();
  void delete_effects(EffectType type);
  void delete_effects(i32 id);
  void delete_effects_except(i32 id);
  void delete_all_effects();
  void update(const BrainGameTime& t);
  bool with_active_effects() const;
  TransformEffect* find_effect(i32 id) const;
  bool contains(i32 id) const { return find_effect(id) != nullptr; }

 private:
  struct Entry {
    i32 id = 0;
    Ref<TransformEffect> effect;
    bool deleted = false;
  };
  void delete_effect(Entry& e);
  Array<Entry> effects_;
  Vector3 position_;
  Vector4 color_{1, 1, 1, 1};
};

class ParticlesEffect {
 public:
  virtual ~ParticlesEffect() = default;
  i32 num_particles = 0;
  bool ended = false;
  virtual void update(const BrainGameTime& t) {}
  virtual void draw(SpriteBatch& sb) {}
};

class ExplosionEffect : public ParticlesEffect {
 public:
  static constexpr i32 DEFAULT_EXPLOSION_PARTICLES = 6;
  static constexpr f32 DEFAULT_MIN_SPEED = 15, DEFAULT_MAX_SPEED = 20;
  static constexpr i32 EXPLOSION_TIME = 10000;

  ExplosionEffect(f32 x, f32 y, const Sprite* frag_sprite, f32 layer_depth, f32 gravity);
  f32 min_speed, max_speed;
  i32 min_angle = 0, max_angle = 356;
  Color color = Color::white();
  void compute_particles(f32 gravity);
  void update(const BrainGameTime& t) override;
  void draw(SpriteBatch& sb) override;

 private:
  struct Particle {
    Vector2 position;
    const Sprite* sprite = nullptr;
    i32 frame = 0;
    TransformBlender blender;
    f32 rotation = 0;
  };
  f32 x0_, y0_, t_ = 0;
  [[maybe_unused]] f32 layer_depth_;  // passed to SpriteBatch as layerDepth, which Deferred/Immediate ignore
  i32 explosion_time_ = EXPLOSION_TIME;
  const Sprite* frag_sprite_;
  Array<Particle> particles_;
};

}  // namespace brain
