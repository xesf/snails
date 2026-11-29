#include "gfx/soft_device.h"

#include <math.h>
#include <string.h>

namespace brain {

namespace {

struct Vec4 { f32 r, g, b, a; };

Vec4 unpack(u32 c) {
  return Vec4{(f32)(c & 0xFF) / 255.0f, (f32)((c >> 8) & 0xFF) / 255.0f, (f32)((c >> 16) & 0xFF) / 255.0f,
              (f32)(c >> 24) / 255.0f};
}

u8 to_u8(f32 v) {
  v = v < 0 ? 0 : (v > 1 ? 1 : v);
  return (u8)(v * 255.0f + 0.5f);
}

i32 wrap_or_clamp(i32 i, i32 n, Address a) {
  if (a == Address::Wrap) {
    i %= n;
    return i < 0 ? i + n : i;
  }
  return i < 0 ? 0 : (i >= n ? n - 1 : i);
}

Vec4 texel(const u8* px, u32 w, i32 x, i32 y) {
  const u8* p = px + ((u32)y * w + (u32)x) * 4;
  return Vec4{p[0] / 255.0f, p[1] / 255.0f, p[2] / 255.0f, p[3] / 255.0f};
}

Vec4 sample(const u8* px, u32 w, u32 h, f32 u, f32 v, Filter f, Address a) {
  if (f == Filter::Point) {
    i32 x = wrap_or_clamp((i32)floorf(u * (f32)w), (i32)w, a);
    i32 y = wrap_or_clamp((i32)floorf(v * (f32)h), (i32)h, a);
    return texel(px, w, x, y);
  }
  f32 tx = u * (f32)w - 0.5f, ty = v * (f32)h - 0.5f;
  f32 fx0 = floorf(tx), fy0 = floorf(ty);
  f32 fx = tx - fx0, fy = ty - fy0;
  i32 x0 = wrap_or_clamp((i32)fx0, (i32)w, a), x1 = wrap_or_clamp((i32)fx0 + 1, (i32)w, a);
  i32 y0 = wrap_or_clamp((i32)fy0, (i32)h, a), y1 = wrap_or_clamp((i32)fy0 + 1, (i32)h, a);
  Vec4 c00 = texel(px, w, x0, y0), c10 = texel(px, w, x1, y0), c01 = texel(px, w, x0, y1), c11 = texel(px, w, x1, y1);
  auto mix = [](f32 a0, f32 a1, f32 a2, f32 a3, f32 sx, f32 sy) {
    f32 top = a0 + (a1 - a0) * sx, bot = a2 + (a3 - a2) * sx;
    return top + (bot - top) * sy;
  };
  return Vec4{mix(c00.r, c10.r, c01.r, c11.r, fx, fy), mix(c00.g, c10.g, c01.g, c11.g, fx, fy),
              mix(c00.b, c10.b, c01.b, c11.b, fx, fy), mix(c00.a, c10.a, c01.a, c11.a, fx, fy)};
}

// Top-left fill rule: a pixel centre exactly on an edge belongs to the triangle only if the edge is
// a top edge (horizontal, triangle below it) or a left edge (triangle to its right).
bool top_left(f32 ax, f32 ay, f32 bx, f32 by, f32 cx, f32 cy) {
  if (ay == by) return cy > ay;
  f32 t = (cy - ay) / (by - ay);
  f32 x_on_edge = ax + (bx - ax) * t;
  return x_on_edge < cx;
}

}  // namespace

SoftDevice::SoftDevice(u32 w, u32 h) {
  Surface& bb = textures_.push();
  bb.width = w;
  bb.height = h;
  bb.rgba.resize(w * h * 4);
  bb.stencil.resize(w * h);
  bb.used = true;
  memset(bb.rgba.data(), 0, bb.rgba.size());
  memset(bb.stencil.data(), 0, bb.stencil.size());
  set_render_target(BACKBUFFER);
}

TextureId SoftDevice::create_texture(u32 w, u32 h, const u8* rgba) {
  u32 id = 1;
  while (id < textures_.size() && textures_[id].used) ++id;
  if (id == textures_.size()) textures_.push();
  Surface& s = textures_[id];
  s = Surface();
  s.width = w;
  s.height = h;
  s.used = true;
  s.rgba.resize(w * h * 4);
  if (rgba) memcpy(s.rgba.data(), rgba, w * h * 4);
  else memset(s.rgba.data(), 0, s.rgba.size());
  return id;
}

TextureId SoftDevice::create_render_target(u32 w, u32 h, bool with_stencil) {
  TextureId id = create_texture(w, h, nullptr);
  if (with_stencil) {
    textures_[id].stencil.resize(w * h);
    memset(textures_[id].stencil.data(), 0, w * h);
  }
  return id;
}

void SoftDevice::update_texture(TextureId id, const u8* rgba) {
  if (id == BACKBUFFER || id >= textures_.size() || !textures_[id].used) return;
  memcpy(textures_[id].rgba.data(), rgba, textures_[id].rgba.size());
}

void SoftDevice::destroy_texture(TextureId id) {
  if (id == BACKBUFFER || id >= textures_.size()) return;
  textures_[id] = Surface();
  if (target_ == id) set_render_target(BACKBUFFER);
}

void SoftDevice::texture_size(TextureId id, u32& w, u32& h) const {
  w = h = 0;
  if (id < textures_.size() && textures_[id].used) { w = textures_[id].width; h = textures_[id].height; }
}

void SoftDevice::set_render_target(TextureId t) {
  target_ = (t < textures_.size() && textures_[t].used) ? t : BACKBUFFER;
  const Surface& s = textures_[target_];
  viewport_ = Rectangle(0, 0, (i32)s.width, (i32)s.height);
  scissor_on_ = false;
}

void SoftDevice::target_size(u32& w, u32& h) const {
  w = textures_[target_].width;
  h = textures_[target_].height;
}

void SoftDevice::clear(Color color, bool clear_color, bool clear_stencil, u8 stencil_value) {
  Surface& s = textures_[target_];
  // Like Direct3D 9, Clear honours the viewport (and scissor when enabled).
  i32 x0 = max(0, viewport_.x), y0 = max(0, viewport_.y);
  i32 x1 = min((i32)s.width, viewport_.right()), y1 = min((i32)s.height, viewport_.bottom());
  if (scissor_on_) {
    x0 = max(x0, scissor_.x); y0 = max(y0, scissor_.y);
    x1 = min(x1, scissor_.right()); y1 = min(y1, scissor_.bottom());
  }
  for (i32 y = y0; y < y1; ++y)
    for (i32 x = x0; x < x1; ++x) {
      u32 i = (u32)y * s.width + (u32)x;
      if (clear_color) {
        u8* p = &s.rgba[i * 4];
        p[0] = color.r; p[1] = color.g; p[2] = color.b; p[3] = color.a;
      }
      if (clear_stencil && !s.stencil.empty()) s.stencil[i] = stencil_value;
    }
}

void SoftDevice::draw(const DrawState& st, const Vertex* v, u32 vcount, const u16* idx, u32 icount) {
  const Surface* tex = (st.texture && st.texture < textures_.size() && textures_[st.texture].used)
                           ? &textures_[st.texture] : nullptr;
  for (u32 i = 0; i + 2 < icount; i += 3) {
    if (idx[i] >= vcount || idx[i + 1] >= vcount || idx[i + 2] >= vcount) continue;
    triangle(st, tex, v[idx[i]], v[idx[i + 1]], v[idx[i + 2]]);
  }
}

void SoftDevice::triangle(const DrawState& st, const Surface* tex, const Vertex& va, const Vertex& vb,
                          const Vertex& vc) {
  Surface& dst = textures_[target_];
  // Clip space -> target pixels.
  auto px = [&](const Vertex& v, f32& x, f32& y) {
    x = (f32)viewport_.x + (v.x + 1.0f) * 0.5f * (f32)viewport_.width;
    y = (f32)viewport_.y + (1.0f - v.y) * 0.5f * (f32)viewport_.height;
  };
  f32 ax, ay, bx, by, cx, cy;
  px(va, ax, ay);
  px(vb, bx, by);
  px(vc, cx, cy);
  // Screen space is y-down: a clockwise triangle (a normal sprite) has a positive area.
  f32 area = (bx - ax) * (cy - ay) - (by - ay) * (cx - ax);
  if (area == 0 || (st.cull == Cull::CounterClockwise && area < 0)) return;

  i32 x0 = max((i32)floorf(min(ax, min(bx, cx))), max(0, viewport_.x));
  i32 y0 = max((i32)floorf(min(ay, min(by, cy))), max(0, viewport_.y));
  i32 x1 = min((i32)ceilf(max(ax, max(bx, cx))), min((i32)dst.width, viewport_.right()));
  i32 y1 = min((i32)ceilf(max(ay, max(by, cy))), min((i32)dst.height, viewport_.bottom()));
  if (scissor_on_) {
    x0 = max(x0, scissor_.x); y0 = max(y0, scissor_.y);
    x1 = min(x1, scissor_.right()); y1 = min(y1, scissor_.bottom());
  }
  bool tl_bc = top_left(bx, by, cx, cy, ax, ay), tl_ca = top_left(cx, cy, ax, ay, bx, by),
       tl_ab = top_left(ax, ay, bx, by, cx, cy);
  Vec4 ca = unpack(va.color), cb = unpack(vb.color), cc = unpack(vc.color);
  f32 inv = 1.0f / area;
  bool has_stencil = !dst.stencil.empty();

  for (i32 y = y0; y < y1; ++y) {
    f32 py = (f32)y + 0.5f;
    for (i32 x = x0; x < x1; ++x) {
      f32 pxc = (f32)x + 0.5f;
      // Edge functions, normalised so the inside is positive for either winding.
      f32 w0 = ((cx - bx) * (py - by) - (cy - by) * (pxc - bx)) * inv;
      f32 w1 = ((ax - cx) * (py - cy) - (ay - cy) * (pxc - cx)) * inv;
      f32 w2 = ((bx - ax) * (py - ay) - (by - ay) * (pxc - ax)) * inv;
      if (w0 < 0 || w1 < 0 || w2 < 0) continue;
      if ((w0 == 0 && !tl_bc) || (w1 == 0 && !tl_ca) || (w2 == 0 && !tl_ab)) continue;

      u32 i = (u32)y * dst.width + (u32)x;
      if (st.stencil == StencilMode::Equal && (!has_stencil || dst.stencil[i] != st.stencil_ref)) continue;

      Vec4 col{ca.r * w0 + cb.r * w1 + cc.r * w2, ca.g * w0 + cb.g * w1 + cc.g * w2,
               ca.b * w0 + cb.b * w1 + cc.b * w2, ca.a * w0 + cb.a * w1 + cc.a * w2};
      Vec4 src = col;
      f32 u = va.u * w0 + vb.u * w1 + vc.u * w2, v = va.v * w0 + vb.v * w1 + vc.v * w2;
      if (st.program == Program::GaussianBlur || st.program == Program::GaussianBlurGray) {
        src = Vec4{0, 0, 0, 0};
        if (tex && st.params)
          for (u32 k = 0; k < BLUR_TAPS; ++k) {
            Vec4 t = sample(tex->rgba.data(), tex->width, tex->height, u + st.params->offsets[k][0],
                            v + st.params->offsets[k][1], Filter::Linear, st.address);
            f32 wk = st.params->weights[k];
            src = Vec4{src.r + t.r * wk, src.g + t.g * wk, src.b + t.b * wk, src.a + t.a * wk};
          }
        if (st.program == Program::GaussianBlurGray) {
          f32 g = (src.r + src.g + src.b) / 3.0f;
          src.r = src.g = src.b = g;
        }
      } else if (st.program == Program::Water) {
        f32 wv = v + (st.params ? sinf(st.params->timer + u * 200.0f) * 0.002f : 0.0f);
        src = tex ? sample(tex->rgba.data(), tex->width, tex->height, u, wv, Filter::Linear, st.address)
                  : Vec4{0, 0, 0, 0};
      } else if (tex) {
        Vec4 t = sample(tex->rgba.data(), tex->width, tex->height, u, v, st.filter, st.address);
        src = Vec4{t.r * col.r, t.g * col.g, t.b * col.b, t.a * col.a};
      }
      if (st.program == Program::AlphaTest && to_u8(src.a) == 0) continue;
      if (st.stencil == StencilMode::Write && has_stencil) dst.stencil[i] = st.stencil_ref;

      u8* d = &dst.rgba[i * 4];
      Vec4 dc{d[0] / 255.0f, d[1] / 255.0f, d[2] / 255.0f, d[3] / 255.0f};
      Vec4 o = src;  // every BlendMode sets it; initialized for GCC
      switch (st.blend) {
        case BlendMode::Opaque: o = src; break;
        case BlendMode::AlphaBlend: {
          f32 k = 1.0f - src.a;
          o = Vec4{src.r + dc.r * k, src.g + dc.g * k, src.b + dc.b * k, src.a + dc.a * k};
          break;
        }
        case BlendMode::Additive:
          o = Vec4{src.r * src.a + dc.r, src.g * src.a + dc.g, src.b * src.a + dc.b, src.a * src.a + dc.a};
          break;
        case BlendMode::NonPremultiplied: {
          f32 k = 1.0f - src.a;
          o = Vec4{src.r * src.a + dc.r * k, src.g * src.a + dc.g * k, src.b * src.a + dc.b * k,
                   src.a * src.a + dc.a * k};
          break;
        }
        case BlendMode::LightMask:
          o = Vec4{dc.r - src.r * dc.a, dc.g - src.g * dc.a, dc.b - src.b * dc.a, dc.a - src.a * dc.a};
          break;
      }
      d[0] = to_u8(o.r);
      d[1] = to_u8(o.g);
      d[2] = to_u8(o.b);
      d[3] = to_u8(o.a);
    }
  }
}

void SoftDevice::draw_lines(const Vertex* v, u32 n) {
  Surface& dst = textures_[target_];
  for (u32 k = 0; k + 1 < n; k += 2) {
    f32 ax = (f32)viewport_.x + (v[k].x + 1.0f) * 0.5f * (f32)viewport_.width;
    f32 ay = (f32)viewport_.y + (1.0f - v[k].y) * 0.5f * (f32)viewport_.height;
    f32 bx = (f32)viewport_.x + (v[k + 1].x + 1.0f) * 0.5f * (f32)viewport_.width;
    f32 by = (f32)viewport_.y + (1.0f - v[k + 1].y) * 0.5f * (f32)viewport_.height;
    i32 steps = (i32)max(fabsf(bx - ax), fabsf(by - ay)) + 1;
    Vec4 c = unpack(v[k].color);
    for (i32 s = 0; s < steps; ++s) {
      f32 t = steps > 1 ? (f32)s / (f32)(steps - 1) : 0.0f;
      i32 x = (i32)floorf(ax + (bx - ax) * t), y = (i32)floorf(ay + (by - ay) * t);
      if (x < max(0, viewport_.x) || y < max(0, viewport_.y) || x >= min((i32)dst.width, viewport_.right()) ||
          y >= min((i32)dst.height, viewport_.bottom()))
        continue;
      if (scissor_on_ && !scissor_.contains(x, y)) continue;
      u8* d = &dst.rgba[((u32)y * dst.width + (u32)x) * 4];
      f32 k2 = 1.0f - c.a;  // AlphaBlend; the vertex colour is used as premultiplied, as in XNA
      d[0] = to_u8(c.r + d[0] / 255.0f * k2);
      d[1] = to_u8(c.g + d[1] / 255.0f * k2);
      d[2] = to_u8(c.b + d[2] / 255.0f * k2);
      d[3] = to_u8(c.a + d[3] / 255.0f * k2);
    }
  }
}

bool SoftDevice::read_pixels(Array<u8>& rgba, u32& w, u32& h) {
  const Surface& s = textures_[target_];
  w = s.width;
  h = s.height;
  rgba = s.rgba;
  return true;
}

}  // namespace brain
