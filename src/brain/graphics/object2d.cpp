#include "graphics/object2d.h"

namespace brain {

void Object2D::copy_from(const Object2D& o) {
  position_ = o.position_;
  rotation_ = o.rotation_;
  id = o.id;
  resource_id = o.resource_id;
  sprite_id = o.sprite_id;
  set_sprite(o.sprite());
  current_frame = o.current_frame;
  layer_depth_ = o.layer_depth_;
  sprite_effect = o.sprite_effect;
  frames_per_time_ = o.frames_per_time_;
  bounding_box = OOBoundingBox();
  sprite_animation_active = o.sprite_animation_active;
  scale = o.scale;
}

void Object2D::set_blend_color(Color c) {
  if (color_ != c) {
    color_changed_ = true;
    color_ = c;
  }
}

void Object2D::set_rotation(f32 value) {
  if (value != rotation_) {
    rotation_ = value;
    if (rotation_ < 0) rotation_ += 360;
    if (rotation_ >= 360) rotation_ -= 360;
    rotation_in_rad_ = math_helper::to_radians(rotation_);
  }
}

void Object2D::set_sprite(const Sprite* s) {
  if (sprite_ != s) {  // each sprite has its own bounding boxes
    sprite_ = s;
    if (sprite_) update_bounding_box();
  }
}

void Object2D::update_effects(const BrainGameTime& t) {
  if (effects_blender.count() > 0) {
    effects_blender.update(t);
    position_ += effects_blender.position_v2();
    set_rotation(rotation() + effects_blender.rotation);
    scale += effects_blender.scale;
    color_ = effects_blender.color();
    update_bounding_box();
  }
}

void Object2D::update_sprite_effects(const BrainGameTime& t) {
  if (sprite_effects_blender.count() > 0) {
    sprite_effects_blender.update(t);
    sprite_draw_offset_ += sprite_effects_blender.position_v2();
  }
}

i32 Object2D::current_frame_time() const {
  const Sprite* s = sprite();
  if (s->frames[(u32)current_frame].play_time == 0) {
    if (s->fps == 0) return 0;
    return frames_per_time_ / s->fps;
  }
  return s->frames[(u32)current_frame].play_time;
}

void Object2D::update_current_frame(const BrainGameTime& t) {
  if (!sprite_animation_active) return;
  const Sprite* s = sprite();
  if (s && s->has_animations()) {
    elapsed_game_time_ += t.elapsed_game().total_ms() * frame_update_multiplier_;
    i32 frame_time = current_frame_time();
    // Catch-up loop: several frames may pass in one update, each firing its callbacks.
    do {
      if (elapsed_game_time_ > frame_time) {
        if (current_frame == 0) on_first_frame();
        on_middle_frames();
        current_frame++;
        if (current_frame >= (i32)s->frame_count()) {
          current_frame = sprite_playback_mode == PlaybackMode::Loop ? 0 : (i32)s->frame_count() - 1;
          on_last_frame();
        }
        elapsed_game_time_ -= frame_time;
        frame_time = current_frame_time();
      }
    } while (elapsed_game_time_ > frame_time && frame_time != 0);
    if (s->frames[(u32)current_frame].with_collision_box) update_bounding_box();
  } else {
    on_first_frame();
    on_middle_frames();
    on_last_frame();
  }
}

void Object2D::update(const BrainGameTime& t) {
  update_effects(t);
  update_sprite_effects(t);
  update_current_frame(t);
}

void Object2D::draw(SpriteBatch& sb) {
  sprite()->draw(sb, position_, current_frame, rotation_, sprite_effect, Color::white(), 1);
}

void Object2D::draw(SpriteBatch& sb, Vector2 position, Color color) {
  sprite()->draw(sb, position, current_frame, rotation_, sprite_effect, color, scale.x);
}

Vector2 Object2D::aa_center() const {
  return Vector2(aa_bounding_box.left() + aa_bounding_box.width() / 2, aa_bounding_box.top() + aa_bounding_box.height() / 2);
}

Vector2 Object2D::current_frame_center() const {
  const Rectangle& r = sprite()->frames[(u32)current_frame].rect;
  return position_ + Vector2((f32)(r.width / 2), (f32)(r.height / 2)) - sprite()->offset;  // integer halves
}

void Object2D::update_bounding_box() {
  bounding_box = bounding_box_transformed(0);
  update_aa_bounding_box();
  bounding_box_changed = true;
}

void Object2D::update_bounding_circle() { bounding_circle = sprite()->bounding_circles[0].transform(position_); }

OOBoundingBox Object2D::transform_current_frame_bb() const {
  const Sprite* s = sprite();
  const Frame& f = s->frames[(u32)current_frame];
  if (f.with_collision_box) return transform_bounding_box(f.bounding_boxes[0]);
  Rectangle rc((i32)-s->offset.x, (i32)-s->offset.y, f.rect.width, f.rect.height);
  return transform_bounding_box(BoundingSquare(rc));
}

Vector2 Object2D::transform_vector(Vector2 v) const {
  return mathematics::transform_vector(v, rotation(), position_);
}

OOBoundingBox Object2D::transform_bounding_box(const BoundingSquare& bs) const {
  if (is_horizontally_flipped()) {
    BoundingSquare bb(Vector2(-bs.lower_right.x, bs.upper_left.y), bs.width(), bs.height());
    return bb.transform(rotation(), position_);
  }
  return bs.transform(rotation(), position_);
}

void Object2D::init_from_record(const Record& r) {
  id = r.get_string("id");
  resource_id = r.get_string("res", resource_id);
  sprite_id = r.get_string("sprite", sprite_id);
  current_frame = r.get_int("frame", current_frame);
  if (r.get_bool("flipHorizontally", false)) sprite_effect = SPRITE_FLIP_H;
  if (r.get_bool("flipVertically", false)) sprite_effect = SPRITE_FLIP_V;  // replaces, as in the original
  set_rotation(r.get_float("rotation", rotation()));
}

Record Object2D::to_record() const {
  Record r("Object");
  r.add("id", FieldValue::str(id));
  r.add("res", FieldValue::str(resource_id));
  r.add("sprite", FieldValue::str(sprite_id));
  if (current_frame != 0) r.add("frame", FieldValue::int32(current_frame));
  if (sprite_effect == SPRITE_FLIP_H) r.add("flipHorizontally", FieldValue::boolean(true));
  if (sprite_effect == SPRITE_FLIP_V) r.add("flipVertically", FieldValue::boolean(true));
  if (rotation() != 0) r.add("rotation", FieldValue::float32(rotation()));
  return r;
}

}  // namespace brain
