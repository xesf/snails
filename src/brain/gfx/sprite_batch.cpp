#include "gfx/sprite_batch.h"

#include <math.h>

namespace brain {

void SpriteBatch::begin(const SpriteBatchState& state) {
  BRAIN_ASSERT(!active_);
  state_ = state;
  active_ = true;
  batch_texture_ = 0;
  vertices_.clear();
  indices_.clear();
}

void SpriteBatch::end() {
  BRAIN_ASSERT(active_);
  flush();
  active_ = false;
}

void SpriteBatch::set_sampler(Address address, Filter filter) {
  if (address == state_.address && filter == state_.filter) return;
  flush();
  state_.address = address;
  state_.filter = filter;
}

void SpriteBatch::flush() {
  if (vertices_.empty()) return;
  DrawState ds;
  ds.texture = batch_texture_;
  ds.blend = state_.blend;
  ds.filter = state_.filter;
  ds.address = state_.address;
  ds.stencil = state_.stencil;
  ds.stencil_ref = state_.stencil_ref;
  ds.program = state_.program;
  ds.cull = state_.cull;
  ds.params = state_.params;
  device_.draw(ds, vertices_.data(), vertices_.size(), indices_.data(), indices_.size());
  vertices_.clear();
  indices_.clear();
}

void SpriteBatch::draw(TextureId tex, Vector2 position, const Rectangle* source, Color color, f32 rotation,
                       Vector2 origin, Vector2 scale, u8 effects) {
  u32 tw, th;
  device_.texture_size(tex, tw, th);
  Rectangle src = source ? *source : Rectangle(0, 0, (i32)tw, (i32)th);
  push_quad(tex, position.x, position.y, scale.x * (f32)src.width, scale.y * (f32)src.height, src, tw, th, color,
            rotation, origin.x * scale.x, origin.y * scale.y, effects);
}

void SpriteBatch::draw(TextureId tex, const Rectangle& dest, const Rectangle* source, Color color, f32 rotation,
                       Vector2 origin, u8 effects) {
  u32 tw, th;
  device_.texture_size(tex, tw, th);
  Rectangle src = source ? *source : Rectangle(0, 0, (i32)tw, (i32)th);
  // The origin is in source pixels; scale it to the destination size.
  f32 sx = src.width ? (f32)dest.width / (f32)src.width : 0.0f;
  f32 sy = src.height ? (f32)dest.height / (f32)src.height : 0.0f;
  push_quad(tex, (f32)dest.x, (f32)dest.y, (f32)dest.width, (f32)dest.height, src, tw, th, color, rotation,
            origin.x * sx, origin.y * sy, effects);
}

void SpriteBatch::push_quad(TextureId tex, f32 x, f32 y, f32 w, f32 h, const Rectangle& src, u32 tw, u32 th,
                            Color color, f32 rotation, f32 ox, f32 oy, u8 effects) {
  BRAIN_ASSERT(active_);
  if (tw == 0 || th == 0) return;
  if (tex != batch_texture_ || vertices_.size() + 4 > MAX_QUADS * 4) {
    flush();
    batch_texture_ = tex;
  }
  f32 c = 1.0f, s = 0.0f;
  if (rotation != 0) {
    c = cosf(rotation);
    s = sinf(rotation);
  }
  f32 u0 = (f32)src.x / (f32)tw, u1 = (f32)(src.x + src.width) / (f32)tw;
  f32 v0 = (f32)src.y / (f32)th, v1 = (f32)(src.y + src.height) / (f32)th;
  if (effects & SPRITE_FLIP_H) swap(u0, u1);
  if (effects & SPRITE_FLIP_V) swap(v0, v1);
  u32 col = pack_color(color);
  static const f32 kx[4] = {0, 1, 0, 1}, ky[4] = {0, 0, 1, 1};  // TL, TR, BL, BR
  u16 base = (u16)vertices_.size();
  for (int k = 0; k < 4; ++k) {
    f32 lx = kx[k] * w - ox, ly = ky[k] * h - oy;
    Vector2 p(x + lx * c - ly * s, y + lx * s + ly * c);
    Vector2 clip = state_.transform.transform(p);
    Vertex& v = vertices_.push();
    v.x = clip.x;
    v.y = clip.y;
    v.u = kx[k] ? u1 : u0;
    v.v = ky[k] ? v1 : v0;
    v.color = col;
  }
  static const u16 order[6] = {0, 1, 2, 1, 3, 2};  // XNA SpriteBatch index order (clockwise on screen)
  for (u16 o : order) indices_.push((u16)(base + o));
  if (state_.sort == SpriteSortMode::Immediate) flush();
}

}  // namespace brain
