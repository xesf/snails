#pragma once
// GfxDevice on the PS Vita's GXM (docs/PLAN.md section 3.1).
//
// The backbuffer is the display's colour surface (960 x 544, triple buffered, with a stencil buffer);
// render targets are textures with their own GXM render targets. A set_render_target() ends the current
// scene; the next draw begins a scene on the new target. Scenes that render into a texture set a
// fragment dependency and every later scene waits for it, so a texture is complete before it is sampled.
// The viewport's y scale is negative, so clip-space top lands on row 0, as on the other backends.
//
// Shaders are CG source compiled at startup by SceShaccCg (libshacccg.suprx, user-installed, as for
// vitaGL games): see ok() and error().

#include "gfx/device.h"

namespace brain {

class GxmDevice final : public GfxDevice {
 public:
  static constexpr u32 DISPLAY_WIDTH = 960, DISPLAY_HEIGHT = 544;
  GxmDevice();
  ~GxmDevice() override;
  bool ok() const;
  const char* error() const;  // why ok() is false, for the boot message

  TextureId create_texture(u32 width, u32 height, const u8* rgba) override;
  TextureId create_render_target(u32 width, u32 height, bool with_stencil) override;
  void update_texture(TextureId id, const u8* rgba) override;
  void destroy_texture(TextureId id) override;
  void texture_size(TextureId id, u32& width, u32& height) const override;

  void begin_frame() override;
  void set_render_target(TextureId target) override;
  void target_size(u32& width, u32& height) const override;
  void set_viewport(const Rectangle& r) override;
  void set_scissor(bool enabled, const Rectangle& r) override;
  void clear(Color color, bool clear_color, bool clear_stencil, u8 stencil_value) override;
  void draw(const DrawState& state, const Vertex* vertices, u32 vertex_count, const u16* indices,
            u32 index_count) override;
  void draw_lines(const Vertex* vertices, u32 vertex_count) override;
  void end_frame() override;
  bool read_pixels(Array<u8>& rgba, u32& width, u32& height) override;

 private:
  struct Impl;
  Impl* impl_;
};

}  // namespace brain
