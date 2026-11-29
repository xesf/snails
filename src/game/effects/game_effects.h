#pragma once
// Port of SnailsEngine/Effects: PopOutEffect and BlinkEffect (the game's own; BrainEngine has another
// BlinkEffect that hides a control). The others come with the gameplay port.

#include "audio/audio_managers.h"
#include "effects/transform_effects.h"

namespace snails {

using namespace brain;

class PopOutEffect : public TransformEffect {
 public:
  PopOutEffect(Vector2 max_scale, f32 speed) : PopOutEffect(max_scale, speed, Color::white(), Vector2(1, 1)) {}
  PopOutEffect(Vector2 max_scale, f32 speed, Color color, Vector2 initial_scale);
  void update(const BrainGameTime& t) override;
  void reset() override;

 private:
  bool increasing_ = true;
  Vector2 max_scale_;
  f32 speed_ = 0, initial_speed_ = 0;
  Color blend_color_;
  Vector2 initial_scale_;
};

class BlinkEffect : public TransformEffect {
 public:
  f64 duration = 0, decay = 0, visible_time = 0, hidden_time = 0;
  f32 min_blink = 10;

  BlinkEffect(f64 time_visible, f64 time_hidden) : BlinkEffect(time_visible, time_hidden, Ref<Sample>(), 0, 0) {}
  BlinkEffect(f64 time_visible, f64 time_hidden, Ref<Sample> blink_sound, f64 duration, f64 decay);
  bool visible() const { return visible_; }
  void update(const BrainGameTime& t) override;
  void reset() override;

 private:
  f64 elapsed_ = 0, current_visible_time_ = 0, current_hidden_time_ = 0, elapsed_duration_ = 0;
  Ref<Sample> blink_sound_;
  bool visible_ = false;
};

class LiquidGravityEffect : public TransformEffect {
 public:
  explicit LiquidGravityEffect(f32 gravity) : gravity_(gravity) {}
  void update(const BrainGameTime& t) override {
    TransformEffect::update(t);
    position = Vector3(0.0f, (f32)t.elapsed_game().total_ms() / 100.0f * gravity_, 0.0f);
  }

 private:
  f32 gravity_;
};

}  // namespace snails
