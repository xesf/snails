#pragma once
// GfxDevice on OpenGL 3.3 core (Linux and the Steam Deck; any GL 3.3 context works).
//
// Like the Metal device, the backbuffer is an offscreen RGBA8 framebuffer with a stencil buffer, so it
// behaves like every other target, and end_frame() copies it to the context's default framebuffer;
// the platform layer swaps buffers after that. The vertex shader flips y, so row 0 of every target is
// its top row, as in the software renderer: viewports, scissors and read_pixels use the same
// top-left convention on all backends.

#include "gfx/device.h"

namespace brain {

class GLDevice final : public GfxDevice {
 public:
  typedef void* (*GetProc)(const char* name);
  // The GL context must be current. `ok()` is false if a function or a shader is missing.
  GLDevice(GetProc get_proc, u32 width, u32 height);
  ~GLDevice() override;
  bool ok() const;
  void resize_backbuffer(u32 width, u32 height);
  // The size of the window's default framebuffer, for end_frame's copy (defaults to the backbuffer).
  void set_window_size(u32 width, u32 height);
  // Called at the end of end_frame, after the copy to the window (the platform's buffer swap).
  void set_present(void (*present)(void* user), void* user);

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
