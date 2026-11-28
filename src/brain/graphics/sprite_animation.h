#pragma once
// Port of BrainEngine.Graphics.SpriteAnimation, SpriteAnimationQueue and SpriteAnimationQueueItem.

#include "effects/transform_effects.h"

namespace brain {

class SpriteAnimation : public RefCounted {
 public:
  Event<> on_last_frame;
  u8 sprite_effect = SPRITE_NONE;
  const Sprite* sprite;
  i32 current_frame = 0;
  i32 elapsed_frame_time = 0;  // integer ms, as in the original
  Ref<ColorEffect> fade_effect;
  bool visible = false;
  Vector2 position;
  bool autohide = false;
  TransformBlender effects_blender;
  Color blend_color = Color::white();
  Vector2 scale{1, 1};
  i32 pause_at_end_ms = 0;

  explicit SpriteAnimation(const Sprite* s) : sprite(s) {}
  ~SpriteAnimation() override;
  Ref<SpriteAnimation> clone() const;

  f64 total_play_time() const { return sprite->total_time; }
  i32 frame_count() const { return sprite ? (i32)sprite->frame_count() : 0; }
  i32 height() const { return sprite->frames[0].rect.height; }

  void set_sprite(const Sprite* s) { sprite = s; reset(); }
  void reset() { current_frame = 0; paused_ = false; }
  void update(const BrainGameTime& t, bool use_real_time = false);

  void draw(SpriteBatch& sb) const { draw(sb, position); }
  void draw(SpriteBatch& sb, Vector2 pos) const { draw(sb, pos, 0.0f, sprite_effect, blend_color); }
  void draw(SpriteBatch& sb, Vector2 pos, f32 rotation, u8 effect, Color color) const;
  void draw(SpriteBatch& sb, Vector2 pos, Color color) const { draw(sb, pos, 0.0f, sprite_effect, color); }
  void draw_scaled(SpriteBatch& sb, Vector2 pos, f32 rotation, Color color, Vector2 scale) const;
  void draw(SpriteBatch& sb, const Rectangle& dest, Color color) const;

  void increment_frame();
  void decrement_frame();
  void pause_play() { paused_ = true; }
  void resume_play() { paused_ = false; }
  void fade_in(f32 speed);
  void fade_out(f32 speed);
  void randomize_frame();

 private:
  i32 current_frame_time() const;
  void create_fade_effect(f32 speed);
  void on_fade_end(void* param);
  bool paused_ = false;
};

class SpriteAnimationQueueItem : public RefCounted {
 public:
  Delegate<void()> last_frame_callback;
  Ref<SpriteAnimation> animation;
  Vector2 position;
  bool wait;
  bool ended = false;
  bool draw_first_frame;
  bool is_active = false;
  Playable* sound = nullptr;  // the Sample to play when the item starts

  SpriteAnimationQueueItem(Ref<SpriteAnimation> anim, Vector2 pos, bool draw_first_frame, bool wait,
                           Delegate<void()> last_frame = Delegate<void()>());
  ~SpriteAnimationQueueItem() override;
  void update(const BrainGameTime& t) { animation->update(t); }
  void draw(SpriteBatch& sb, Vector2 pos, Color blend) const { animation->draw(sb, pos + position, blend); }

 private:
  void on_animation_last_frame();
};

class SpriteAnimationQueue {
 public:
  Event<> on_animation_ended;
  SpriteAnimationQueue(bool loop, bool active) : loop_(loop) { (void)active; }  // active is ignored, as in the original

  bool active() const { return active_; }
  void add_item(Ref<SpriteAnimationQueueItem> item) { items_.push(item); }
  Ref<SpriteAnimationQueueItem> add_item(Ref<SpriteAnimation> anim, Vector2 pos, bool draw_first_frame, bool wait,
                                         Playable* sound = nullptr, Delegate<void()> last_frame = Delegate<void()>());
  void reset();
  void update(const BrainGameTime& t);
  void draw(SpriteBatch& sb, Vector2 pos, Color blend) const;
  void activate();

 private:
  void activate_next_items();
  bool loop_;
  bool active_ = false;
  i32 current_ = 0;
  Array<Ref<SpriteAnimationQueueItem>> items_;
  Array<Ref<SpriteAnimationQueueItem>> active_items_;
};

}  // namespace brain
