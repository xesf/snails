#include "effects/game_effects.h"

namespace snails {

PopOutEffect::PopOutEffect(Vector2 max_scale, f32 speed, Color color, Vector2 initial_scale)
    : max_scale_(max_scale), speed_(speed), initial_speed_(speed), blend_color_(color), initial_scale_(initial_scale) {
  reset();  // the base constructor's Reset() ran before these fields were set
}

void PopOutEffect::update(const BrainGameTime& t) {
  f32 inc = speed_ * (f32)t.elapsed_game().total_ms() / 1000;
  f32 sx, sy;
  if (increasing_) {
    sx = scale.x + inc;
    sy = scale.y + inc;
    if (sx > max_scale_.x) sx = max_scale_.x;
    if (sy > max_scale_.y) sy = max_scale_.y;
    if (sx == max_scale_.x && sy == max_scale_.y) increasing_ = false;
  } else {
    sx = scale.x - inc;
    sy = scale.y - inc;
    if (sx < 0.0f) sx = 0.0f;
    if (sy < 0.0f) sy = 0.0f;
    if (sx == 0.0f && sy == 0.0f) set_ended(true);
  }
  scale = Vector2(sx, sy);
}

void PopOutEffect::reset() {
  TransformEffect::reset();
  increasing_ = true;
  speed_ = initial_speed_;
  color_vector = blend_color_.to_vector4();
  scale = initial_scale_;
}

BlinkEffect::BlinkEffect(f64 time_visible, f64 time_hidden, Ref<Sample> blink_sound, f64 dur, f64 dec)
    : duration(dur), decay(dec), blink_sound_(blink_sound) {
  visible_time = current_visible_time_ = time_visible;
  hidden_time = current_hidden_time_ = time_hidden;
  min_blink = 10.0f;
  visible_ = true;  // what the base constructor's virtual Reset() left in C#
}

void BlinkEffect::update(const BrainGameTime& t) {
  TransformEffect::update(t);
  f64 game_ms = t.elapsed_game().total_ms();
  elapsed_ += use_real_time ? t.elapsed_real().total_ms() : game_ms;
  if (elapsed_ > current_visible_time_ && visible_) {
    elapsed_ -= current_visible_time_;
    visible_ = false;
  } else if (elapsed_ > current_hidden_time_ && !visible_) {
    elapsed_ -= current_hidden_time_;
    visible_ = !visible_;
    if (blink_sound_) blink_sound_->play();
  }
  if (duration != 0) {
    elapsed_duration_ += game_ms;
    if (elapsed_duration_ > duration) set_ended(true);
  }
  if (decay != 0) {
    current_hidden_time_ -= decay * (game_ms / 1000.0);
    current_visible_time_ -= decay * (game_ms / 1000.0);
    if (current_hidden_time_ < min_blink) current_hidden_time_ = min_blink;
    if (current_hidden_time_ < min_blink) current_visible_time_ = min_blink;  // checks hidden twice, as in the original
    if (duration == 0) set_ended(true);
  }
}

void BlinkEffect::reset() {
  TransformEffect::reset();
  elapsed_ = 0;
  elapsed_duration_ = 0;
  current_visible_time_ = visible_time;
  current_hidden_time_ = visible_time;  // VisibleTime, as in the original
  visible_ = true;
}

}  // namespace snails
