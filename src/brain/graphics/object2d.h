#pragma once
// Port of BrainEngine.Graphics.Object2D: the base of every drawable game object (position, rotation,
// sprite animation with per-frame callbacks, effects blenders, bounding boxes).

#include "effects/transform_effects.h"

namespace brain {

class Object2D {
 public:
  enum class PlaybackMode : u8 { Loop, PlayOnce };  // AnimtionPlaybackModes
  static constexpr f32 DEFAULT_LAYER_DEPTH = 0.6f;

  bool sprite_animation_active = true;
  PlaybackMode sprite_playback_mode = PlaybackMode::Loop;
  u8 sprite_effect = SPRITE_NONE;
  String id, unique_id, resource_id, sprite_id;
  i32 current_frame = 0;
  TransformBlender effects_blender;
  TransformBlender sprite_effects_blender;
  OOBoundingBox bounding_box;
  BoundingSquare aa_bounding_box;
  BoundingCircle bounding_circle;
  bool bounding_box_changed = false;
  bool draw_quadtree = false;
  Vector2 scale{1, 1};

  Object2D() = default;
  virtual ~Object2D() = default;
  virtual void copy_from(const Object2D& other);  // Copy(Object2D)

  Vector2 position() const { return position_; }
  void set_position(Vector2 p) { position_ = p; }
  f32 x() const { return position_.x; }
  f32 y() const { return position_.y; }
  void set_x(f32 v) { position_.x = v; }
  void set_y(f32 v) { position_.y = v; }
  Color blend_color() const { return color_; }
  void set_blend_color(Color c);
  virtual f32 rotation() const { return rotation_; }
  virtual void set_rotation(f32 degrees);  // wraps into [0, 360)
  virtual const Sprite* sprite() const { return sprite_; }
  virtual void set_sprite(const Sprite* s);  // recomputes the bounding box when the sprite changes

  f32 current_frame_width() const { return (f32)sprite()->frames[(u32)current_frame].rect.width; }
  f32 current_frame_height() const { return (f32)sprite()->frames[(u32)current_frame].rect.height; }
  i32 middle_frame_number() const { return (i32)sprite()->frame_count() / 2; }
  bool is_horizontally_flipped() const { return (sprite_effect & SPRITE_FLIP_H) != 0; }
  virtual BoundingSquare sound_emitter_bounding_box() const { return BoundingSquare(); }

  void go_to_last_frame() { current_frame = (i32)sprite()->frame_count() - 1; }
  void update_current_frame(const BrainGameTime& t);
  virtual void update(const BrainGameTime& t);
  virtual void draw(SpriteBatch& sb);
  virtual void draw(SpriteBatch& sb, Vector2 position, Color color);
  virtual void on_first_frame() {}
  virtual void on_middle_frames() {}
  virtual void on_last_frame() {}

  Vector2 aa_center() const;
  Vector2 current_frame_center() const;
  BoundingSquare transform_to_object_space(const BoundingSquare& bs) const { return bs.transform(-position_); }
  virtual void update_bounding_box();
  virtual void update_bounding_circle();
  OOBoundingBox transform_current_frame_bb() const;
  OOBoundingBox transform_sprite_frame_bb(i32 idx) const { return transform_bounding_box(sprite()->bounding_boxes[(u32)idx]); }
  BoundingCircle transform_bounding_circle(const BoundingCircle& c) const { return BoundingCircle(position_ + c.center, c.radius); }
  Vector2 transform_vector(Vector2 v) const;
  OOBoundingBox transform_bounding_box(const BoundingSquare& bs) const;
  OOBoundingBox bounding_box_transformed(i32 idx) const { return transform_bounding_box(sprite_bounding_box(idx)); }
  const BoundingSquare& sprite_bounding_box(i32 idx) const { return sprite()->bounding_boxes[(u32)idx]; }

  virtual void init_from_record(const Record& r);
  virtual Record to_record() const;

 protected:
  void update_effects(const BrainGameTime& t);
  void update_sprite_effects(const BrainGameTime& t);

  Vector2 position_;
  f32 rotation_ = 0;
  f32 rotation_in_rad_ = 0;
  f32 frame_update_multiplier_ = 1;
  f32 layer_depth_ = DEFAULT_LAYER_DEPTH;
  i32 frames_per_time_ = 1000;
  Vector2 sprite_draw_offset_;
  f64 elapsed_game_time_ = 0;
  Color color_;
  bool color_changed_ = false;

 private:
  i32 current_frame_time() const;
  void update_aa_bounding_box() { aa_bounding_box = bounding_box.to_bounding_square(); }
  const Sprite* sprite_ = nullptr;
};

}  // namespace brain
