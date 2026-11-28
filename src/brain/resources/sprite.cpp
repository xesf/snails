#include "resources/sprite.h"

#include <math.h>

namespace brain {

using math_helper::to_radians;

void Frame::init_from_record(const Record& r) {
  i32 left = r.get_int("Left", rect.left()), top = r.get_int("Top", rect.top());
  i32 w = r.get_int("Width", rect.width), h = r.get_int("Height", rect.height);
  rect = Rectangle(left, top, w, h);
  rotation = r.get_float("Rotation", rotation);
  rotation_rad = to_radians(rotation);
  offset = Vector2(r.get_float("OffsetX", offset.x), r.get_float("OffsetY", offset.y));
  pivot = Vector2(r.get_float("PivotX", pivot.x), r.get_float("PivotY", pivot.y));
  offset_flipped = Vector2((f32)rect.width - offset.x, offset.y);
  pivot_flipped = Vector2((f32)rect.width - pivot.x, pivot.y);
  play_time = r.get_int("PlayTime", play_time);
  with_collision_box = false;
  Array<const Record*> boxes;
  r.select("ColisionZones\\BoundingBox", boxes);
  if (!boxes.empty()) {
    with_collision_box = true;
    bounding_boxes.clear();
    for (const Record* b : boxes)
      bounding_boxes.push(BoundingSquare(Vector2((f32)b->get_int("Left"), (f32)b->get_int("Top")),
                                         (f32)b->get_int("Width"), (f32)b->get_int("Height")));
  }
}

void Sprite::init_from_record(const Record& r) {
  id = r.get_string("Id", id);
  fps = r.get_int("Fps", fps);
  width = r.get_int("Width", width);
  height = r.get_int("Height", height);
  offset = Vector2(r.get_float("OffsetX", offset.x), r.get_float("OffsetY", offset.y));
  Array<const Record*> frame_records;
  r.select("Frames\\Frame", frame_records);
  frames.clear();
  total_time = 0;
  if (frame_records.empty()) {
    Frame f;
    f.rect = Rectangle(0, 0, width, height);
    frames.push(f);
  } else {
    for (const Record* fr : frame_records) {
      Frame f;
      f.init_from_record(*fr);
      for (BoundingSquare& b : f.bounding_boxes) b = b.transform(-offset);
      total_time += f.play_time != 0 ? (f64)f.play_time : (fps == 0 ? 0.0 : (f64)(1000 / fps));
      frames.push(move(f));
    }
    width = frames[0].rect.width;
    height = frames[0].rect.height;
  }
  Array<const Record*> boxes;
  r.select("ColisionZones\\BoundingBox", boxes);
  bounding_boxes.clear();
  if (!boxes.empty()) {
    for (const Record* b : boxes)
      bounding_boxes.push(BoundingSquare(Vector2((f32)b->get_int("Left"), (f32)b->get_int("Top")),
                                         (f32)b->get_int("Width"), (f32)b->get_int("Height"))
                              .transform(-offset));
  } else {  // no box: one covering the first frame
    bounding_boxes.push(BoundingSquare(-offset, (f32)frames[0].rect.width, (f32)frames[0].rect.height));
  }
  Array<const Record*> circles;
  r.select("ColisionZones\\BoundingSphere", circles);
  bounding_circles.clear();
  for (const Record* c : circles) {
    BoundingCircle bc;
    bc.init_from_record(*c);
    bounding_circles.push(bc.transform(-offset));
  }
}

void Sprite::draw(SpriteBatch& sb, Vector2 position, i32 frame, f32 rotation, u8 effects, Color color,
                  f32 scale) const {
  Vector2 pos((f32)(i32)position.x, (f32)(i32)position.y);  // (int) truncation, as in the original
  draw_no_round(sb, pos, frame, rotation, effects, color, scale);
}

void Sprite::draw_no_round(SpriteBatch& sb, Vector2 position, i32 frame, f32 rotation, u8 effects, Color color,
                           f32 scale) const {
  const Rectangle& src = frames[(u32)frame].rect;
  Vector2 origin = (effects & SPRITE_FLIP_H) ? Vector2((f32)src.width - offset.x, offset.y) : offset;
  sb.draw(texture, position, &src, color, to_radians(rotation), origin, Vector2(scale, scale), effects);
}

void Sprite::draw_scaled(SpriteBatch& sb, Vector2 position, i32 frame, f32 rotation, f32 sx, f32 sy,
                         Color color) const {
  const Rectangle& src = frames[(u32)frame].rect;
  Rectangle dest((i32)position.x, (i32)position.y, (i32)((f32)src.width * sx), (i32)((f32)src.height * sy));
  sb.draw(texture, dest, &src, color, to_radians(rotation), offset);
}

void Sprite::draw(SpriteBatch& sb, const Rectangle& dest, i32 frame, Color color) const {
  sb.draw(texture, dest, &frames[(u32)frame].rect, color);
}

void Sprite::draw(SpriteBatch& sb, const Rectangle& source, const Rectangle& dest, Color color) const {
  sb.draw(texture, dest, &source, color);
}

void Sprite::draw_fast(SpriteBatch& sb, Vector2 position, i32 frame, Color color) const {
  sb.draw(texture, position, &frames[(u32)frame].rect, color);
}

BoundingSquare Sprite::flip_collision_box(u8 effects) const {
  const BoundingSquare& b = bounding_box();
  if (effects & SPRITE_FLIP_H) {
    // As in the original: mirrored around the box's own width.
    Vector2 ul(b.width() - b.lower_right.x, b.upper_left.y);
    Vector2 lr(ul.x + b.width(), b.lower_right.y);
    return BoundingSquare(ul, lr);
  }
  return b;
}

OOBoundingBox Sprite::transform_bounding_box(const BoundingSquare& bs, Vector2 position, f32 rotation,
                                             u8 effects) const {
  if (effects & SPRITE_FLIP_H) {
    BoundingSquare bb(Vector2(-bs.lower_right.x, bs.upper_left.y), bs.width(), bs.height());
    return bb.transform(rotation, position);
  }
  return bs.transform(rotation, position);
}

SpriteSet::~SpriteSet() {
  for (Sprite* s : sprites_) delete s;
}

void SpriteSet::init_from_record(const Record& r) {
  name = r.get_string("Name");
  image_id = r.get_string("ImageId");
  for (Sprite* s : sprites_) delete s;
  sprites_.clear();
  index_ = StrMap<u32>();
  for (const Record& c : r.children) {
    if (c.name != StrView("Sprite")) continue;
    Sprite* s = new Sprite();
    s->init_from_record(c);
    // Dictionary.Add in the original throws on a duplicate id; keep the first.
    if (index_.find(s->id)) { delete s; continue; }
    index_.set(s->id, sprites_.size());
    sprites_.push(s);
  }
}

void SpriteSet::set_texture(TextureId t) {
  texture = t;
  for (Sprite* s : sprites_) s->texture = t;
}

const Sprite* SpriteSet::find(StrView id) const {
  const u32* i = const_cast<StrMap<u32>&>(index_).find(id);
  return i ? sprites_[*i] : nullptr;
}

}  // namespace brain
