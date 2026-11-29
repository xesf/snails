#pragma once
// The OpenGL 3.3 core functions and constants the GL device uses, loaded at runtime through the
// platform's GetProcAddress (glXGetProcAddress, eglGetProcAddress, ...): no GL headers or import
// libraries are needed to build.

#include <stddef.h>

namespace brain {
namespace gl {

typedef unsigned int GLenum;
typedef unsigned int GLuint;
typedef int GLint;
typedef int GLsizei;
typedef unsigned char GLboolean;
typedef unsigned int GLbitfield;
typedef float GLfloat;
typedef char GLchar;
typedef ptrdiff_t GLsizeiptr;
typedef ptrdiff_t GLintptr;

enum : GLenum {
  FALSE_ = 0, TRUE_ = 1,
  ZERO = 0, ONE = 1,
  POINTS = 0x0000, LINES = 0x0001, TRIANGLES = 0x0004,
  FRONT = 0x0404, BACK = 0x0405, CW = 0x0900, CCW = 0x0901,
  CULL_FACE = 0x0B44, STENCIL_TEST = 0x0B90, BLEND = 0x0BE2, SCISSOR_TEST = 0x0C11, DEPTH_TEST = 0x0B71,
  TEXTURE_2D = 0x0DE1, UNSIGNED_BYTE = 0x1401, UNSIGNED_SHORT = 0x1403, FLOAT = 0x1406,
  RGBA = 0x1908, RGBA8 = 0x8058,
  NEAREST = 0x2600, LINEAR = 0x2601,
  TEXTURE_MAG_FILTER = 0x2800, TEXTURE_MIN_FILTER = 0x2801, TEXTURE_WRAP_S = 0x2802, TEXTURE_WRAP_T = 0x2803,
  REPEAT = 0x2901, CLAMP_TO_EDGE = 0x812F,
  SRC_ALPHA = 0x0302, ONE_MINUS_SRC_ALPHA = 0x0303, DST_ALPHA = 0x0304,
  FUNC_ADD = 0x8006, FUNC_REVERSE_SUBTRACT = 0x800B,
  ALWAYS = 0x0207, EQUAL = 0x0202, KEEP = 0x1E00, REPLACE = 0x1E01,
  COLOR_BUFFER_BIT = 0x4000, STENCIL_BUFFER_BIT = 0x0400, DEPTH_BUFFER_BIT = 0x0100,
  TEXTURE0 = 0x84C0,
  ARRAY_BUFFER = 0x8892, ELEMENT_ARRAY_BUFFER = 0x8893, STREAM_DRAW = 0x88E0,
  FRAGMENT_SHADER = 0x8B30, VERTEX_SHADER = 0x8B31, COMPILE_STATUS = 0x8B81, LINK_STATUS = 0x8B82,
  INFO_LOG_LENGTH = 0x8B84,
  FRAMEBUFFER = 0x8D40, READ_FRAMEBUFFER = 0x8CA8, DRAW_FRAMEBUFFER = 0x8CA9, RENDERBUFFER = 0x8D41,
  COLOR_ATTACHMENT0 = 0x8CE0, STENCIL_ATTACHMENT = 0x8D20, DEPTH_STENCIL_ATTACHMENT = 0x821A,
  DEPTH24_STENCIL8 = 0x88F0, FRAMEBUFFER_COMPLETE = 0x8CD5,
  PACK_ALIGNMENT = 0x0D05, UNPACK_ALIGNMENT = 0x0CF5,
  VERSION = 0x1F02, RENDERER = 0x1F01,
};

// X(return type, name, parameters)
#define BRAIN_GL_FUNCTIONS(X)                                                                              \
  X(void, Enable, (GLenum cap))                                                                            \
  X(void, Disable, (GLenum cap))                                                                           \
  X(void, Viewport, (GLint x, GLint y, GLsizei w, GLsizei h))                                              \
  X(void, Scissor, (GLint x, GLint y, GLsizei w, GLsizei h))                                               \
  X(void, ClearColor, (GLfloat r, GLfloat g, GLfloat b, GLfloat a))                                        \
  X(void, ClearStencil, (GLint s))                                                                         \
  X(void, Clear, (GLbitfield mask))                                                                        \
  X(void, ColorMask, (GLboolean r, GLboolean g, GLboolean b, GLboolean a))                                 \
  X(void, BlendFuncSeparate, (GLenum sc, GLenum dc, GLenum sa, GLenum da))                                 \
  X(void, BlendEquation, (GLenum mode))                                                                    \
  X(void, StencilFunc, (GLenum func, GLint ref, GLuint mask))                                              \
  X(void, StencilOp, (GLenum fail, GLenum zfail, GLenum zpass))                                            \
  X(void, StencilMask, (GLuint mask))                                                                      \
  X(void, CullFace, (GLenum mode))                                                                         \
  X(void, FrontFace, (GLenum mode))                                                                        \
  X(void, PixelStorei, (GLenum pname, GLint param))                                                        \
  X(void, ReadPixels, (GLint x, GLint y, GLsizei w, GLsizei h, GLenum fmt, GLenum type, void* data))       \
  X(void, Finish, (void))                                                                                  \
  X(const unsigned char*, GetString, (GLenum name))                                                        \
  X(void, GenTextures, (GLsizei n, GLuint* t))                                                             \
  X(void, DeleteTextures, (GLsizei n, const GLuint* t))                                                    \
  X(void, BindTexture, (GLenum target, GLuint t))                                                          \
  X(void, ActiveTexture, (GLenum unit))                                                                    \
  X(void, TexImage2D, (GLenum target, GLint level, GLint ifmt, GLsizei w, GLsizei h, GLint border,         \
                       GLenum fmt, GLenum type, const void* data))                                         \
  X(void, TexSubImage2D, (GLenum target, GLint level, GLint x, GLint y, GLsizei w, GLsizei h, GLenum fmt,  \
                          GLenum type, const void* data))                                                  \
  X(void, TexParameteri, (GLenum target, GLenum pname, GLint param))                                       \
  X(void, GenSamplers, (GLsizei n, GLuint* s))                                                             \
  X(void, SamplerParameteri, (GLuint s, GLenum pname, GLint param))                                        \
  X(void, BindSampler, (GLuint unit, GLuint s))                                                            \
  X(void, GenBuffers, (GLsizei n, GLuint* b))                                                              \
  X(void, BindBuffer, (GLenum target, GLuint b))                                                           \
  X(void, BufferData, (GLenum target, GLsizeiptr size, const void* data, GLenum usage))                    \
  X(void, GenVertexArrays, (GLsizei n, GLuint* a))                                                         \
  X(void, BindVertexArray, (GLuint a))                                                                     \
  X(void, EnableVertexAttribArray, (GLuint i))                                                             \
  X(void, VertexAttribPointer, (GLuint i, GLint size, GLenum type, GLboolean norm, GLsizei stride,         \
                                const void* ptr))                                                          \
  X(void, DrawArrays, (GLenum mode, GLint first, GLsizei count))                                           \
  X(void, DrawElements, (GLenum mode, GLsizei count, GLenum type, const void* indices))                    \
  X(GLuint, CreateShader, (GLenum type))                                                                   \
  X(void, ShaderSource, (GLuint s, GLsizei n, const GLchar* const* src, const GLint* len))                 \
  X(void, CompileShader, (GLuint s))                                                                       \
  X(void, GetShaderiv, (GLuint s, GLenum pname, GLint* v))                                                 \
  X(void, GetShaderInfoLog, (GLuint s, GLsizei max, GLsizei* len, GLchar* log))                            \
  X(void, DeleteShader, (GLuint s))                                                                        \
  X(GLuint, CreateProgram, (void))                                                                         \
  X(void, AttachShader, (GLuint p, GLuint s))                                                              \
  X(void, BindAttribLocation, (GLuint p, GLuint i, const GLchar* name))                                    \
  X(void, LinkProgram, (GLuint p))                                                                         \
  X(void, GetProgramiv, (GLuint p, GLenum pname, GLint* v))                                                \
  X(void, GetProgramInfoLog, (GLuint p, GLsizei max, GLsizei* len, GLchar* log))                           \
  X(void, UseProgram, (GLuint p))                                                                          \
  X(GLint, GetUniformLocation, (GLuint p, const GLchar* name))                                             \
  X(void, Uniform1i, (GLint loc, GLint v))                                                                 \
  X(void, Uniform1f, (GLint loc, GLfloat v))                                                               \
  X(void, Uniform1fv, (GLint loc, GLsizei n, const GLfloat* v))                                            \
  X(void, Uniform2fv, (GLint loc, GLsizei n, const GLfloat* v))                                            \
  X(void, GenFramebuffers, (GLsizei n, GLuint* f))                                                         \
  X(void, DeleteFramebuffers, (GLsizei n, const GLuint* f))                                                \
  X(void, BindFramebuffer, (GLenum target, GLuint f))                                                      \
  X(void, FramebufferTexture2D, (GLenum target, GLenum att, GLenum textarget, GLuint t, GLint level))      \
  X(GLenum, CheckFramebufferStatus, (GLenum target))                                                       \
  X(void, GenRenderbuffers, (GLsizei n, GLuint* r))                                                        \
  X(void, DeleteRenderbuffers, (GLsizei n, const GLuint* r))                                               \
  X(void, BindRenderbuffer, (GLenum target, GLuint r))                                                     \
  X(void, RenderbufferStorage, (GLenum target, GLenum fmt, GLsizei w, GLsizei h))                          \
  X(void, FramebufferRenderbuffer, (GLenum target, GLenum att, GLenum rbtarget, GLuint r))                 \
  X(void, BlitFramebuffer, (GLint sx0, GLint sy0, GLint sx1, GLint sy1, GLint dx0, GLint dy0, GLint dx1,   \
                            GLint dy1, GLbitfield mask, GLenum filter))

struct Api {
#define BRAIN_GL_DECLARE(ret, name, params) ret(*name) params = nullptr;
  BRAIN_GL_FUNCTIONS(BRAIN_GL_DECLARE)
#undef BRAIN_GL_DECLARE
  // Loads every function; returns false (and logs the first missing one) if any is absent.
  bool load(void* (*get_proc)(const char* name));
};

}  // namespace gl
}  // namespace brain
