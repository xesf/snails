#pragma once
// Ports of the post-processing drivers (BrainEngine GaussianBlur and WaterShadeEffect).
// Both draw a source texture into render targets with an effect program; like XNA's SpriteBatch with
// a pixel-shader-only effect, they project over the render target itself.

#include "gfx/sprite_batch.h"

namespace brain {

// GaussianBlur: radius 7, amount 0.5, two passes (horizontal, vertical) into two render targets at
// half the screen size. ComputeKernel/ComputeOffsets are ported as is.
class GaussianBlur {
 public:
  static constexpr i32 RADIUS = 7;  // must match the shader (BLUR_TAPS = 2 * RADIUS + 1)

  // width/height: the screen size; the render targets are half of it (InitRenderTargets).
  void init(GfxDevice& dev, u32 width, u32 height, bool gray);
  void release(GfxDevice& dev);
  // PerformGaussianBlur: returns the render target holding the blurred image. Afterwards `restore`
  // (the backbuffer in the original) is the render target again, with a full-target viewport: the
  // caller sets its viewport back, as the original does with BrainGame.Viewport.
  TextureId perform(GfxDevice& dev, SpriteBatch& batch, TextureId source, TextureId restore = BACKBUFFER);

  const f32* kernel() const { return kernel_; }

 private:
  void compute_kernel(f32 amount);
  void compute_offsets(f32 tex_w, f32 tex_h);

  f32 kernel_[BLUR_TAPS] = {};
  EffectParams horiz_ = {}, vert_ = {};
  TextureId rt1_ = 0, rt2_ = 0;
  u32 rt_w_ = 0, rt_h_ = 0;
  bool gray_ = false;
};

// WaterShadeEffect: one pass with effects/water-waves; the timer advances by elapsed ms / 500.
class WaterShade {
 public:
  void init(GfxDevice& dev, u32 width, u32 height);
  void release(GfxDevice& dev);
  void update(u32 elapsed_ms) { params_.timer += (f32)elapsed_ms / 500.0f; }  // Update(): Milliseconds / 500
  TextureId perform(GfxDevice& dev, SpriteBatch& batch, TextureId source, TextureId restore = BACKBUFFER);
  f32 timer() const { return params_.timer; }
  void set_timer(f32 t) { params_.timer = t; }

 private:
  EffectParams params_ = {};
  TextureId rt_ = 0;
  u32 w_ = 0, h_ = 0;
};

}  // namespace brain
