#pragma once
#include "gfx/device.h"

namespace brain {

// GfxDevice on Metal. `metal_layer` is the window's CAMetalLayer (passed as void* so this header
// stays plain C++).
class MetalDevice final : public GfxDevice {
 public:
  MetalDevice(void* metal_layer, u32 width, u32 height);
  ~MetalDevice() override;
  void resize_backbuffer(u32 width, u32 height);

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
