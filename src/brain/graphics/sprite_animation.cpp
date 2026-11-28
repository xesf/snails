#include "graphics/sprite_animation.h"

#include "game_services.h"

namespace brain {

SpriteAnimation::~SpriteAnimation() {
  if (fade_effect) fade_effect->on_end = Delegate<void(void*)>();  // the blender may outlive this object
}

Ref<SpriteAnimation> SpriteAnimation::clone() const {
  Ref<SpriteAnimation> a = make_ref<SpriteAnimation>(sprite);
  a->visible = visible;
  a->position = position;
  a->autohide = autohide;
  a->blend_color = blend_color;
  a->paused_ = paused_;
  a->scale = scale;
  return a;
}

i32 SpriteAnimation::current_frame_time() const {
  const Frame& f = sprite->frames[(u32)current_frame];
  if (f.play_time == 0) return sprite->fps == 0 ? 0 : 1000 / sprite->fps;
  return f.play_time;
}

void SpriteAnimation::update(const BrainGameTime& t, bool use_real_time) {
  if (paused_) return;
  if (effects_blender.count() > 0) {
    effects_blender.update(t);
    position += effects_blender.position_v2();
    blend_color = effects_blender.color();
  }
  if (sprite->frame_count() >= 1) {
    elapsed_frame_time += use_real_time ? t.elapsed_real().milliseconds() : t.elapsed_game().milliseconds();
    i32 frame_time = current_frame_time();
    do {
      if (elapsed_frame_time > frame_time) {
        current_frame++;
        if (current_frame >= (i32)sprite->frame_count()) {
          current_frame = 0;
          on_last_frame();
          visible = !autohide;
        }
        elapsed_frame_time -= frame_time;
        frame_time = current_frame_time();
      }
    } while (elapsed_frame_time > frame_time && frame_time != 0);
  }
}

void SpriteAnimation::draw(SpriteBatch& sb, Vector2 pos, f32 rotation, u8 effect, Color color) const {
  sprite->draw_no_round(sb, pos, current_frame, rotation, effect, color, scale.x);
}

void SpriteAnimation::draw_scaled(SpriteBatch& sb, Vector2 pos, f32 rotation, Color color, Vector2 s) const {
  sprite->draw_scaled(sb, pos, current_frame, rotation, s.x, s.y, color);  // the pivot argument was unused
}

void SpriteAnimation::draw(SpriteBatch& sb, const Rectangle& dest, Color color) const {
  sprite->draw(sb, dest, current_frame, color);
}

void SpriteAnimation::increment_frame() {
  current_frame++;
  if (current_frame >= (i32)sprite->frame_count()) {
    current_frame = 0;
    on_last_frame();
  }
}

void SpriteAnimation::decrement_frame() {
  current_frame--;
  if (current_frame < 0) {
    current_frame = (i32)sprite->frame_count() - 1;
    on_last_frame();
  }
}

void SpriteAnimation::create_fade_effect(f32 speed) {
  fade_effect = make_ref<ColorEffect>(Color::white(), Color(0, 0, 0, 0), speed, false);
  fade_effect->auto_delete_on_end = false;
  fade_effect->on_end = Delegate<void(void*)>::bind<SpriteAnimation, &SpriteAnimation::on_fade_end>(this);
  fade_effect->active = false;
  effects_blender.add(fade_effect);
}

void SpriteAnimation::on_fade_end(void*) {
  if (fade_effect->color().a == 0) visible = false;
}

void SpriteAnimation::fade_in(f32 speed) {
  if (!fade_effect) create_fade_effect(speed);
  visible = true;
  fade_effect->active = true;
  fade_effect->reset(Color(0, 0, 0, 0), Color::white());
}

void SpriteAnimation::fade_out(f32 speed) {
  if (!fade_effect) create_fade_effect(speed);
  fade_effect->active = true;
  fade_effect->reset(Color::white(), Color(0, 0, 0, 0));
}

void SpriteAnimation::randomize_frame() { current_frame = services().rand.next(frame_count()); }

// --- Queue -----------------------------------------------------------------------------------------

SpriteAnimationQueueItem::SpriteAnimationQueueItem(Ref<SpriteAnimation> anim, Vector2 pos, bool first, bool w,
                                                   Delegate<void()> last_frame)
    : last_frame_callback(last_frame), animation(anim), position(pos), wait(w), draw_first_frame(first) {
  animation->on_last_frame.add(
      Delegate<void()>::bind<SpriteAnimationQueueItem, &SpriteAnimationQueueItem::on_animation_last_frame>(this));
}

SpriteAnimationQueueItem::~SpriteAnimationQueueItem() {
  animation->on_last_frame.remove(
      Delegate<void()>::bind<SpriteAnimationQueueItem, &SpriteAnimationQueueItem::on_animation_last_frame>(this));
}

void SpriteAnimationQueueItem::on_animation_last_frame() {
  ended = true;
  if (last_frame_callback) last_frame_callback();
}

Ref<SpriteAnimationQueueItem> SpriteAnimationQueue::add_item(Ref<SpriteAnimation> anim, Vector2 pos, bool first,
                                                             bool wait, Playable* sound, Delegate<void()> last_frame) {
  Ref<SpriteAnimationQueueItem> item = make_ref<SpriteAnimationQueueItem>(anim, pos, first, wait, last_frame);
  item->sound = sound;
  add_item(item);
  return item;
}

void SpriteAnimationQueue::reset() {
  active_items_.clear();
  current_ = -1;
  if (active_) activate_next_items();
}

void SpriteAnimationQueue::update(const BrainGameTime& t) {
  if (!active_ || active_items_.empty()) return;
  for (u32 i = 0; i < active_items_.size(); ++i) {
    active_items_[i]->update(t);
    if (active_items_[i]->ended) {
      active_items_[i]->is_active = false;
      active_items_[i]->animation->current_frame = 0;
      for (u32 k = i; k + 1 < active_items_.size(); ++k) active_items_[k] = active_items_[k + 1];
      active_items_.pop();
      --i;
    }
  }
  if (active_items_.empty()) {
    if (current_ >= (i32)items_.size() - 1) {
      on_animation_ended();
      if (!loop_) {
        active_ = false;
        reset();
        return;
      }
      current_ = -1;
    }
    activate_next_items();
  }
}

void SpriteAnimationQueue::draw(SpriteBatch& sb, Vector2 pos, Color blend) const {
  for (const Ref<SpriteAnimationQueueItem>& item : items_)
    if (item->is_active || item->draw_first_frame) item->draw(sb, pos, blend);
}

void SpriteAnimationQueue::activate_next_items() {
  current_++;
  for (i32 i = current_; i < (i32)items_.size(); ++i, ++current_) {
    SpriteAnimationQueueItem& it = *items_[(u32)i];
    it.ended = false;
    it.is_active = true;
    if (it.draw_first_frame) it.animation->current_frame = 1;  // the first frame is already on screen
    active_items_.push(items_[(u32)i]);
    if (it.sound) it.sound->play();
    if (it.wait) return;
  }
}

void SpriteAnimationQueue::activate() {
  active_ = true;
  activate_next_items();
}

}  // namespace brain
