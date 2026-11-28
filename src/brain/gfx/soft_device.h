#pragma once
// Software rasterizer: the reference backend. Deterministic, headless, used for golden-image tests
// and to check the GPU backends. Not meant to be fast.

#include "gfx/device.h"

namespace brain {

class SoftDevice final : public GfxDevice {
 public:
  SoftDevice(u32 backbuffer_width, u32 backbuffer_height);

  TextureId create_texture(u32 width, u32 height, const u8* rgba) override;
  TextureId create_render_target(u32 width, u32 height, bool with_stencil) override;
  void update_texture(TextureId id, const u8* rgba) override;
  void destroy_texture(TextureId id) override;
  void texture_size(TextureId id, u32& width, u32& height) const override;

  void begin_frame() override {}
  void set_render_target(TextureId target) override;
  void target_size(u32& width, u32& height) const override;
  void set_viewport(const Rectangle& r) override { viewport_ = r; }
  void set_scissor(bool enabled, const Rectangle& r) override { scissor_on_ = enabled; scissor_ = r; }
  void clear(Color color, bool clear_color, bool clear_stencil, u8 stencil_value) override;
  void draw(const DrawState& state, const Vertex* vertices, u32 vertex_count, const u16* indices,
            u32 index_count) override;
  void draw_lines(const Vertex* vertices, u32 vertex_count) override;
  void end_frame() override {}
  bool read_pixels(Array<u8>& rgba, u32& width, u32& height) override;

  // Direct access to the backbuffer (for presenting through a window).
  const u8* backbuffer_pixels() const { return textures_[0].rgba.data(); }

 private:
  struct Surface {
    u32 width = 0, height = 0;
    Array<u8> rgba;
    Array<u8> stencil;  // empty when the target has no stencil buffer
    bool used = false;
  };

  void triangle(const DrawState& st, const Surface* tex, const Vertex& a, const Vertex& b, const Vertex& c);

  Array<Surface> textures_;  // index 0 is the backbuffer
  TextureId target_ = BACKBUFFER;
  Rectangle viewport_;
  bool scissor_on_ = false;
  Rectangle scissor_;
};

}  // namespace brain
