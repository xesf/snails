#pragma once
// XNA-compatible math types. Semantics follow Microsoft.Xna.Framework so ported code behaves the same.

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

struct Vector3 {
  f32 x = 0, y = 0, z = 0;
  constexpr Vector3() = default;
  constexpr Vector3(f32 x_, f32 y_, f32 z_) : x(x_), y(y_), z(z_) {}
  Vector3 operator+(Vector3 o) const { return Vector3(x + o.x, y + o.y, z + o.z); }
  Vector3 operator-(Vector3 o) const { return Vector3(x - o.x, y - o.y, z - o.z); }
  Vector3 operator*(f32 s) const { return Vector3(x * s, y * s, z * s); }
  Vector3& operator+=(Vector3 o) { x += o.x; y += o.y; z += o.z; return *this; }
  bool operator==(Vector3 o) const { return x == o.x && y == o.y && z == o.z; }
  f32 length() const { return sqrtf(x * x + y * y + z * z); }
  // XNA Normalize(): divides by the length (a zero vector becomes NaN).
  void normalize() { f32 inv = 1.0f / length(); x *= inv; y *= inv; z *= inv; }
  Vector2 xy() const { return Vector2(x, y); }
};

struct Vector4 {
  f32 x = 0, y = 0, z = 0, w = 0;
  constexpr Vector4() = default;
  constexpr Vector4(f32 x_, f32 y_, f32 z_, f32 w_) : x(x_), y(y_), z(z_), w(w_) {}
  Vector4 operator*(Vector4 o) const { return Vector4(x * o.x, y * o.y, z * o.z, w * o.w); }
  Vector4& operator*=(Vector4 o) { x *= o.x; y *= o.y; z *= o.z; w *= o.w; return *this; }
  bool operator==(Vector4 o) const { return x == o.x && y == o.y && z == o.z && w == o.w; }
};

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
  // Color.ToVector4() and new Color(Vector4): XNA clamps and rounds half to even.
  Vector4 to_vector4() const { return Vector4(r / 255.0f, g / 255.0f, b / 255.0f, a / 255.0f); }
  static u8 pack_unorm(f32 v) {
    if (v != v) return 0;
    f32 s = v * 255.0f;
    s = s < 0 ? 0 : (s > 255 ? 255 : s);
    return (u8)nearbyintf(s);
  }
  static Color from_vector4(Vector4 v) { return Color(pack_unorm(v.x), pack_unorm(v.y), pack_unorm(v.z), pack_unorm(v.w)); }
  u32 packed_rgba() const { return ((u32)r << 24) | ((u32)g << 16) | ((u32)b << 8) | a; }

  static constexpr Color white() { return Color(255, 255, 255, 255); }
  static constexpr Color black() { return Color(0, 0, 0, 255); }
  static constexpr Color transparent() { return Color(0, 0, 0, 0); }
};

// XNA Matrix: row-major, row vectors (v' = v * M), so A * B applies A first.
struct Matrix {
  f32 m[4][4];  // m[row][col]; m[3][0..2] is the translation

  static Matrix identity() {
    Matrix r;
    for (int i = 0; i < 4; ++i)
      for (int j = 0; j < 4; ++j) r.m[i][j] = i == j ? 1.0f : 0.0f;
    return r;
  }
  static Matrix translation(f32 x, f32 y, f32 z = 0) {
    Matrix r = identity();
    r.m[3][0] = x; r.m[3][1] = y; r.m[3][2] = z;
    return r;
  }
  static Matrix scale(f32 x, f32 y, f32 z = 1) {
    Matrix r = identity();
    r.m[0][0] = x; r.m[1][1] = y; r.m[2][2] = z;
    return r;
  }
  static Matrix rotation_z(f32 radians) {
    Matrix r = identity();
    f32 c = cosf(radians), s = sinf(radians);
    r.m[0][0] = c; r.m[0][1] = s;
    r.m[1][0] = -s; r.m[1][1] = c;
    return r;
  }
  // Matrix.CreateOrthographicOffCenter (D3D clip space: z in [0, 1]).
  static Matrix orthographic_off_center(f32 left, f32 right, f32 bottom, f32 top, f32 znear, f32 zfar) {
    Matrix r = identity();
    r.m[0][0] = 2.0f / (right - left);
    r.m[1][1] = 2.0f / (top - bottom);
    r.m[2][2] = 1.0f / (znear - zfar);
    r.m[3][0] = (left + right) / (left - right);
    r.m[3][1] = (top + bottom) / (bottom - top);
    r.m[3][2] = znear / (znear - zfar);
    return r;
  }
  Matrix operator*(const Matrix& b) const {
    Matrix r;
    for (int i = 0; i < 4; ++i)
      for (int j = 0; j < 4; ++j)
        r.m[i][j] = m[i][0] * b.m[0][j] + m[i][1] * b.m[1][j] + m[i][2] * b.m[2][j] + m[i][3] * b.m[3][j];
    return r;
  }
  // Vector3.Transform(v, M)
  Vector3 transform(Vector3 v) const {
    return Vector3(v.x * m[0][0] + v.y * m[1][0] + v.z * m[2][0] + m[3][0],
                   v.x * m[0][1] + v.y * m[1][1] + v.z * m[2][1] + m[3][1],
                   v.x * m[0][2] + v.y * m[1][2] + v.z * m[2][2] + m[3][2]);
  }
  // Vector2.Transform(v, M)
  Vector2 transform(Vector2 v) const {
    return Vector2(v.x * m[0][0] + v.y * m[1][0] + m[3][0], v.x * m[0][1] + v.y * m[1][1] + m[3][1]);
  }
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
