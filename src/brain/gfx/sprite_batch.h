#pragma once
// SpriteBatch: the XNA 4 SpriteBatch the game draws everything with, on top of GfxDevice.
//
// Geometry follows XNA: a sprite's corners are (corner * size - origin * scale), rotated clockwise on
// screen by `rotation`, then moved to `position`; SpriteEffects flip the texture coordinates only.
// `transform` maps sprite coordinates to clip space: in the game it is the camera/world matrix times
// the projection Ortho(0, 1280, 720, 0). Unlike the original, no -0.5 translation is needed: that was
// Direct3D 9's half-pixel correction, and every current API already centres pixels at +0.5.

#include "gfx/device.h"

namespace brain {

enum class SpriteSortMode : u8 { Deferred, Immediate };  // the only two modes Snails uses

enum SpriteEffects : u8 { SPRITE_NONE = 0, SPRITE_FLIP_H = 1, SPRITE_FLIP_V = 2 };

struct SpriteBatchState {
  SpriteSortMode sort = SpriteSortMode::Deferred;
  BlendMode blend = BlendMode::AlphaBlend;
  Filter filter = Filter::Linear;
  Address address = Address::Clamp;
  StencilMode stencil = StencilMode::Disabled;
  u8 stencil_ref = 0;
  Program program = Program::Sprite;
  Cull cull = Cull::CounterClockwise;
  Matrix transform = Matrix::identity();  // sprite space -> clip space
  const EffectParams* params = nullptr;   // for the effect programs; must outlive end()
};

class SpriteBatch {
 public:
  explicit SpriteBatch(GfxDevice& device) : device_(device) {}

  void begin(const SpriteBatchState& state);
  void end();

  // Draw(texture, position, sourceRectangle, color, rotation, origin, scale, effects, layerDepth)
  void draw(TextureId tex, Vector2 position, const Rectangle* source, Color color, f32 rotation = 0,
            Vector2 origin = Vector2(), Vector2 scale = Vector2(1, 1), u8 effects = SPRITE_NONE);
  // Draw(texture, destinationRectangle, sourceRectangle, color, rotation, origin, effects, layerDepth)
  void draw(TextureId tex, const Rectangle& destination, const Rectangle* source, Color color, f32 rotation = 0,
            Vector2 origin = Vector2(), u8 effects = SPRITE_NONE);

  bool active() const { return active_; }
  // Changing GraphicsDevice.SamplerStates[0] between draws of an Immediate batch: flushes, then
  // later draws use the new addressing / filtering.
  void set_sampler(Address address, Filter filter);
  const SpriteBatchState& state() const { return state_; }

 private:
  void push_quad(TextureId tex, f32 x, f32 y, f32 w, f32 h, const Rectangle& src, u32 tex_w, u32 tex_h,
                 Color color, f32 rotation, f32 ox, f32 oy, u8 effects);
  void flush();

  static constexpr u32 MAX_QUADS = 2048;
  GfxDevice& device_;
  SpriteBatchState state_;
  bool active_ = false;
  TextureId batch_texture_ = 0;
  Array<Vertex> vertices_;
  Array<u16> indices_;
};

}  // namespace brain
