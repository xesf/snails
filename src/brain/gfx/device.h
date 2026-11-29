#pragma once
// Graphics device interface: the small set of operations the XNA renderer of Snails needs
// (docs/PLAN.md 3.1). Backends: software (reference, tests), Metal (macOS), later GL and GXM.
//
// Conventions
// - Vertex positions are clip space (x, y in [-1, 1], y up), as produced by SpriteBatch from the
//   game's projection. The viewport maps them to target pixels like Direct3D: pixel centres at +0.5.
// - Colours are RGBA8. Textures hold premultiplied alpha; vertex colours tint by multiplication.
// - Blend modes follow XNA: AlphaBlend = (One, InverseSourceAlpha), Opaque = no blending.
//   LightMask is the LightManager's custom BlendState: ReverseSubtract, source factor DestinationAlpha,
//   destination factor One (dst - src * dst.a), for colour and alpha; it opens holes in the light map.

#include "core/array.h"
#include "core/math.h"

namespace brain {

typedef u32 TextureId;  // 0 = none; for render targets also the target id
constexpr TextureId BACKBUFFER = 0;

enum class BlendMode : u8 { AlphaBlend, Opaque, Additive, NonPremultiplied, LightMask };
enum class Filter : u8 { Linear, Point };
enum class Address : u8 { Clamp, Wrap };
// Stencil: Disabled; Write = always pass and replace with ref; Equal = draw only where stencil == ref.
enum class StencilMode : u8 { Disabled, Write, Equal };
// Pixel programs.
//   Sprite            texture * vertex colour (SpriteBatch with BasicEffect)
//   AlphaTest         same, discarding pixels whose alpha is 0 (XNA AlphaTestEffect, NotEqual 0);
//                     used to write stencil masks
//   GaussianBlur      effects/gaussian-blur.fx: sum of 15 taps texture(uv + offsets[i]) * weights[i]
//   GaussianBlurGray  effects/gaussian-blur-gray.fx: the blur, then r = g = b = (r + g + b) / 3
//   Water             effects/water-waves.fx: uv.y += sin(timer + uv.x * 200) * 0.002
// The three effect programs ignore the vertex colour, as the original pixel shaders do.
enum class Program : u8 { Sprite, AlphaTest, GaussianBlur, GaussianBlurGray, Water };

constexpr u32 BLUR_TAPS = 15;  // RADIUS 7 in the .fx files
struct EffectParams {
  f32 weights[BLUR_TAPS];
  f32 offsets[BLUR_TAPS][2];  // in texture coordinates
  f32 timer;
};
// XNA's default RasterizerState.CullCounterClockwise: triangles wound counter-clockwise on screen
// (for example a sprite mirrored with a negative scale) are not drawn.
enum class Cull : u8 { None, CounterClockwise };

struct Vertex {
  f32 x, y;   // clip space
  f32 u, v;   // texture coordinates, 0..1
  u32 color;  // RGBA8: r in the low byte
};

inline u32 pack_color(Color c) { return (u32)c.r | ((u32)c.g << 8) | ((u32)c.b << 16) | ((u32)c.a << 24); }

struct DrawState {
  TextureId texture = 0;
  BlendMode blend = BlendMode::AlphaBlend;
  Filter filter = Filter::Linear;
  Address address = Address::Clamp;
  StencilMode stencil = StencilMode::Disabled;
  u8 stencil_ref = 0;
  Program program = Program::Sprite;
  Cull cull = Cull::CounterClockwise;
  const EffectParams* params = nullptr;  // required by the effect programs
};

class GfxDevice {
 public:
  virtual ~GfxDevice() = default;

  // Textures: RGBA8 premultiplied, uploaded once (pixels may be null for render targets).
  virtual TextureId create_texture(u32 width, u32 height, const u8* rgba) = 0;
  virtual TextureId create_render_target(u32 width, u32 height, bool with_stencil) = 0;
  virtual void update_texture(TextureId id, const u8* rgba) = 0;  // whole texture
  virtual void destroy_texture(TextureId id) = 0;
  virtual void texture_size(TextureId id, u32& width, u32& height) const = 0;

  virtual void begin_frame() = 0;
  // BACKBUFFER or a render target. Resets viewport to the full target and disables scissor.
  virtual void set_render_target(TextureId target) = 0;
  virtual void target_size(u32& width, u32& height) const = 0;
  virtual void set_viewport(const Rectangle& r) = 0;
  virtual void set_scissor(bool enabled, const Rectangle& r) = 0;
  virtual void clear(Color color, bool clear_color, bool clear_stencil, u8 stencil_value) = 0;
  virtual void draw(const DrawState& state, const Vertex* vertices, u32 vertex_count, const u16* indices,
                    u32 index_count) = 0;
  // Line list (vertex pairs), untextured, colour treated as premultiplied, blended with AlphaBlend
  // (XNA LineBatch: VertexPositionColor through BasicEffect).
  virtual void draw_lines(const Vertex* vertices, u32 vertex_count) = 0;
  virtual void end_frame() = 0;  // presents the backbuffer (backends with a window)

  // Reads back the current target as RGBA8 (tests, screenshots).
  virtual bool read_pixels(Array<u8>& rgba, u32& width, u32& height) = 0;
};

}  // namespace brain
