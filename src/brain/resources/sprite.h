#pragma once
// Port of BrainEngine.Graphics.Frame / Sprite and BrainEngine.Resources.SpriteSet.

#include "collision/collision.h"
#include "core/hashmap.h"
#include "gfx/sprite_batch.h"

namespace brain {

struct Frame {
  f32 rotation = 0;           // degrees
  f32 rotation_rad = 0;
  Vector2 offset, pivot;
  Vector2 offset_flipped, pivot_flipped;  // horizontally flipped variants
  i32 play_time = 0;          // ms; 0 = use the sprite's fps
  Rectangle rect;
  Array<BoundingSquare> bounding_boxes;   // relative to the sprite offset
  bool with_collision_box = false;

  void init_from_record(const Record& r);
};

class Sprite {
 public:
  String id;
  TextureId texture = 0;
  Vector2 offset;  // the drawing origin
  i32 width = 0, height = 0;
  i32 fps = 0;
  f32 layer_depth = 0;
  bool has_shadows = true;
  Color opacity = Color::white();
  Array<Frame> frames;
  Array<BoundingSquare> bounding_boxes;
  Array<BoundingCircle> bounding_circles;
  f64 total_time = 0;  // ms

  u32 frame_count() const { return frames.size(); }
  bool has_animations() const { return frames.size() > 1 && fps != 0; }
  const BoundingSquare& bounding_box() const { return bounding_boxes[0]; }

  void init_from_record(const Record& r);

  // The Draw overloads of the original, by what they take.
  // Draw(position, frame, rotation(deg), effect, layerDepth, opacity, scale): rounds the position to whole
  // pixels ("half pixels make the texture blur"); a horizontal flip mirrors the origin.
  void draw(SpriteBatch& sb, Vector2 position, i32 frame = 0, f32 rotation = 0, u8 effects = SPRITE_NONE,
            Color color = Color::white(), f32 scale = 1) const;
  // Draw(position, frame, rotation, effect, opacity, scale): same without the rounding.
  void draw_no_round(SpriteBatch& sb, Vector2 position, i32 frame, f32 rotation, u8 effects, Color color,
                     f32 scale) const;
  // Draw(position, frame, rotation, origin, scaleX, scaleY, opacity): destination rectangle form.
  void draw_scaled(SpriteBatch& sb, Vector2 position, i32 frame, f32 rotation, f32 scale_x, f32 scale_y,
                   Color color) const;
  // Draw(rcDest, frame, color)
  void draw(SpriteBatch& sb, const Rectangle& dest, i32 frame, Color color) const;
  // Draw(source, dest, opacity)
  void draw(SpriteBatch& sb, const Rectangle& source, const Rectangle& dest, Color color) const;
  // Draw(position, rect, rotation(rad), effect, pivot, opacity): one frame rectangle around a pivot.
  void draw_frame(SpriteBatch& sb, Vector2 position, const Rectangle& rect, f32 rotation_rad, u8 effects, Vector2 pivot, Color color) const {
    sb.draw(texture, position, &rect, color, rotation_rad, pivot, Vector2(1, 1), effects);
  }
  // DrawFast(position, frame, color): no origin, no rotation.
  void draw_fast(SpriteBatch& sb, Vector2 position, i32 frame, Color color) const;

  BoundingSquare flip_collision_box(u8 effects) const;
  OOBoundingBox transform_bounding_box(const BoundingSquare& bs, Vector2 position, f32 rotation, u8 effects) const;
};

class SpriteSet {
 public:
  String name;
  String image_id;
  TextureId texture = 0;

  void init_from_record(const Record& r);
  void set_texture(TextureId t);
  const Sprite* find(StrView id) const;
  bool contains(StrView id) const { return find(id) != nullptr; }
  u32 count() const { return sprites_.size(); }

 private:
  Array<Sprite*> sprites_;
  StrMap<u32> index_;

 public:
  SpriteSet() = default;
  SpriteSet(const SpriteSet&) = delete;
  SpriteSet& operator=(const SpriteSet&) = delete;
  ~SpriteSet();
};

}  // namespace brain
