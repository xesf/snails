#include "gfx/effects.h"

#include <math.h>

namespace brain {

static SpriteBatchState target_pass(u32 w, u32 h, Program program, const EffectParams* params, BlendMode blend) {
  SpriteBatchState st;
  st.sort = SpriteSortMode::Deferred;
  st.blend = blend;
  st.program = program;
  st.params = params;
  st.transform = Matrix::orthographic_off_center(0, (f32)w, (f32)h, 0, -1, 1);
  return st;
}

void GaussianBlur::compute_kernel(f32 amount) {
  // ComputeKernel(RADIUS, amount): normalised Gaussian with sigma = radius / amount.
  f32 sigma = (f32)RADIUS / amount;
  f32 two_sigma_sq = 2.0f * sigma * sigma;
  f32 sigma_root = sqrtf(two_sigma_sq * math_helper::PI);
  f32 total = 0;
  for (i32 i = -RADIUS; i <= RADIUS; ++i) {
    f32 distance = (f32)(i * i);
    kernel_[i + RADIUS] = expf(-distance / two_sigma_sq) / sigma_root;
    total += kernel_[i + RADIUS];
  }
  for (f32& k : kernel_) k /= total;
}

void GaussianBlur::compute_offsets(f32 tex_w, f32 tex_h) {
  f32 xo = 1.0f / tex_w, yo = 1.0f / tex_h;
  for (i32 i = -RADIUS; i <= RADIUS; ++i) {
    u32 k = (u32)(i + RADIUS);
    horiz_.offsets[k][0] = (f32)i * xo;
    horiz_.offsets[k][1] = 0;
    vert_.offsets[k][0] = 0;
    vert_.offsets[k][1] = (f32)i * yo;
    horiz_.weights[k] = vert_.weights[k] = kernel_[k];
  }
}

void GaussianBlur::init(GfxDevice& dev, u32 width, u32 height, bool gray) {
  gray_ = gray;
  compute_kernel(0.5f);
  rt_w_ = width / 2;
  rt_h_ = height / 2;
  rt1_ = dev.create_render_target(rt_w_, rt_h_, false);
  rt2_ = dev.create_render_target(rt_w_, rt_h_, false);
  compute_offsets((f32)rt_w_, (f32)rt_h_);
}

void GaussianBlur::release(GfxDevice& dev) {
  dev.destroy_texture(rt1_);
  dev.destroy_texture(rt2_);
  rt1_ = rt2_ = 0;
}

TextureId GaussianBlur::perform(GfxDevice& dev, SpriteBatch& batch, TextureId source, TextureId restore) {
  Program prog = gray_ ? Program::GaussianBlurGray : Program::GaussianBlur;
  Rectangle dest(0, 0, (i32)rt_w_, (i32)rt_h_);
  dev.set_render_target(rt1_);
  batch.begin(target_pass(rt_w_, rt_h_, prog, &horiz_, BlendMode::Opaque));
  batch.draw(source, dest, nullptr, Color::white());
  batch.end();
  dev.set_render_target(rt2_);
  batch.begin(target_pass(rt_w_, rt_h_, prog, &vert_, BlendMode::Opaque));
  batch.draw(rt1_, dest, nullptr, Color::white());
  batch.end();
  dev.set_render_target(restore);
  return rt2_;
}

void WaterShade::init(GfxDevice& dev, u32 width, u32 height) {
  w_ = width;
  h_ = height;
  rt_ = dev.create_render_target(w_, h_, false);
}

void WaterShade::release(GfxDevice& dev) {
  dev.destroy_texture(rt_);
  rt_ = 0;
}

TextureId WaterShade::perform(GfxDevice& dev, SpriteBatch& batch, TextureId source, TextureId restore) {
  dev.set_render_target(rt_);
  batch.begin(target_pass(w_, h_, Program::Water, &params_, BlendMode::Opaque));
  batch.draw(source, Rectangle(0, 0, (i32)w_, (i32)h_), nullptr, Color::white());
  batch.end();
  dev.set_render_target(restore);
  return rt_;
}

}  // namespace brain
