#pragma once
// Port of BrainEngine.Collision (BoundingSquare, BoundingCircle, OOBoundingBox) and the geometry
// helpers of BrainEngine.Mathematics. Behaviour is kept exactly, including the quirks marked
// "as in the original"; game code depends on these results.

#include "core/math.h"
#include "data/record.h"

namespace brain {

class DotNetRandom;

namespace mathematics {
f32 vector_angle(Vector2 v);
f32 angle_between_normalized_vectors(Vector2 v1, Vector2 v2);
bool is_point_on_line(Vector2 p0, Vector2 p1, Vector2 pt);
f32 classify_point_in_ray(Vector2 point, Vector2 ray_start, Vector2 ray_end);
Vector2 randomize_vector(DotNetRandom& rand, i32 min_angle, i32 max_angle);
bool line_line_intersection(Vector2 p0, Vector2 p1, Vector2 p2, Vector2 p3, Vector2& out);
Vector2 rotate_vector(Vector2 v, f32 angle_degrees);
Vector2 transform_vector(Vector2 v, f32 rotation_degrees, Vector2 position);
f32 convert_angle_to_180(f32 angle);
}  // namespace mathematics

struct OOBoundingBox;
struct BoundingCircle;

// Axis-aligned box. `aabb_min`/`aabb_max` stand for the XNA BoundingBox the original keeps in
// `Rectangle` (z = 0), used by Intersects/Contains/Collides.
struct BoundingSquare {
  Vector2 upper_left, lower_right, lower_left, upper_right;
  Vector2 aabb_min, aabb_max;

  BoundingSquare() = default;
  BoundingSquare(Vector2 ul, Vector2 lr);
  BoundingSquare(Vector2 ul, f32 width, f32 height) : BoundingSquare(ul, Vector2(ul.x + width, ul.y + height)) {}
  explicit BoundingSquare(const Rectangle& r)
      : BoundingSquare(Vector2((f32)r.x, (f32)r.y), Vector2((f32)(r.x + r.width), (f32)(r.y + r.height))) {}

  f32 width() const { return lower_right.x - lower_left.x; }
  f32 height() const { return lower_right.y - upper_left.y; }
  f32 left() const { return upper_left.x; }
  f32 right() const { return lower_right.x; }
  f32 top() const { return upper_left.y; }
  f32 bottom() const { return lower_right.y; }
  Vector2 center() const { return upper_left + Vector2(width() / 2, height() / 2); }
  Rectangle to_rect() const;

  OOBoundingBox transform(const Matrix& m) const;
  OOBoundingBox transform_pos_rot(Vector2 position, f32 rotation) const;  // Transform(Vector2, float)
  OOBoundingBox transform(f32 rotation, Vector2 position) const;          // Transform(float, Vector2)
  BoundingSquare transform(Vector2 position) const;
  void transform_in_place(Vector2 translation);
  BoundingCircle contained_circle() const;

  bool contains(Vector2 p) const;
  bool contains(const BoundingSquare& other) const;
  bool intersects(const BoundingSquare& other) const;
  bool collides(const OOBoundingBox& box) const;
  bool collides(const BoundingSquare& other) const { return intersects(other); }
  bool intersects_line(Vector2 p0, Vector2 p1, Vector2& nearest) const;

  void init_from_record(const Record& r);  // InitFromDataFileRecord: Left, Top, Width, Height
  Record to_record() const;                // "BoundingBox"

 private:
  void update_rect() { aabb_min = upper_left; aabb_max = lower_right; }
};

struct BoundingCircle {
  Vector2 center;
  f32 radius = 0;

  BoundingCircle() = default;
  BoundingCircle(Vector2 c, f32 r) : center(c), radius(r) {}
  BoundingCircle transform(Vector2 pos) const { return BoundingCircle(center + pos, radius); }
  BoundingCircle transform(Vector2 pos, f32 rotation) const;
  bool intersects_line(Vector2 p1, Vector2 p2, Vector2& nearest) const;
  BoundingSquare containing_square() const;
  bool contains(Vector2 p) const;
  bool collides(const BoundingSquare& bs) const;
  void init_from_record(const Record& r);  // X, Y, Radius
  Record to_record() const;                // "BoundingSphere" (sic)
};

struct OOBoundingBox {
  enum class Segment : u8 { None, P0P1, P1P2, P2P3, P3P0 };
  Vector2 p0, p1, p2, p3;

  OOBoundingBox() = default;
  OOBoundingBox(Vector2 a, Vector2 b, Vector2 c, Vector2 d) : p0(a), p1(b), p2(c), p3(d) {}
  explicit OOBoundingBox(const Rectangle& r);
  OOBoundingBox(Vector2 ul, Vector2 lr) { initialize(ul, lr); }
  OOBoundingBox(f32 left, f32 top, f32 width, f32 height)
      : OOBoundingBox(Vector2(left, top), Vector2(left + width, top + height)) {}

  void initialize(Vector2 ul, Vector2 lr);
  Vector2 center() const;
  OOBoundingBox transform(const Matrix& m) const;
  OOBoundingBox transform_pos_rot(Vector2 position, f32 rotation) const;
  OOBoundingBox transform(f32 rotation, Vector2 position) const;
  void transform_in_place(Vector2 position);
  void transform_in_place(f32 rotation, Vector2 position);
  void transform_in_place(const Matrix& m);
  bool collides(const BoundingSquare& b) const { return b.collides(*this); }
  bool collides(const OOBoundingBox&) const { return false; }  // as in the original
  Rectangle to_rect() const;
  bool contains(i32 x, i32 y) const { return to_rect().contains(x, y); }
  bool is_inside(Vector2 lower_left, Vector2 upper_right) const;
  Segment intersects_line(Vector2 a, Vector2 b, Vector2& nearest) const;
  bool intersects_line(Vector2 a, Vector2 b, Vector2& hit1, Vector2& hit2) const;
  BoundingSquare to_bounding_square() const;
  bool operator==(const OOBoundingBox& o) const { return p0 == o.p0 && p1 == o.p1 && p2 == o.p2 && p3 == o.p3; }
};

}  // namespace brain
