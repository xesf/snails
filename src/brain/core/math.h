#pragma once
// XNA-compatible math types. Semantics follow Microsoft.Xna.Framework so ported code behaves the same.
// Matrix and the rest of the transform helpers arrive with SpriteBatch (phase 2).

#include <math.h>
#include "core/types.h"

namespace brain {

struct Vector2 {
  f32 x = 0, y = 0;
  constexpr Vector2() = default;
  constexpr Vector2(f32 x_, f32 y_) : x(x_), y(y_) {}
  constexpr explicit Vector2(f32 v) : x(v), y(v) {}

  static constexpr Vector2 zero() { return Vector2(0, 0); }
  static constexpr Vector2 one() { return Vector2(1, 1); }

  Vector2 operator+(Vector2 o) const { return Vector2(x + o.x, y + o.y); }
  Vector2 operator-(Vector2 o) const { return Vector2(x - o.x, y - o.y); }
  Vector2 operator*(Vector2 o) const { return Vector2(x * o.x, y * o.y); }
  Vector2 operator*(f32 s) const { return Vector2(x * s, y * s); }
  Vector2 operator/(f32 s) const { return Vector2(x / s, y / s); }
  Vector2 operator-() const { return Vector2(-x, -y); }
  Vector2& operator+=(Vector2 o) { x += o.x; y += o.y; return *this; }
  Vector2& operator-=(Vector2 o) { x -= o.x; y -= o.y; return *this; }
  Vector2& operator*=(f32 s) { x *= s; y *= s; return *this; }
  bool operator==(Vector2 o) const { return x == o.x && y == o.y; }
  bool operator!=(Vector2 o) const { return !(*this == o); }

  f32 length() const { return sqrtf(x * x + y * y); }
  f32 length_squared() const { return x * x + y * y; }
  static f32 dot(Vector2 a, Vector2 b) { return a.x * b.x + a.y * b.y; }
  static f32 distance(Vector2 a, Vector2 b) { return (a - b).length(); }
  // XNA Normalize(): divides by length, so a zero vector becomes NaN as in XNA.
  Vector2 normalized() const { f32 inv = 1.0f / length(); return Vector2(x * inv, y * inv); }
};
inline Vector2 operator*(f32 s, Vector2 v) { return v * s; }

struct Point {
  i32 x = 0, y = 0;
  bool operator==(Point o) const { return x == o.x && y == o.y; }
};

struct Rectangle {
  i32 x = 0, y = 0, width = 0, height = 0;
  constexpr Rectangle() = default;
  constexpr Rectangle(i32 x_, i32 y_, i32 w, i32 h) : x(x_), y(y_), width(w), height(h) {}

  i32 left() const { return x; }
  i32 right() const { return x + width; }
  i32 top() const { return y; }
  i32 bottom() const { return y + height; }
  Point center() const { return Point{x + width / 2, y + height / 2}; }
  bool contains(i32 px, i32 py) const { return x <= px && px < x + width && y <= py && py < y + height; }
  bool intersects(const Rectangle& o) const {
    return o.x < x + width && x < o.x + o.width && o.y < y + height && y < o.y + o.height;
  }
  bool operator==(const Rectangle& o) const {
    return x == o.x && y == o.y && width == o.width && height == o.height;
  }
};

// RGBA8. Like XNA, the int/float constructors clamp and do not premultiply.
struct Color {
  u8 r = 0, g = 0, b = 0, a = 0;
  constexpr Color() = default;
  constexpr Color(u8 r_, u8 g_, u8 b_, u8 a_ = 255) : r(r_), g(g_), b(b_), a(a_) {}
  static Color from_ints(i32 r, i32 g, i32 b, i32 a = 255) {
    return Color((u8)clamp(r, 0, 255), (u8)clamp(g, 0, 255), (u8)clamp(b, 0, 255), (u8)clamp(a, 0, 255));
  }
  // XNA Color * float scales all four channels (used for premultiplied fades).
  Color operator*(f32 s) const {
    auto ch = [s](u8 c) { return (u8)clamp((i32)(c * s), 0, 255); };
    return Color(ch(r), ch(g), ch(b), ch(a));
  }
  bool operator==(Color o) const { return r == o.r && g == o.g && b == o.b && a == o.a; }
  bool operator!=(Color o) const { return !(*this == o); }
  u32 packed_rgba() const { return ((u32)r << 24) | ((u32)g << 16) | ((u32)b << 8) | a; }

  static constexpr Color white() { return Color(255, 255, 255, 255); }
  static constexpr Color black() { return Color(0, 0, 0, 255); }
  static constexpr Color transparent() { return Color(0, 0, 0, 0); }
};

namespace math_helper {
constexpr f32 PI = 3.14159265358979323846f;
constexpr f32 TWO_PI = PI * 2.0f;
constexpr f32 PI_OVER_2 = PI / 2.0f;
inline f32 to_radians(f32 deg) { return deg * (PI / 180.0f); }
inline f32 to_degrees(f32 rad) { return rad * (180.0f / PI); }
inline f32 lerp(f32 a, f32 b, f32 t) { return a + (b - a) * t; }
}  // namespace math_helper

}  // namespace brain
