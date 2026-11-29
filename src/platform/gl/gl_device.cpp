#include "gl_device.h"


#include "core/log.h"
#include "gl_api.h"

namespace brain {

namespace gl {

bool Api::load(void* (*get_proc)(const char* name)) {
#define BRAIN_GL_LOAD(ret, name, params)                                  \
  name = (ret(*) params)get_proc("gl" #name);                             \
  if (!name) {                                                            \
    BRAIN_LOG_ERROR("OpenGL: gl%s is not available", #name);              \
    return false;                                                         \
  }
  BRAIN_GL_FUNCTIONS(BRAIN_GL_LOAD)
#undef BRAIN_GL_LOAD
  return true;
}

}  // namespace gl

using namespace gl;

namespace {

const char* kVertexShader = R"(#version 330 core
in vec2 a_pos;
in vec2 a_uv;
in vec4 a_color;
out vec2 v_uv;
out vec4 v_color;
void main() {
  // y is flipped so that clip-space top (+1) lands on row 0 of the target (see gl_device.h).
  gl_Position = vec4(a_pos.x, -a_pos.y, 0.0, 1.0);
  v_uv = a_uv;
  v_color = a_color;
}
)";

// One fragment program per brain::Program, in its order.
const char* kFragmentHeader = R"(#version 330 core
in vec2 v_uv;
in vec4 v_color;
out vec4 o_color;
uniform sampler2D u_tex;
uniform float u_weights[15];
uniform vec2 u_offsets[15];
uniform float u_timer;
vec4 blur15() {
  vec4 c = vec4(0.0);
  for (int i = 0; i < 15; ++i) c += texture(u_tex, v_uv + u_offsets[i]) * u_weights[i];
  return c;
}
)";

const char* kFragmentBodies[] = {
    // Sprite
    "void main() { o_color = texture(u_tex, v_uv) * v_color; }\n",
    // AlphaTest: XNA AlphaTestEffect (NotEqual 0): drop pixels whose 8-bit alpha is 0.
    "void main() { vec4 c = texture(u_tex, v_uv) * v_color; if (c.a * 255.0 < 0.5) discard; o_color = c; }\n",
    // GaussianBlur (effects/gaussian-blur.fx); the effects ignore the vertex colour, like the HLSL.
    "void main() { o_color = blur15(); }\n",
    // GaussianBlurGray
    "void main() { vec4 c = blur15(); float v = (c.r + c.g + c.b) / 3.0; o_color = vec4(v, v, v, c.a); }\n",
    // Water (effects/water-waves.fx)
    "void main() { vec2 uv = v_uv; uv.y += sin(u_timer + uv.x * 200.0) * 0.002; o_color = texture(u_tex, uv); }\n",
};
constexpr u32 PROGRAM_COUNT = sizeof(kFragmentBodies) / sizeof(kFragmentBodies[0]);

struct Prog {
  GLuint id = 0;
  GLint u_tex = -1, u_weights = -1, u_offsets = -1, u_timer = -1;
};

struct Tex {
  GLuint color = 0, fbo = 0, stencil = 0;  // fbo and stencil only for render targets
  u32 width = 0, height = 0;
  bool used = false;
};

}  // namespace

struct GLDevice::Impl {
  Api gl;
  bool ok = false;
  Prog programs[PROGRAM_COUNT];
  GLuint vao = 0, vbo = 0, ibo = 0, white = 0;
  GLuint samplers[4] = {};  // filter * 2 + address
  Array<Tex> textures;      // index 0 = backbuffer
  TextureId target = BACKBUFFER;
  Rectangle viewport;
  bool scissor_on = false;
  Rectangle scissor;
  u32 window_w = 0, window_h = 0;
  void (*present)(void*) = nullptr;
  void* present_user = nullptr;

  GLuint compile(GLenum type, const char* const* parts, i32 count) {
    GLuint s = gl.CreateShader(type);
    gl.ShaderSource(s, count, parts, nullptr);
    gl.CompileShader(s);
    GLint status = 0;
    gl.GetShaderiv(s, COMPILE_STATUS, &status);
    if (!status) {
      char log[1024] = {};
      gl.GetShaderInfoLog(s, sizeof log, nullptr, log);
      BRAIN_LOG_ERROR("OpenGL shader: %s", log);
      gl.DeleteShader(s);
      return 0;
    }
    return s;
  }

  bool build_programs() {
    const char* vs_src[1] = {kVertexShader};
    GLuint vs = compile(VERTEX_SHADER, vs_src, 1);
    if (!vs) return false;
    for (u32 i = 0; i < PROGRAM_COUNT; ++i) {
      const char* fs_src[2] = {kFragmentHeader, kFragmentBodies[i]};
      GLuint fs = compile(FRAGMENT_SHADER, fs_src, 2);
      if (!fs) return false;
      GLuint p = gl.CreateProgram();
      gl.AttachShader(p, vs);
      gl.AttachShader(p, fs);
      gl.BindAttribLocation(p, 0, "a_pos");
      gl.BindAttribLocation(p, 1, "a_uv");
      gl.BindAttribLocation(p, 2, "a_color");
      gl.LinkProgram(p);
      gl.DeleteShader(fs);
      GLint status = 0;
      gl.GetProgramiv(p, LINK_STATUS, &status);
      if (!status) {
        char log[1024] = {};
        gl.GetProgramInfoLog(p, sizeof log, nullptr, log);
        BRAIN_LOG_ERROR("OpenGL program: %s", log);
        return false;
      }
      Prog& pr = programs[i];
      pr.id = p;
      pr.u_tex = gl.GetUniformLocation(p, "u_tex");
      pr.u_weights = gl.GetUniformLocation(p, "u_weights");
      pr.u_offsets = gl.GetUniformLocation(p, "u_offsets");
      pr.u_timer = gl.GetUniformLocation(p, "u_timer");
      gl.UseProgram(p);
      gl.Uniform1i(pr.u_tex, 0);
    }
    gl.DeleteShader(vs);
    return true;
  }

  GLuint new_color_texture(u32 w, u32 h, const u8* rgba) {
    GLuint t = 0;
    gl.GenTextures(1, &t);
    gl.BindTexture(TEXTURE_2D, t);
    gl.PixelStorei(UNPACK_ALIGNMENT, 1);
    gl.TexImage2D(TEXTURE_2D, 0, (GLint)RGBA8, (GLsizei)w, (GLsizei)h, 0, RGBA, UNSIGNED_BYTE, rgba);
    // Filtering and addressing come from the sampler objects; these only make the texture complete.
    gl.TexParameteri(TEXTURE_2D, TEXTURE_MIN_FILTER, (GLint)LINEAR);
    gl.TexParameteri(TEXTURE_2D, TEXTURE_MAG_FILTER, (GLint)LINEAR);
    return t;
  }

  void make_target(Tex& t, bool with_stencil) {
    gl.GenFramebuffers(1, &t.fbo);
    gl.BindFramebuffer(FRAMEBUFFER, t.fbo);
    gl.FramebufferTexture2D(FRAMEBUFFER, COLOR_ATTACHMENT0, TEXTURE_2D, t.color, 0);
    if (with_stencil) {
      // DEPTH24_STENCIL8 is the stencil format every GL 3.3 implementation renders to.
      gl.GenRenderbuffers(1, &t.stencil);
      gl.BindRenderbuffer(RENDERBUFFER, t.stencil);
      gl.RenderbufferStorage(RENDERBUFFER, DEPTH24_STENCIL8, (GLsizei)t.width, (GLsizei)t.height);
      gl.FramebufferRenderbuffer(FRAMEBUFFER, DEPTH_STENCIL_ATTACHMENT, RENDERBUFFER, t.stencil);
    }
    if (gl.CheckFramebufferStatus(FRAMEBUFFER) != FRAMEBUFFER_COMPLETE)
      BRAIN_LOG_ERROR("OpenGL: incomplete framebuffer %ux%u", t.width, t.height);
    gl.BindFramebuffer(FRAMEBUFFER, textures[target].fbo);
  }

  void release(Tex& t) {
    if (t.fbo) gl.DeleteFramebuffers(1, &t.fbo);
    if (t.stencil) gl.DeleteRenderbuffers(1, &t.stencil);
    if (t.color) gl.DeleteTextures(1, &t.color);
    t = Tex();
  }

  // The viewport bounds rasterization (as in Direct3D), so the scissor is always on: the viewport,
  // clipped to the target, intersected with the scissor rectangle when one is set.
  bool apply_viewport_scissor() {
    Tex& t = textures[target];
    gl.Viewport(viewport.x, viewport.y, viewport.width, viewport.height);
    i32 x0 = max(0, viewport.x), y0 = max(0, viewport.y);
    i32 x1 = min((i32)t.width, viewport.right()), y1 = min((i32)t.height, viewport.bottom());
    if (scissor_on) {
      x0 = max(x0, scissor.x); y0 = max(y0, scissor.y);
      x1 = min(x1, scissor.right()); y1 = min(y1, scissor.bottom());
    }
    if (x1 <= x0 || y1 <= y0) return false;
    gl.Scissor(x0, y0, x1 - x0, y1 - y0);
    return true;
  }

  void set_blend(BlendMode b) {
    if (b == BlendMode::Opaque) {
      gl.Disable(BLEND);
      return;
    }
    gl.Enable(BLEND);
    gl.BlendEquation(FUNC_ADD);
    switch (b) {
      case BlendMode::AlphaBlend: gl.BlendFuncSeparate(ONE, ONE_MINUS_SRC_ALPHA, ONE, ONE_MINUS_SRC_ALPHA); break;
      case BlendMode::Additive: gl.BlendFuncSeparate(SRC_ALPHA, ONE, SRC_ALPHA, ONE); break;
      case BlendMode::NonPremultiplied:
        gl.BlendFuncSeparate(SRC_ALPHA, ONE_MINUS_SRC_ALPHA, SRC_ALPHA, ONE_MINUS_SRC_ALPHA);
        break;
      case BlendMode::LightMask:  // dst - src * dst.a
        gl.BlendEquation(FUNC_REVERSE_SUBTRACT);
        gl.BlendFuncSeparate(DST_ALPHA, ONE, DST_ALPHA, ONE);
        break;
      default: break;
    }
  }

  void encode(const DrawState& st, const Vertex* v, u32 vcount, const u16* idx, u32 icount, GLenum prim,
              bool color_write = true) {
    if (vcount == 0 || !ok) return;
    if (!apply_viewport_scissor()) return;
    Tex& t = textures[target];
    const Prog& pr = programs[(u32)st.program < PROGRAM_COUNT ? (u32)st.program : 0];
    gl.UseProgram(pr.id);
    set_blend(st.blend);
    GLboolean cw = color_write ? TRUE_ : FALSE_;
    gl.ColorMask(cw, cw, cw, cw);
    if (t.stencil && st.stencil != StencilMode::Disabled) {
      gl.Enable(STENCIL_TEST);
      gl.StencilMask(0xFF);
      if (st.stencil == StencilMode::Write) {
        gl.StencilFunc(ALWAYS, st.stencil_ref, 0xFF);
        gl.StencilOp(KEEP, KEEP, REPLACE);
      } else {
        gl.StencilFunc(EQUAL, st.stencil_ref, 0xFF);
        gl.StencilOp(KEEP, KEEP, KEEP);
      }
    } else {
      gl.Disable(STENCIL_TEST);
    }
    if (st.cull == Cull::CounterClockwise) {
      // Window coordinates here equal target rows (y down), as in Metal: a sprite clockwise on screen
      // has a positive signed area, which GL calls counter-clockwise. Mirrored sprites are culled.
      gl.Enable(CULL_FACE);
      gl.FrontFace(CCW);
      gl.CullFace(BACK);
    } else {
      gl.Disable(CULL_FACE);
    }
    GLuint tex = white;
    if (st.texture && st.texture < textures.size() && textures[st.texture].used) tex = textures[st.texture].color;
    gl.ActiveTexture(TEXTURE0);
    gl.BindTexture(TEXTURE_2D, tex);
    bool effect = st.program == Program::GaussianBlur || st.program == Program::GaussianBlurGray ||
                  st.program == Program::Water;
    bool point = st.filter == Filter::Point && !effect;  // the effects sample linearly, as their .fx did
    gl.BindSampler(0, samplers[(point ? 2 : 0) + (st.address == Address::Wrap ? 1 : 0)]);
    if (effect) {
      EffectParams zero = {};
      const EffectParams& p = st.params ? *st.params : zero;
      gl.Uniform1fv(pr.u_weights, (GLsizei)BLUR_TAPS, p.weights);
      gl.Uniform2fv(pr.u_offsets, (GLsizei)BLUR_TAPS, &p.offsets[0][0]);
      gl.Uniform1f(pr.u_timer, p.timer);
    }
    gl.BindVertexArray(vao);
    gl.BindBuffer(ARRAY_BUFFER, vbo);
    gl.BufferData(ARRAY_BUFFER, (GLsizeiptr)(vcount * sizeof(Vertex)), v, STREAM_DRAW);  // orphan and refill
    if (idx) {
      gl.BindBuffer(ELEMENT_ARRAY_BUFFER, ibo);
      gl.BufferData(ELEMENT_ARRAY_BUFFER, (GLsizeiptr)(icount * sizeof(u16)), idx, STREAM_DRAW);
      gl.DrawElements(prim, (GLsizei)icount, UNSIGNED_SHORT, nullptr);
    } else {
      gl.DrawArrays(prim, 0, (GLsizei)vcount);
    }
  }
};

GLDevice::GLDevice(GetProc get_proc, u32 width, u32 height) : impl_(new Impl()) {
  Impl& m = *impl_;
  m.textures.push();  // backbuffer
  if (!m.gl.load(get_proc)) return;
  BRAIN_LOG_INFO("OpenGL %s (%s)", (const char*)m.gl.GetString(VERSION), (const char*)m.gl.GetString(RENDERER));
  if (!m.build_programs()) return;
  m.gl.GenVertexArrays(1, &m.vao);
  m.gl.BindVertexArray(m.vao);
  m.gl.GenBuffers(1, &m.vbo);
  m.gl.GenBuffers(1, &m.ibo);
  m.gl.BindBuffer(ARRAY_BUFFER, m.vbo);
  m.gl.EnableVertexAttribArray(0);
  m.gl.VertexAttribPointer(0, 2, FLOAT, FALSE_, sizeof(Vertex), (const void*)offsetof(Vertex, x));
  m.gl.EnableVertexAttribArray(1);
  m.gl.VertexAttribPointer(1, 2, FLOAT, FALSE_, sizeof(Vertex), (const void*)offsetof(Vertex, u));
  m.gl.EnableVertexAttribArray(2);
  m.gl.VertexAttribPointer(2, 4, UNSIGNED_BYTE, TRUE_, sizeof(Vertex), (const void*)offsetof(Vertex, color));
  m.gl.GenSamplers(4, m.samplers);
  for (int f = 0; f < 2; ++f)
    for (int a = 0; a < 2; ++a) {
      GLuint s = m.samplers[f * 2 + a];
      m.gl.SamplerParameteri(s, TEXTURE_MIN_FILTER, (GLint)(f ? NEAREST : LINEAR));
      m.gl.SamplerParameteri(s, TEXTURE_MAG_FILTER, (GLint)(f ? NEAREST : LINEAR));
      m.gl.SamplerParameteri(s, TEXTURE_WRAP_S, (GLint)(a ? REPEAT : CLAMP_TO_EDGE));
      m.gl.SamplerParameteri(s, TEXTURE_WRAP_T, (GLint)(a ? REPEAT : CLAMP_TO_EDGE));
    }
  const u8 white_px[4] = {255, 255, 255, 255};
  m.white = m.new_color_texture(1, 1, white_px);
  m.gl.Disable(DEPTH_TEST);
  m.gl.Enable(SCISSOR_TEST);
  m.ok = true;
  resize_backbuffer(width, height);
}

GLDevice::~GLDevice() {
  Impl& m = *impl_;
  if (m.ok)
    for (Tex& t : m.textures) m.release(t);
  delete impl_;
}

bool GLDevice::ok() const { return impl_->ok; }

void GLDevice::resize_backbuffer(u32 w, u32 h) {
  Impl& m = *impl_;
  if (!m.ok) return;
  Tex& bb = m.textures[0];
  if (bb.used && bb.width == w && bb.height == h) return;
  m.release(bb);
  bb.color = m.new_color_texture(w, h, nullptr);
  bb.width = w;
  bb.height = h;
  bb.used = true;
  m.make_target(bb, true);
  if (!m.window_w) set_window_size(w, h);
  if (m.target == BACKBUFFER) set_render_target(BACKBUFFER);
}

void GLDevice::set_present(void (*present)(void*), void* user) {
  impl_->present = present;
  impl_->present_user = user;
}

void GLDevice::set_window_size(u32 w, u32 h) {
  impl_->window_w = w;
  impl_->window_h = h;
}

TextureId GLDevice::create_texture(u32 w, u32 h, const u8* rgba) {
  Impl& m = *impl_;
  u32 id = 1;
  while (id < m.textures.size() && m.textures[id].used) ++id;
  if (id == m.textures.size()) m.textures.push();
  Tex& t = m.textures[id];
  t = Tex();
  t.width = w;
  t.height = h;
  t.used = true;
  if (m.ok) t.color = m.new_color_texture(w, h, rgba);
  return id;
}

TextureId GLDevice::create_render_target(u32 w, u32 h, bool with_stencil) {
  Impl& m = *impl_;
  TextureId id = create_texture(w, h, nullptr);
  if (m.ok) m.make_target(m.textures[id], with_stencil);
  return id;
}

void GLDevice::update_texture(TextureId id, const u8* rgba) {
  Impl& m = *impl_;
  if (!m.ok || id == BACKBUFFER || id >= m.textures.size() || !m.textures[id].used) return;
  Tex& t = m.textures[id];
  m.gl.BindTexture(TEXTURE_2D, t.color);
  m.gl.PixelStorei(UNPACK_ALIGNMENT, 1);
  m.gl.TexSubImage2D(TEXTURE_2D, 0, 0, 0, (GLsizei)t.width, (GLsizei)t.height, RGBA, UNSIGNED_BYTE, rgba);
}

void GLDevice::destroy_texture(TextureId id) {
  Impl& m = *impl_;
  if (id == BACKBUFFER || id >= m.textures.size()) return;
  if (m.target == id) set_render_target(BACKBUFFER);
  if (m.ok) m.release(m.textures[id]);
  m.textures[id] = Tex();
}

void GLDevice::texture_size(TextureId id, u32& w, u32& h) const {
  w = h = 0;
  if (id < impl_->textures.size() && impl_->textures[id].used) {
    w = impl_->textures[id].width;
    h = impl_->textures[id].height;
  }
}

void GLDevice::begin_frame() {}

void GLDevice::set_render_target(TextureId t) {
  Impl& m = *impl_;
  m.target = (t < m.textures.size() && m.textures[t].used && (t == BACKBUFFER || m.textures[t].fbo)) ? t : BACKBUFFER;
  if (m.ok) m.gl.BindFramebuffer(FRAMEBUFFER, m.textures[m.target].fbo);
  m.viewport = Rectangle(0, 0, (i32)m.textures[m.target].width, (i32)m.textures[m.target].height);
  m.scissor_on = false;
}

void GLDevice::target_size(u32& w, u32& h) const {
  w = impl_->textures[impl_->target].width;
  h = impl_->textures[impl_->target].height;
}

void GLDevice::set_viewport(const Rectangle& r) { impl_->viewport = r; }

void GLDevice::set_scissor(bool enabled, const Rectangle& r) {
  impl_->scissor_on = enabled;
  impl_->scissor = r;
}

void GLDevice::clear(Color color, bool clear_color, bool clear_stencil, u8 stencil_value) {
  // A quad over the viewport (and scissor), like Direct3D 9's Clear and the Metal device: an opaque
  // colour write and/or a stencil replace.
  Impl& m = *impl_;
  if (!clear_color && (!clear_stencil || !m.textures[m.target].stencil)) return;
  Vertex q[4];
  const f32 xs[4] = {-1, 1, -1, 1}, ys[4] = {1, 1, -1, -1};
  for (int i = 0; i < 4; ++i) q[i] = Vertex{xs[i], ys[i], 0, 0, pack_color(color)};
  const u16 idx[6] = {0, 1, 2, 1, 3, 2};
  DrawState st;
  st.blend = BlendMode::Opaque;
  st.cull = Cull::None;
  st.stencil = clear_stencil ? StencilMode::Write : StencilMode::Disabled;
  st.stencil_ref = stencil_value;
  m.encode(st, q, 4, idx, 6, TRIANGLES, clear_color);
}

void GLDevice::draw(const DrawState& st, const Vertex* v, u32 vcount, const u16* idx, u32 icount) {
  impl_->encode(st, v, vcount, idx, icount, TRIANGLES);
}

void GLDevice::draw_lines(const Vertex* v, u32 vcount) {
  DrawState st;
  st.cull = Cull::None;
  impl_->encode(st, v, vcount, nullptr, 0, LINES);
}

void GLDevice::end_frame() {
  // Copies the backbuffer to the window, flipping it: row 0 (the top) goes to the window's top.
  Impl& m = *impl_;
  if (!m.ok) return;
  Tex& bb = m.textures[0];
  m.gl.Disable(SCISSOR_TEST);
  m.gl.BindFramebuffer(READ_FRAMEBUFFER, bb.fbo);
  m.gl.BindFramebuffer(DRAW_FRAMEBUFFER, 0);
  m.gl.BlitFramebuffer(0, 0, (GLint)bb.width, (GLint)bb.height, 0, (GLint)m.window_h, (GLint)m.window_w, 0,
                       COLOR_BUFFER_BIT, NEAREST);
  m.gl.Enable(SCISSOR_TEST);
  if (m.present) m.present(m.present_user);
  m.gl.BindFramebuffer(FRAMEBUFFER, m.textures[m.target].fbo);
}

bool GLDevice::read_pixels(Array<u8>& rgba, u32& w, u32& h) {
  Impl& m = *impl_;
  Tex& t = m.textures[m.target];
  w = t.width;
  h = t.height;
  if (!m.ok) return false;
  rgba.resize(w * h * 4);
  m.gl.BindFramebuffer(FRAMEBUFFER, t.fbo);
  m.gl.PixelStorei(PACK_ALIGNMENT, 1);
  m.gl.ReadPixels(0, 0, (GLsizei)w, (GLsizei)h, RGBA, UNSIGNED_BYTE, rgba.data());  // row 0 = top (see header)
  return true;
}

}  // namespace brain
