#include "collision/collision.h"

#include <math.h>

#include "core/random.h"

namespace brain {

using math_helper::to_degrees;
using math_helper::to_radians;

namespace mathematics {

f32 vector_angle(Vector2 v) {
  f32 angle = to_degrees(asinf(v.y));
  if (v.x < 0) return 180 - angle;
  if (v.y < 0) return 360 + angle;
  return angle;
}

f32 angle_between_normalized_vectors(Vector2 v1, Vector2 v2) {
  f32 angle = acosf(Vector2::dot(v1, v2));
  if (fabsf(angle) < 0.0001f) return 0;
  angle *= (v1.y * v2.x - v2.y * v1.x) > 0 ? 1.0f : -1.0f;
  return to_degrees(angle);
}

bool is_point_on_line(Vector2 p0, Vector2 p1, Vector2 pt) {
  f32 div1 = (p1.y - p0.y == 0 ? 1 : p1.y - p0.y);
  f32 div2 = (p1.x - p0.x == 0 ? 1 : p1.x - p0.x);
  return ((pt.y - p0.y) / div1) == ((pt.x - p0.x) / div2);
}

f32 classify_point_in_ray(Vector2 p, Vector2 a, Vector2 b) {
  return (p.y - a.y) * (b.x - a.x) - (p.x - a.x) * (b.y - a.y);
}

Vector2 randomize_vector(DotNetRandom& rand, i32 min_angle, i32 max_angle) {
  f32 angle = (f32)(min_angle + rand.next(max_angle - min_angle));
  return Vector2(cosf(to_radians(angle)), sinf(to_radians(-angle)));
}

bool line_line_intersection(Vector2 p0, Vector2 p1, Vector2 p2, Vector2 p3, Vector2& out) {
  out = Vector2();
  Vector2 s1(p1.x - p0.x, p1.y - p0.y), s2(p3.x - p2.x, p3.y - p2.y);
  f32 s = (-s1.y * (p0.x - p2.x) + s1.x * (p0.y - p2.y)) / (-s2.x * s1.y + s1.x * s2.y);
  f32 t = (s2.x * (p0.y - p2.y) - s2.y * (p0.x - p2.x)) / (-s2.x * s1.y + s1.x * s2.y);
  if (s >= 0 && s <= 1 && t >= 0 && t <= 1) {
    out = Vector2(p0.x + t * s1.x, p0.y + t * s1.y);
    return true;
  }
  return false;
}

Vector2 rotate_vector(Vector2 v, f32 deg) {
  f32 a = to_radians(deg), ca = cosf(a), sa = sinf(a);
  return Vector2(v.x * ca - v.y * sa, v.x * sa + v.y * ca);
}

Vector2 transform_vector(Vector2 v, f32 rotation, Vector2 position) {
  Matrix m = Matrix::rotation_z(to_radians(rotation)) * Matrix::translation(position.x, position.y);
  return m.transform(v);
}

f32 convert_angle_to_180(f32 angle) { return angle <= 180 ? angle : angle - 360.0f; }

}  // namespace mathematics

// --- BoundingSquare ----------------------------------------------------------------------------

BoundingSquare::BoundingSquare(Vector2 ul, Vector2 lr)
    : upper_left(ul), lower_right(lr), lower_left(ul.x, lr.y), upper_right(lr.x, ul.y) {
  update_rect();
}

Rectangle BoundingSquare::to_rect() const {
  return Rectangle((i32)upper_left.x, (i32)upper_left.y, (i32)width(), (i32)height());
}

OOBoundingBox BoundingSquare::transform(const Matrix& m) const {
  return OOBoundingBox(m.transform(upper_left), m.transform(upper_right), m.transform(lower_right),
                       m.transform(lower_left));
}

OOBoundingBox BoundingSquare::transform_pos_rot(Vector2 position, f32 rotation) const {
  // Translation first, then rotation (about the origin), as in the original.
  return transform(Matrix::translation(position.x, position.y) * Matrix::rotation_z(to_radians(rotation)));
}

OOBoundingBox BoundingSquare::transform(f32 rotation, Vector2 position) const {
  if (rotation != 0)
    return transform(Matrix::rotation_z(to_radians(rotation)) * Matrix::translation(position.x, position.y));
  return transform(Matrix::translation(position.x, position.y));
}

BoundingSquare BoundingSquare::transform(Vector2 position) const {
  return BoundingSquare(upper_left + position, width(), height());
}

void BoundingSquare::transform_in_place(Vector2 t) {
  upper_left += t;
  upper_right += t;
  lower_left += t;
  lower_right += t;
  update_rect();
}

BoundingCircle BoundingSquare::contained_circle() const {
  return BoundingCircle(center(), height() < width() ? height() / 2 : width() / 2);
}

bool BoundingSquare::contains(Vector2 p) const {
  return !(p.x < upper_left.x || p.x > lower_right.x || p.y < upper_left.y || p.y > lower_right.y);
}

// XNA BoundingBox.Contains(BoundingBox) == ContainmentType.Contains: the other box is fully inside.
bool BoundingSquare::contains(const BoundingSquare& o) const {
  return o.aabb_min.x >= aabb_min.x && o.aabb_max.x <= aabb_max.x && o.aabb_min.y >= aabb_min.y &&
         o.aabb_max.y <= aabb_max.y;
}

// XNA BoundingBox.Intersects: touching boxes intersect.
bool BoundingSquare::intersects(const BoundingSquare& o) const {
  return !(aabb_max.x < o.aabb_min.x || aabb_min.x > o.aabb_max.x || aabb_max.y < o.aabb_min.y ||
           aabb_min.y > o.aabb_max.y);
}

bool BoundingSquare::collides(const OOBoundingBox& b) const {
  return contains(b.p0) || contains(b.p1) || contains(b.p2) || contains(b.p3);
}

bool BoundingSquare::intersects_line(Vector2 a, Vector2 b, Vector2& nearest) const {
  nearest = Vector2();
  Vector2 hit;
  f32 nearest_len = 999999, len = -1;
  const Vector2 edges[4][2] = {{upper_left, upper_right}, {upper_right, lower_right}, {lower_right, lower_left},
                               {lower_left, upper_left}};
  for (int e = 0; e < 4; ++e)
    if (mathematics::line_line_intersection(a, b, edges[e][0], edges[e][1], hit)) {
      len = (a - hit).length();
      if (e == 0 || len < nearest_len) {
        nearest_len = len;
        nearest = hit;
      }
    }
  return len != -1;
}

void BoundingSquare::init_from_record(const Record& r) {
  f32 left = r.get_float("Left", upper_left.x), top = r.get_float("Top", upper_left.y);
  f32 w = r.get_float("Width", width()), h = r.get_float("Height", height());
  *this = BoundingSquare(Vector2(left, top), Vector2(left + w, top + h));
}

Record BoundingSquare::to_record() const {
  Record r("BoundingBox");
  r.add("Left", FieldValue::float32(upper_left.x));
  r.add("Top", FieldValue::float32(upper_left.y));
  r.add("Width", FieldValue::float32(width()));
  r.add("Height", FieldValue::float32(height()));
  return r;
}

// --- BoundingCircle ----------------------------------------------------------------------------

BoundingCircle BoundingCircle::transform(Vector2 pos, f32 rotation) const {
  return BoundingCircle(Matrix::rotation_z(to_radians(rotation)).transform(center) + pos, radius);
}

bool BoundingCircle::intersects_line(Vector2 p1, Vector2 p2, Vector2& nearest) const {
  nearest = Vector2();
  f32 dx = p2.x - p1.x, dy = p2.y - p1.y;
  f32 A = dx * dx + dy * dy;
  f32 B = 2 * (dx * (p1.x - center.x) + dy * (p1.y - center.y));
  f32 C = (p1.x - center.x) * (p1.x - center.x) + (p1.y - center.y) * (p1.y - center.y) - radius * radius;
  f32 det = B * B - 4 * A * C;
  if (A <= 0.0000001f || det < 0) return false;
  f32 t = det == 0 ? -B / (2 * A) : (f32)((-B - sqrt((f64)det)) / (2 * A));
  nearest = Vector2(p1.x + t * dx, p1.y + t * dy);
  return (nearest - p1).length_squared() < (p2 - p1).length_squared();
}

BoundingSquare BoundingCircle::containing_square() const {
  return BoundingSquare(Vector2(center.x - radius, center.y - radius), radius * 2, radius * 2);
}

bool BoundingCircle::contains(Vector2 p) const { return (center - p).length() <= radius; }

bool BoundingCircle::collides(const BoundingSquare& bs) const {
  f32 dx = fabsf(center.x - bs.upper_left.x - bs.width() / 2);
  f32 dy = fabsf(center.y - bs.upper_left.y - bs.height() / 2);
  if (dx > bs.width() / 2 + radius || dy > bs.height() / 2 + radius) return false;
  if (dx <= bs.width() / 2 || dy <= bs.height() / 2) return true;
  f32 cx = dx - bs.width() / 2, cy = dy - bs.height() / 2;
  return cx * cx + cy * cy <= radius * radius;
}

void BoundingCircle::init_from_record(const Record& r) {
  f32 x = r.get_float("X", center.x), y = r.get_float("Y", center.y);
  radius = r.get_float("Radius", radius);
  center = Vector2(x, y);
}

Record BoundingCircle::to_record() const {
  Record r("BoundingSphere");
  r.add("X", FieldValue::float32(center.x));
  r.add("Y", FieldValue::float32(center.y));
  r.add("Radius", FieldValue::float32(radius));
  return r;
}

// --- OOBoundingBox -----------------------------------------------------------------------------

OOBoundingBox::OOBoundingBox(const Rectangle& r)
    : p0((f32)r.left(), (f32)r.top()), p1((f32)(r.left() + r.width), (f32)r.top()),
      p2((f32)(r.left() + r.width), (f32)(r.top() + r.height)), p3((f32)r.left(), (f32)(r.top() + r.height)) {}

void OOBoundingBox::initialize(Vector2 ul, Vector2 lr) {
  p0 = ul;
  p1 = Vector2(lr.x, ul.y);
  p2 = lr;
  p3 = Vector2(ul.x, lr.y);
}

Vector2 OOBoundingBox::center() const {
  Vector2 v;
  mathematics::line_line_intersection(p0, p2, p1, p3, v);
  return v;
}

OOBoundingBox OOBoundingBox::transform(const Matrix& m) const {
  return OOBoundingBox(m.transform(p0), m.transform(p1), m.transform(p2), m.transform(p3));
}

OOBoundingBox OOBoundingBox::transform_pos_rot(Vector2 position, f32 rotation) const {
  return transform(Matrix::translation(position.x, position.y) * Matrix::rotation_z(to_radians(rotation)));
}

OOBoundingBox OOBoundingBox::transform(f32 rotation, Vector2 position) const {
  return transform(Matrix::rotation_z(to_radians(rotation)) * Matrix::translation(position.x, position.y));
}

void OOBoundingBox::transform_in_place(Vector2 position) {
  p0 += position;
  p1 += position;
  p2 += position;
  p3 += position;
}

void OOBoundingBox::transform_in_place(f32 rotation, Vector2 position) {
  if (rotation != 0)
    transform_in_place(Matrix::rotation_z(to_radians(rotation)) * Matrix::translation(position.x, position.y));
  // As in the original: there is no else, so a rotated box is translated a second time.
  transform_in_place(Matrix::translation(position.x, position.y));
}

void OOBoundingBox::transform_in_place(const Matrix& m) {
  p0 = m.transform(p0);
  p1 = m.transform(p1);
  p2 = m.transform(p2);
  p3 = m.transform(p3);
}

Rectangle OOBoundingBox::to_rect() const {
  f32 minx = min(min(p0.x, p1.x), min(p2.x, p3.x)), maxx = max(max(p0.x, p1.x), max(p2.x, p3.x));
  f32 miny = min(min(p0.y, p1.y), min(p2.y, p3.y)), maxy = max(max(p0.y, p1.y), max(p2.y, p3.y));
  return Rectangle((i32)minx, (i32)miny, (i32)(maxx - minx), (i32)(maxy - miny));
}

bool OOBoundingBox::is_inside(Vector2 ll, Vector2 ur) const {
  if (p3.x < ll.x || p1.x > ur.x) return false;
  if (p3.y < ll.y || p1.y > ur.y) return false;
  return true;
}

OOBoundingBox::Segment OOBoundingBox::intersects_line(Vector2 a, Vector2 b, Vector2& nearest) const {
  nearest = Vector2();
  Segment seg = Segment::None;
  Vector2 hit;
  f32 nearest_len = 999999;
  const Vector2 edges[4][2] = {{p0, p1}, {p1, p2}, {p2, p3}, {p3, p0}};
  const Segment ids[4] = {Segment::P0P1, Segment::P1P2, Segment::P2P3, Segment::P3P0};
  for (int e = 0; e < 4; ++e)
    if (mathematics::line_line_intersection(a, b, edges[e][0], edges[e][1], hit)) {
      f32 len = (a - hit).length();
      if (e == 0 || len < nearest_len) {
        nearest_len = len;
        nearest = hit;
        seg = ids[e];
      }
    }
  return seg;
}

bool OOBoundingBox::intersects_line(Vector2 a, Vector2 b, Vector2& hit1, Vector2& hit2) const {
  int hits = 0;
  hit1 = hit2 = Vector2();
  Vector2 hit;
  const Vector2 edges[4][2] = {{p0, p1}, {p1, p2}, {p2, p3}, {p3, p0}};
  for (int e = 0; e < 4; ++e)
    if (mathematics::line_line_intersection(a, b, edges[e][0], edges[e][1], hit)) {
      if (hits > 0) hit2 = hit;
      else hit1 = hit;
      ++hits;
    }
  return hits > 0;
}

BoundingSquare OOBoundingBox::to_bounding_square() const {
  f32 minx = min(min(p0.x, p1.x), min(p2.x, p3.x)), maxx = max(max(p0.x, p1.x), max(p2.x, p3.x));
  f32 miny = min(min(p0.y, p1.y), min(p2.y, p3.y)), maxy = max(max(p0.y, p1.y), max(p2.y, p3.y));
  return BoundingSquare(Vector2(minx, miny), Vector2(maxx, maxy));
}

}  // namespace brain
