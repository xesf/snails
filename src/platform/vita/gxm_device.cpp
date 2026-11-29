#include "gxm_device.h"

#include <psp2/display.h>
#include <psp2/gxm.h>
#include <psp2/io/stat.h>
#include <psp2/kernel/modulemgr.h>
#include <psp2/kernel/sysmem.h>
#include <psp2/shacccg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "core/log.h"

namespace brain {

namespace {

constexpr u32 DISPLAY_BUFFERS = 3;
constexpr u32 DISPLAY_STRIDE = 960;            // pixels; a multiple of 64
constexpr u32 FRAME_POOL_SIZE = 8u << 20;      // vertex and index data per frame
constexpr u32 SCENES_PER_FRAME = 32;           // the backbuffer is resumed after every render-target pass
constexpr u32 SHADER_PATCHER_BUFFER = 64 * 1024, SHADER_PATCHER_USSE = 64 * 1024;

u32 align(u32 v, u32 a) { return (v + a - 1) & ~(a - 1); }

// --- GPU memory -----------------------------------------------------------------------------------

struct GpuBlock {
  SceUID uid = -1;
  void* ptr = nullptr;
  u32 size = 0;
};

// LPDDR (uncached user RW, 4 KiB granularity) or CDRAM (256 KiB granularity), mapped for the GPU.
bool gpu_alloc(GpuBlock& b, u32 size, bool cdram, SceGxmMemoryAttribFlags attr = SCE_GXM_MEMORY_ATTRIB_RW) {
  SceKernelMemBlockType type = cdram ? SCE_KERNEL_MEMBLOCK_TYPE_USER_CDRAM_RW : SCE_KERNEL_MEMBLOCK_TYPE_USER_RW_UNCACHE;
  b.size = align(size, cdram ? 256 * 1024 : 4 * 1024);
  b.uid = sceKernelAllocMemBlock("snails", type, b.size, nullptr);
  if (b.uid < 0 && cdram) return gpu_alloc(b, size, false, attr);  // CDRAM full: fall back to LPDDR
  if (b.uid < 0) {
    BRAIN_LOG_ERROR("GXM: memblock of %u bytes (%s): 0x%08x", b.size, cdram ? "CDRAM" : "LPDDR", (unsigned)b.uid);
    return false;
  }
  sceKernelGetMemBlockBase(b.uid, &b.ptr);
  if (int mrc = sceGxmMapMemory(b.ptr, b.size, attr); mrc < 0) {
    BRAIN_LOG_ERROR("GXM: map of %u bytes: 0x%08x", b.size, (unsigned)mrc);
    sceKernelFreeMemBlock(b.uid);
    b = GpuBlock();
    return false;
  }
  return true;
}

void gpu_free(GpuBlock& b) {
  if (b.uid < 0) return;
  sceGxmUnmapMemory(b.ptr);
  sceKernelFreeMemBlock(b.uid);
  b = GpuBlock();
}

bool usse_alloc(GpuBlock& b, u32 size, bool fragment, u32& offset) {
  b.size = align(size, 4 * 1024);
  b.uid = sceKernelAllocMemBlock("snails_usse", SCE_KERNEL_MEMBLOCK_TYPE_USER_RW_UNCACHE, b.size, nullptr);
  if (b.uid < 0) return false;
  sceKernelGetMemBlockBase(b.uid, &b.ptr);
  return (fragment ? sceGxmMapFragmentUsseMemory(b.ptr, b.size, &offset)
                   : sceGxmMapVertexUsseMemory(b.ptr, b.size, &offset)) >= 0;
}

void* patcher_host_alloc(void*, SceSize size) { return malloc(size); }
void patcher_host_free(void*, void* mem) { free(mem); }

// --- Display queue ----------------------------------------------------------------------------------

struct DisplayData {
  void* address;
};

void display_callback(const void* data) {
  const DisplayData* d = (const DisplayData*)data;
  SceDisplayFrameBuf fb = {};
  fb.size = sizeof fb;
  fb.base = d->address;
  fb.pitch = DISPLAY_STRIDE;
  fb.pixelformat = SCE_DISPLAY_PIXELFORMAT_A8B8G8R8;
  fb.width = GxmDevice::DISPLAY_WIDTH;
  fb.height = GxmDevice::DISPLAY_HEIGHT;
  sceDisplaySetFrameBuf(&fb, SCE_DISPLAY_SETBUF_NEXTFRAME);
  sceDisplayWaitVblankStart();
}

// --- Shaders (CG, compiled at startup) ----------------------------------------------------------------

const char* kVertexShader = R"(
void main(float2 a_pos, float2 a_uv, float4 a_color,
          float4 out v_pos : POSITION, float2 out v_uv : TEXCOORD0, float4 out v_color : TEXCOORD1) {
  v_pos = float4(a_pos, 0.0, 1.0);
  v_uv = a_uv;
  v_color = a_color;
}
)";

// One per brain::Program, in its order. The effects ignore the vertex colour, as the original .fx did.
const char* kFragmentShaders[] = {
    // Sprite
    R"(float4 main(float2 v_uv : TEXCOORD0, float4 v_color : TEXCOORD1, uniform sampler2D tex) : COLOR {
         return tex2D(tex, v_uv) * v_color;
       })",
    // AlphaTest: XNA AlphaTestEffect (NotEqual 0)
    R"(float4 main(float2 v_uv : TEXCOORD0, float4 v_color : TEXCOORD1, uniform sampler2D tex) : COLOR {
         float4 c = tex2D(tex, v_uv) * v_color;
         if (c.a * 255.0 < 0.5) discard;
         return c;
       })",
    // GaussianBlur
    R"(float4 main(float2 v_uv : TEXCOORD0, uniform sampler2D tex, uniform float weights[15],
                   uniform float2 offsets[15]) : COLOR {
         float4 c = float4(0.0, 0.0, 0.0, 0.0);
         for (int i = 0; i < 15; ++i) c += tex2D(tex, v_uv + offsets[i]) * weights[i];
         return c;
       })",
    // GaussianBlurGray
    R"(float4 main(float2 v_uv : TEXCOORD0, uniform sampler2D tex, uniform float weights[15],
                   uniform float2 offsets[15]) : COLOR {
         float4 c = float4(0.0, 0.0, 0.0, 0.0);
         for (int i = 0; i < 15; ++i) c += tex2D(tex, v_uv + offsets[i]) * weights[i];
         float v = (c.r + c.g + c.b) / 3.0;
         return float4(v, v, v, c.a);
       })",
    // Water
    R"(float4 main(float2 v_uv : TEXCOORD0, uniform sampler2D tex, uniform float timer) : COLOR {
         float2 uv = v_uv;
         uv.y += sin(timer + uv.x * 200.0) * 0.002;
         return tex2D(tex, uv);
       })",
};
constexpr u32 PROGRAM_COUNT = sizeof(kFragmentShaders) / sizeof(kFragmentShaders[0]);
constexpr u32 BLEND_COUNT = 5;  // BlendMode values

const char* g_shader_text = nullptr;
SceShaccCgSourceFile g_shader_file;
SceShaccCgSourceFile* shader_open_file(const char*, const SceShaccCgSourceLocation*, const SceShaccCgCompileOptions*,
                                       const char**) {
  g_shader_file.fileName = "<built-in>";
  g_shader_file.text = g_shader_text;
  g_shader_file.size = (SceUInt32)strlen(g_shader_text);
  return &g_shader_file;
}

bool g_shacc_ready = false;

// The compiler is a system module the user installs (libshacccg.suprx); it is only loaded when a shader has to be
// compiled, so a launch with every program cached never touches it.
bool shacc_init() {
  if (g_shacc_ready) return true;
  if (sceKernelLoadStartModule("ur0:data/libshacccg.suprx", 0, nullptr, 0, nullptr, nullptr) < 0) {
    BRAIN_LOG_ERROR("libshacccg.suprx is missing from ur0:data/ (install it as for vitaGL games)");
    return false;
  }
  sceShaccCgSetDefaultAllocator(malloc, free);
  g_shacc_ready = true;
  return true;
}

// Returns a malloc'ed GXP program, or null (logged).
SceGxmProgram* compile_cg(const char* text, bool fragment) {
  if (!shacc_init()) return nullptr;
  g_shader_text = text;
  SceShaccCgCallbackList callbacks;
  sceShaccCgInitializeCallbackList(&callbacks, SCE_SHACCCG_TRIVIAL);
  callbacks.openFile = shader_open_file;
  SceShaccCgCompileOptions options;
  sceShaccCgInitializeCompileOptions(&options);
  options.mainSourceFile = "<built-in>";
  options.targetProfile = fragment ? SCE_SHACCCG_PROFILE_FP : SCE_SHACCCG_PROFILE_VP;
  options.entryFunctionName = "main";
  options.locale = SCE_SHACCCG_ENGLISH;
  options.useFx = 1;
  options.optimizationLevel = 3;
  const SceShaccCgCompileOutput* out = sceShaccCgCompileProgram(&options, &callbacks, 0);
  if (!out || !out->programData) {
    for (i32 i = 0; out && i < out->diagnosticCount; ++i)
      BRAIN_LOG_ERROR("shader: %s", out->diagnostics[i].message);
    if (out) sceShaccCgDestroyCompileOutput(out);
    return nullptr;
  }
  SceGxmProgram* p = (SceGxmProgram*)malloc(out->programSize);
  memcpy(p, out->programData, out->programSize);
  sceShaccCgDestroyCompileOutput(out);
  return p;
}

// Compiling all the programs takes many seconds, so each compiled program is kept in ux0:data/snails/shaders,
// named by a hash of its source, and read back on the next launches.
SceGxmProgram* shader_program(const char* text, bool fragment) {
  u32 h = fragment ? 2166136261u : 16777619u;
  for (const char* c = text; *c; ++c) h = (h ^ (u8)*c) * 16777619u;
  char path[96];
  snprintf(path, sizeof path, "ux0:data/snails/shaders/%08x.gxp", h);
  if (FILE* f = fopen(path, "rb")) {
    fseek(f, 0, SEEK_END);
    long n = ftell(f);
    fseek(f, 0, SEEK_SET);
    if (n > 0) {
      SceGxmProgram* p = (SceGxmProgram*)malloc((size_t)n);
      if (p && fread(p, 1, (size_t)n, f) == (size_t)n && sceGxmProgramCheck(p) >= 0) {
        fclose(f);
        return p;
      }
      free(p);
    }
    fclose(f);
  }
  SceGxmProgram* p = compile_cg(text, fragment);
  if (p) {
    sceIoMkdir("ux0:data/snails", 0777);
    sceIoMkdir("ux0:data/snails/shaders", 0777);
    if (FILE* f = fopen(path, "wb")) {
      fwrite(p, 1, sceGxmProgramGetSize(p), f);
      fclose(f);
    }
  }
  return p;
}

struct Tex {
  GpuBlock mem;
  SceGxmTexture texture;
  u32 width = 0, height = 0, stride = 0;  // stride in pixels
  bool used = false;
  // Render targets
  SceGxmRenderTarget* rt = nullptr;
  SceGxmColorSurface color;
  GpuBlock stencil_mem;
  SceGxmDepthStencilSurface depth_stencil;
  bool has_stencil = false;
};

}  // namespace

struct GxmDevice::Impl {
  bool ok = false;
  const char* error = "";
  SceGxmContext* ctx = nullptr;
  GpuBlock vdm_ring, vertex_ring, fragment_ring, fragment_usse_ring;
  u32 fragment_usse_offset = 0;
  void* host_mem = nullptr;
  // Display
  SceGxmRenderTarget* display_rt = nullptr;
  GpuBlock display_mem[DISPLAY_BUFFERS];
  SceGxmColorSurface display_surface[DISPLAY_BUFFERS];
  SceGxmSyncObject* display_sync[DISPLAY_BUFFERS] = {};
  GpuBlock display_stencil_mem;
  SceGxmDepthStencilSurface display_depth_stencil;
  u32 back = 0, front = 0;
  // Shaders
  SceGxmShaderPatcher* patcher = nullptr;
  GpuBlock patcher_buffer, patcher_vusse, patcher_fusse;
  u32 patcher_vusse_offset = 0, patcher_fusse_offset = 0;
  SceGxmShaderPatcherId vertex_id;
  SceGxmShaderPatcherId fragment_ids[PROGRAM_COUNT];
  const SceGxmProgram* vertex_gxp = nullptr;
  SceGxmVertexProgram* vertex_program = nullptr;
  SceGxmFragmentProgram* fragment_programs[PROGRAM_COUNT][BLEND_COUNT][2] = {};  // [program][blend][color write]
  const SceGxmProgramParameter *u_weights[PROGRAM_COUNT] = {}, *u_offsets[PROGRAM_COUNT] = {},
                               *u_timer[PROGRAM_COUNT] = {};
  // Frame state
  GpuBlock pool[2];
  u32 pool_index = 0, pool_offset = 0;
  Array<Tex> textures;  // index 0 = backbuffer (the display surface)
  TextureId target = BACKBUFFER;
  bool in_scene = false, wrote_texture = false;
  Rectangle viewport;
  bool scissor_on = false;
  Rectangle scissor;
  Tex white;

  void* pool_alloc(u32 size) {
    u32 at = align(pool_offset, 16);
    if (at + size > pool[pool_index].size) {
      BRAIN_LOG_ERROR("GXM: per-frame vertex pool full");
      return nullptr;
    }
    pool_offset = at + size;
    return (u8*)pool[pool_index].ptr + at;
  }

  SceGxmFragmentProgram* fragment_program(Program prog, BlendMode blend, bool color_write) {
    u32 p = (u32)prog < PROGRAM_COUNT ? (u32)prog : 0, b = (u32)blend < BLEND_COUNT ? (u32)blend : 0;
    SceGxmFragmentProgram*& fp = fragment_programs[p][b][color_write ? 1 : 0];
    if (fp) return fp;
    SceGxmBlendInfo bi = {};
    bi.colorMask = color_write ? SCE_GXM_COLOR_MASK_ALL : SCE_GXM_COLOR_MASK_NONE;
    bi.colorFunc = bi.alphaFunc = SCE_GXM_BLEND_FUNC_ADD;
    switch (blend) {
      case BlendMode::Opaque:
        bi.colorFunc = bi.alphaFunc = SCE_GXM_BLEND_FUNC_NONE;
        bi.colorSrc = bi.alphaSrc = SCE_GXM_BLEND_FACTOR_ONE;
        bi.colorDst = bi.alphaDst = SCE_GXM_BLEND_FACTOR_ZERO;
        break;
      case BlendMode::AlphaBlend:
        bi.colorSrc = bi.alphaSrc = SCE_GXM_BLEND_FACTOR_ONE;
        bi.colorDst = bi.alphaDst = SCE_GXM_BLEND_FACTOR_ONE_MINUS_SRC_ALPHA;
        break;
      case BlendMode::Additive:
        bi.colorSrc = bi.alphaSrc = SCE_GXM_BLEND_FACTOR_SRC_ALPHA;
        bi.colorDst = bi.alphaDst = SCE_GXM_BLEND_FACTOR_ONE;
        break;
      case BlendMode::NonPremultiplied:
        bi.colorSrc = bi.alphaSrc = SCE_GXM_BLEND_FACTOR_SRC_ALPHA;
        bi.colorDst = bi.alphaDst = SCE_GXM_BLEND_FACTOR_ONE_MINUS_SRC_ALPHA;
        break;
      case BlendMode::LightMask:  // dst - src * dst.a
        bi.colorFunc = bi.alphaFunc = SCE_GXM_BLEND_FUNC_REVERSE_SUBTRACT;
        bi.colorSrc = bi.alphaSrc = SCE_GXM_BLEND_FACTOR_DST_ALPHA;
        bi.colorDst = bi.alphaDst = SCE_GXM_BLEND_FACTOR_ONE;
        break;
    }
    if (sceGxmShaderPatcherCreateFragmentProgram(patcher, fragment_ids[p], SCE_GXM_OUTPUT_REGISTER_FORMAT_UCHAR4,
                                                 SCE_GXM_MULTISAMPLE_NONE, &bi, vertex_gxp, &fp) < 0) {
      BRAIN_LOG_ERROR("GXM: fragment program %u (blend %u) failed", p, b);
      fp = nullptr;
    }
    return fp;
  }

  bool init_shaders() {
    SceGxmShaderPatcherParams pp = {};
    if (!gpu_alloc(patcher_buffer, SHADER_PATCHER_BUFFER, false, SCE_GXM_MEMORY_ATTRIB_READ) ||
        !usse_alloc(patcher_vusse, SHADER_PATCHER_USSE, false, patcher_vusse_offset) ||
        !usse_alloc(patcher_fusse, SHADER_PATCHER_USSE, true, patcher_fusse_offset)) {
      error = "out of memory for the shader patcher";
      return false;
    }
    pp.hostAllocCallback = patcher_host_alloc;
    pp.hostFreeCallback = patcher_host_free;
    pp.bufferMem = patcher_buffer.ptr;
    pp.bufferMemSize = patcher_buffer.size;
    pp.vertexUsseMem = patcher_vusse.ptr;
    pp.vertexUsseMemSize = patcher_vusse.size;
    pp.vertexUsseOffset = patcher_vusse_offset;
    pp.fragmentUsseMem = patcher_fusse.ptr;
    pp.fragmentUsseMemSize = patcher_fusse.size;
    pp.fragmentUsseOffset = patcher_fusse_offset;
    if (sceGxmShaderPatcherCreate(&pp, &patcher) < 0) {
      error = "sceGxmShaderPatcherCreate failed";
      return false;
    }
    SceGxmProgram* vs = shader_program(kVertexShader, false);
    if (!vs || sceGxmShaderPatcherRegisterProgram(patcher, vs, &vertex_id) < 0) {
      error = "the vertex shader did not compile";
      return false;
    }
    vertex_gxp = sceGxmShaderPatcherGetProgramFromId(vertex_id);
    for (u32 i = 0; i < PROGRAM_COUNT; ++i) {
      SceGxmProgram* fs = shader_program(kFragmentShaders[i], true);
      if (!fs || sceGxmShaderPatcherRegisterProgram(patcher, fs, &fragment_ids[i]) < 0) {
        error = "a fragment shader did not compile";
        return false;
      }
      const SceGxmProgram* gxp = sceGxmShaderPatcherGetProgramFromId(fragment_ids[i]);
      u_weights[i] = sceGxmProgramFindParameterByName(gxp, "weights");
      u_offsets[i] = sceGxmProgramFindParameterByName(gxp, "offsets");
      u_timer[i] = sceGxmProgramFindParameterByName(gxp, "timer");
    }
    if (g_shacc_ready) sceShaccCgReleaseCompiler();
    const SceGxmProgramParameter* a_pos = sceGxmProgramFindParameterByName(vertex_gxp, "a_pos");
    const SceGxmProgramParameter* a_uv = sceGxmProgramFindParameterByName(vertex_gxp, "a_uv");
    const SceGxmProgramParameter* a_color = sceGxmProgramFindParameterByName(vertex_gxp, "a_color");
    SceGxmVertexAttribute attrs[3];
    attrs[0] = {0, (uint16_t)offsetof(Vertex, x), SCE_GXM_ATTRIBUTE_FORMAT_F32, 2,
                (uint16_t)sceGxmProgramParameterGetResourceIndex(a_pos)};
    attrs[1] = {0, (uint16_t)offsetof(Vertex, u), SCE_GXM_ATTRIBUTE_FORMAT_F32, 2,
                (uint16_t)sceGxmProgramParameterGetResourceIndex(a_uv)};
    attrs[2] = {0, (uint16_t)offsetof(Vertex, color), SCE_GXM_ATTRIBUTE_FORMAT_U8N, 4,
                (uint16_t)sceGxmProgramParameterGetResourceIndex(a_color)};
    SceGxmVertexStream stream = {(uint16_t)sizeof(Vertex), SCE_GXM_INDEX_SOURCE_INDEX_16BIT};
    if (sceGxmShaderPatcherCreateVertexProgram(patcher, vertex_id, attrs, 3, &stream, 1, &vertex_program) < 0) {
      error = "sceGxmShaderPatcherCreateVertexProgram failed";
      return false;
    }
    return true;
  }

  bool init_display() {
    SceGxmRenderTargetParams rp = {};
    rp.width = DISPLAY_WIDTH;
    rp.height = DISPLAY_HEIGHT;
    rp.multisampleMode = SCE_GXM_MULTISAMPLE_NONE;
    rp.driverMemBlock = -1;
    // The render target's driver memory grows with the scenes per frame; take the most the device will give.
    int rc = -1;
    for (u32 scenes = SCENES_PER_FRAME; scenes >= 1 && rc < 0; scenes /= 2) {
      rp.scenesPerFrame = (uint16_t)scenes;
      rc = sceGxmCreateRenderTarget(&rp, &display_rt);
      BRAIN_LOG_INFO("GXM: render target with %u scenes per frame: 0x%08x", scenes, (unsigned)rc);
    }
    if (rc < 0) return false;
    for (u32 i = 0; i < DISPLAY_BUFFERS; ++i) {
      if (!gpu_alloc(display_mem[i], DISPLAY_STRIDE * DISPLAY_HEIGHT * 4, true)) {
        BRAIN_LOG_ERROR("GXM: display buffer %u: no memory", i);
        return false;
      }
      memset(display_mem[i].ptr, 0, display_mem[i].size);
      sceGxmColorSurfaceInit(&display_surface[i], SCE_GXM_COLOR_FORMAT_U8U8U8U8_ABGR, SCE_GXM_COLOR_SURFACE_LINEAR,
                             SCE_GXM_COLOR_SURFACE_SCALE_NONE, SCE_GXM_OUTPUT_REGISTER_SIZE_32BIT, DISPLAY_WIDTH,
                             DISPLAY_HEIGHT, DISPLAY_STRIDE, display_mem[i].ptr);
      sceGxmSyncObjectCreate(&display_sync[i]);
    }
    u32 dw = align(DISPLAY_WIDTH, SCE_GXM_TILE_SIZEX), dh = align(DISPLAY_HEIGHT, SCE_GXM_TILE_SIZEY);
    if (!gpu_alloc(display_stencil_mem, dw * dh * 4, false)) {
      BRAIN_LOG_ERROR("GXM: no memory for the display stencil");
      return false;
    }
    sceGxmDepthStencilSurfaceInit(&display_depth_stencil, SCE_GXM_DEPTH_STENCIL_FORMAT_S8D24,
                                  SCE_GXM_DEPTH_STENCIL_SURFACE_LINEAR, dw, display_stencil_mem.ptr, nullptr);
    // Keep the stencil across scenes: the backbuffer's scene is resumed after every render-target pass.
    sceGxmDepthStencilSurfaceSetForceLoadMode(&display_depth_stencil, SCE_GXM_DEPTH_STENCIL_FORCE_LOAD_ENABLED);
    sceGxmDepthStencilSurfaceSetForceStoreMode(&display_depth_stencil, SCE_GXM_DEPTH_STENCIL_FORCE_STORE_ENABLED);
    Tex& bb = textures[0];
    bb.width = DISPLAY_WIDTH;
    bb.height = DISPLAY_HEIGHT;
    bb.stride = DISPLAY_STRIDE;
    bb.used = true;
    bb.has_stencil = true;
    return true;
  }

  bool init() {
    SceGxmInitializeParams ip = {};
    ip.displayQueueMaxPendingCount = DISPLAY_BUFFERS - 1;
    ip.displayQueueCallback = display_callback;
    ip.displayQueueCallbackDataSize = sizeof(DisplayData);
    ip.parameterBufferSize = SCE_GXM_DEFAULT_PARAMETER_BUFFER_SIZE;
    if (sceGxmInitialize(&ip) < 0) {
      error = "sceGxmInitialize failed";
      return false;
    }
    host_mem = malloc(SCE_GXM_MINIMUM_CONTEXT_HOST_MEM_SIZE);
    if (!gpu_alloc(vdm_ring, SCE_GXM_DEFAULT_VDM_RING_BUFFER_SIZE, false, SCE_GXM_MEMORY_ATTRIB_READ) ||
        !gpu_alloc(vertex_ring, SCE_GXM_DEFAULT_VERTEX_RING_BUFFER_SIZE, false, SCE_GXM_MEMORY_ATTRIB_READ) ||
        !gpu_alloc(fragment_ring, SCE_GXM_DEFAULT_FRAGMENT_RING_BUFFER_SIZE, false, SCE_GXM_MEMORY_ATTRIB_READ) ||
        !usse_alloc(fragment_usse_ring, SCE_GXM_DEFAULT_FRAGMENT_USSE_RING_BUFFER_SIZE, true, fragment_usse_offset)) {
      error = "out of memory for the GXM context";
      return false;
    }
    SceGxmContextParams cp = {};
    cp.hostMem = host_mem;
    cp.hostMemSize = SCE_GXM_MINIMUM_CONTEXT_HOST_MEM_SIZE;
    cp.vdmRingBufferMem = vdm_ring.ptr;
    cp.vdmRingBufferMemSize = vdm_ring.size;
    cp.vertexRingBufferMem = vertex_ring.ptr;
    cp.vertexRingBufferMemSize = vertex_ring.size;
    cp.fragmentRingBufferMem = fragment_ring.ptr;
    cp.fragmentRingBufferMemSize = fragment_ring.size;
    cp.fragmentUsseRingBufferMem = fragment_usse_ring.ptr;
    cp.fragmentUsseRingBufferMemSize = fragment_usse_ring.size;
    cp.fragmentUsseRingBufferOffset = fragment_usse_offset;
    if (sceGxmCreateContext(&cp, &ctx) < 0) {
      error = "sceGxmCreateContext failed";
      return false;
    }
    textures.push();  // backbuffer
    if (!init_display()) {
      error = "out of memory for the display buffers";
      return false;
    }
    if (!init_shaders()) return false;
    for (GpuBlock& p : pool)
      if (!gpu_alloc(p, FRAME_POOL_SIZE, false, SCE_GXM_MEMORY_ATTRIB_READ)) {
        error = "out of memory for the vertex pool";
        return false;
      }
    const u8 white_px[4] = {255, 255, 255, 255};
    if (!init_texture(white, 1, 1, white_px)) return false;
    return true;
  }

  bool init_texture(Tex& t, u32 w, u32 h, const u8* rgba, bool render_target = false) {
    // Linear textures need a stride of a multiple of 8 pixels; colour surfaces, of 32.
    t.width = w;
    t.height = h;
    t.stride = align(w, render_target ? 32 : 8);
    // CDRAM (128 MB, in 256 KiB steps) first for anything that fills a step; it falls back to LPDDR, which the
    // newlib heap shares with the app.
    bool big = t.stride * h * 4 >= 256 * 1024;
    if (!gpu_alloc(t.mem, t.stride * h * 4, render_target || big, SCE_GXM_MEMORY_ATTRIB_RW)) {
      BRAIN_LOG_ERROR("GXM: out of memory for a %ux%u texture (%u KB in textures so far)", w, h, texture_kb);
      return false;
    }
    texture_kb += t.mem.size / 1024;
    if (rgba) upload(t, rgba);
    else memset(t.mem.ptr, 0, t.mem.size);
    sceGxmTextureInitLinearStrided(&t.texture, t.mem.ptr, SCE_GXM_TEXTURE_FORMAT_U8U8U8U8_ABGR, w, h, t.stride * 4);
    t.used = true;
    return true;
  }

  static void upload(Tex& t, const u8* rgba) {
    for (u32 y = 0; y < t.height; ++y) memcpy((u8*)t.mem.ptr + y * t.stride * 4, rgba + y * t.width * 4, t.width * 4);
  }

  u32 texture_kb = 0;

  void release(Tex& t) {
    texture_kb -= t.mem.size / 1024;
    if (t.rt) sceGxmDestroyRenderTarget(t.rt);
    gpu_free(t.mem);
    gpu_free(t.stencil_mem);
    t = Tex();
  }

  void end_scene() {
    if (!in_scene) return;
    sceGxmEndScene(ctx, nullptr, nullptr);
    in_scene = false;
  }

  void begin_scene() {
    if (in_scene) return;
    Tex& t = textures[target];
    // Scenes that render into a texture let the following ones wait for them (texture dependency).
    unsigned int flags = SCE_GXM_SCENE_VERTEX_WAIT_FOR_DEPENDENCY;
    if (target == BACKBUFFER) {
      sceGxmBeginScene(ctx, flags, display_rt, nullptr, nullptr, display_sync[back], &display_surface[back],
                       &display_depth_stencil);
    } else {
      flags |= SCE_GXM_SCENE_FRAGMENT_SET_DEPENDENCY;
      sceGxmBeginScene(ctx, flags, t.rt, nullptr, nullptr, nullptr, &t.color,
                       t.has_stencil ? &t.depth_stencil : nullptr);
      wrote_texture = true;
    }
    in_scene = true;
    sceGxmSetFrontDepthFunc(ctx, SCE_GXM_DEPTH_FUNC_ALWAYS);
    sceGxmSetFrontDepthWriteEnable(ctx, SCE_GXM_DEPTH_WRITE_DISABLED);
    sceGxmSetTwoSidedEnable(ctx, SCE_GXM_TWO_SIDED_DISABLED);
    sceGxmSetViewportEnable(ctx, SCE_GXM_VIEWPORT_ENABLED);
  }

  // The viewport bounds rasterization (as in Direct3D), so the region clip is the viewport clipped to
  // the target, intersected with the scissor when one is set.
  bool apply_viewport_scissor() {
    Tex& t = textures[target];
    // Negative y scale: clip-space top (+1) is row 0 (see gxm_device.h).
    sceGxmSetViewport(ctx, viewport.x + viewport.width * 0.5f, viewport.width * 0.5f,
                      viewport.y + viewport.height * 0.5f, -viewport.height * 0.5f, 0.5f, 0.5f);
    i32 x0 = max(0, viewport.x), y0 = max(0, viewport.y);
    i32 x1 = min((i32)t.width, viewport.right()), y1 = min((i32)t.height, viewport.bottom());
    if (scissor_on) {
      x0 = max(x0, scissor.x); y0 = max(y0, scissor.y);
      x1 = min(x1, scissor.right()); y1 = min(y1, scissor.bottom());
    }
    if (x1 <= x0 || y1 <= y0) return false;
    sceGxmSetRegionClip(ctx, SCE_GXM_REGION_CLIP_OUTSIDE, (u32)x0, (u32)y0, (u32)x1 - 1, (u32)y1 - 1);
    return true;
  }

  void encode(const DrawState& st, const Vertex* v, u32 vcount, const u16* idx, u32 icount,
              SceGxmPrimitiveType prim, bool color_write = true) {
    if (!ok || vcount == 0) return;
    begin_scene();
    if (!apply_viewport_scissor()) return;
    Tex& t = textures[target];
    SceGxmFragmentProgram* fp = fragment_program(st.program, st.blend, color_write);
    if (!fp) return;
    sceGxmSetVertexProgram(ctx, vertex_program);
    sceGxmSetFragmentProgram(ctx, fp);
    if (t.has_stencil && st.stencil != StencilMode::Disabled) {
      bool write = st.stencil == StencilMode::Write;
      sceGxmSetFrontStencilFunc(ctx, write ? SCE_GXM_STENCIL_FUNC_ALWAYS : SCE_GXM_STENCIL_FUNC_EQUAL,
                                SCE_GXM_STENCIL_OP_KEEP, SCE_GXM_STENCIL_OP_KEEP,
                                write ? SCE_GXM_STENCIL_OP_REPLACE : SCE_GXM_STENCIL_OP_KEEP, 0xFF, 0xFF);
      sceGxmSetFrontStencilRef(ctx, st.stencil_ref);
    } else {
      sceGxmSetFrontStencilFunc(ctx, SCE_GXM_STENCIL_FUNC_ALWAYS, SCE_GXM_STENCIL_OP_KEEP, SCE_GXM_STENCIL_OP_KEEP,
                                SCE_GXM_STENCIL_OP_KEEP, 0xFF, 0xFF);
    }
    // XNA CullCounterClockwise: triangles counter-clockwise on screen (rows going down) are culled.
    // Hardware check pending: the winding GXM sees under the flipped viewport.
    sceGxmSetCullMode(ctx, st.cull == Cull::CounterClockwise ? SCE_GXM_CULL_CCW : SCE_GXM_CULL_NONE);
    Tex* tex = &white;
    if (st.texture && st.texture < textures.size() && textures[st.texture].used) tex = &textures[st.texture];
    bool effect = st.program == Program::GaussianBlur || st.program == Program::GaussianBlurGray ||
                  st.program == Program::Water;
    bool point = st.filter == Filter::Point && !effect;  // the effects sample linearly, as their .fx did
    SceGxmTexture gt = tex->texture;
    sceGxmTextureSetMinFilter(&gt, point ? SCE_GXM_TEXTURE_FILTER_POINT : SCE_GXM_TEXTURE_FILTER_LINEAR);
    sceGxmTextureSetMagFilter(&gt, point ? SCE_GXM_TEXTURE_FILTER_POINT : SCE_GXM_TEXTURE_FILTER_LINEAR);
    SceGxmTextureAddrMode am = st.address == Address::Wrap ? SCE_GXM_TEXTURE_ADDR_REPEAT : SCE_GXM_TEXTURE_ADDR_CLAMP;
    sceGxmTextureSetUAddrMode(&gt, am);
    sceGxmTextureSetVAddrMode(&gt, am);
    sceGxmSetFragmentTexture(ctx, 0, &gt);
    if (effect) {
      EffectParams zero = {};
      const EffectParams& p = st.params ? *st.params : zero;
      u32 pi = (u32)st.program;
      void* ub = nullptr;
      sceGxmReserveFragmentDefaultUniformBuffer(ctx, &ub);
      if (u_weights[pi]) sceGxmSetUniformDataF(ub, u_weights[pi], 0, BLUR_TAPS, p.weights);
      if (u_offsets[pi]) sceGxmSetUniformDataF(ub, u_offsets[pi], 0, BLUR_TAPS * 2, &p.offsets[0][0]);
      if (u_timer[pi]) sceGxmSetUniformDataF(ub, u_timer[pi], 0, 1, &p.timer);
    }
    void* vdata = pool_alloc(vcount * sizeof(Vertex));
    u32 n = idx ? icount : vcount;
    u16* idata = (u16*)pool_alloc(n * sizeof(u16));
    if (!vdata || !idata) return;
    memcpy(vdata, v, vcount * sizeof(Vertex));
    if (idx) memcpy(idata, idx, icount * sizeof(u16));
    else
      for (u32 i = 0; i < vcount; ++i) idata[i] = (u16)i;
    sceGxmSetVertexStream(ctx, 0, vdata);
    sceGxmDraw(ctx, prim, SCE_GXM_INDEX_FORMAT_U16, idata, n);
  }
};

GxmDevice::GxmDevice() : impl_(new Impl()) { impl_->ok = impl_->init(); }

GxmDevice::~GxmDevice() {
  Impl& m = *impl_;
  if (m.ctx) {
    m.end_scene();
    sceGxmFinish(m.ctx);
  }
  delete impl_;  // the process is ending: the OS reclaims the GPU memory
}

bool GxmDevice::ok() const { return impl_->ok; }
const char* GxmDevice::error() const { return impl_->error; }

TextureId GxmDevice::create_texture(u32 w, u32 h, const u8* rgba) {
  Impl& m = *impl_;
  u32 id = 1;
  while (id < m.textures.size() && m.textures[id].used) ++id;
  if (id == m.textures.size()) m.textures.push();
  Tex& t = m.textures[id];
  t = Tex();
  if (!m.ok || !m.init_texture(t, w, h, rgba)) {
    t.width = w;
    t.height = h;
    t.used = true;  // an empty slot, so ids stay valid
  }
  return id;
}

TextureId GxmDevice::create_render_target(u32 w, u32 h, bool with_stencil) {
  Impl& m = *impl_;
  u32 id = 1;
  while (id < m.textures.size() && m.textures[id].used) ++id;
  if (id == m.textures.size()) m.textures.push();
  Tex& t = m.textures[id];
  t = Tex();
  if (!m.ok || !m.init_texture(t, w, h, nullptr, true)) {
    t.width = w;
    t.height = h;
    t.used = true;
    return id;
  }
  SceGxmRenderTargetParams rp = {};
  rp.width = (uint16_t)w;
  rp.height = (uint16_t)h;
  rp.scenesPerFrame = 1;
  rp.multisampleMode = SCE_GXM_MULTISAMPLE_NONE;
  rp.driverMemBlock = -1;
  sceGxmCreateRenderTarget(&rp, &t.rt);
  sceGxmColorSurfaceInit(&t.color, SCE_GXM_COLOR_FORMAT_U8U8U8U8_ABGR, SCE_GXM_COLOR_SURFACE_LINEAR,
                         SCE_GXM_COLOR_SURFACE_SCALE_NONE, SCE_GXM_OUTPUT_REGISTER_SIZE_32BIT, w, h, t.stride, t.mem.ptr);
  if (with_stencil) {
    u32 sw = align(w, SCE_GXM_TILE_SIZEX), sh = align(h, SCE_GXM_TILE_SIZEY);
    if (gpu_alloc(t.stencil_mem, sw * sh * 4, false)) {
      sceGxmDepthStencilSurfaceInit(&t.depth_stencil, SCE_GXM_DEPTH_STENCIL_FORMAT_S8D24,
                                    SCE_GXM_DEPTH_STENCIL_SURFACE_LINEAR, sw, t.stencil_mem.ptr, nullptr);
      sceGxmDepthStencilSurfaceSetForceLoadMode(&t.depth_stencil, SCE_GXM_DEPTH_STENCIL_FORCE_LOAD_ENABLED);
      sceGxmDepthStencilSurfaceSetForceStoreMode(&t.depth_stencil, SCE_GXM_DEPTH_STENCIL_FORCE_STORE_ENABLED);
      t.has_stencil = true;
    }
  }
  return id;
}

void GxmDevice::update_texture(TextureId id, const u8* rgba) {
  Impl& m = *impl_;
  if (!m.ok || id == BACKBUFFER || id >= m.textures.size() || !m.textures[id].mem.ptr) return;
  // The GPU may still read the old contents: wait for it (textures change only on loads).
  m.end_scene();
  sceGxmFinish(m.ctx);
  Impl::upload(m.textures[id], rgba);
}

void GxmDevice::destroy_texture(TextureId id) {
  Impl& m = *impl_;
  if (id == BACKBUFFER || id >= m.textures.size()) return;
  if (m.target == id) set_render_target(BACKBUFFER);
  if (m.ok) {
    m.end_scene();
    sceGxmFinish(m.ctx);  // no pending draw may sample it
  }
  m.release(m.textures[id]);
}

void GxmDevice::texture_size(TextureId id, u32& w, u32& h) const {
  w = h = 0;
  if (id < impl_->textures.size() && impl_->textures[id].used) {
    w = impl_->textures[id].width;
    h = impl_->textures[id].height;
  }
}

void GxmDevice::begin_frame() {}

void GxmDevice::set_render_target(TextureId t) {
  Impl& m = *impl_;
  m.end_scene();
  m.target = (t < m.textures.size() && m.textures[t].used && (t == BACKBUFFER || m.textures[t].rt)) ? t : BACKBUFFER;
  m.viewport = Rectangle(0, 0, (i32)m.textures[m.target].width, (i32)m.textures[m.target].height);
  m.scissor_on = false;
}

void GxmDevice::target_size(u32& w, u32& h) const {
  w = impl_->textures[impl_->target].width;
  h = impl_->textures[impl_->target].height;
}

void GxmDevice::set_viewport(const Rectangle& r) { impl_->viewport = r; }

void GxmDevice::set_scissor(bool enabled, const Rectangle& r) {
  impl_->scissor_on = enabled;
  impl_->scissor = r;
}

void GxmDevice::clear(Color color, bool clear_color, bool clear_stencil, u8 stencil_value) {
  // A quad over the viewport (and scissor), as on the other backends (Direct3D 9's Clear).
  Impl& m = *impl_;
  if (!clear_color && (!clear_stencil || !m.textures[m.target].has_stencil)) return;
  Vertex q[4];
  const f32 xs[4] = {-1, 1, -1, 1}, ys[4] = {1, 1, -1, -1};
  for (int i = 0; i < 4; ++i) q[i] = Vertex{xs[i], ys[i], 0, 0, pack_color(color)};
  const u16 idx[6] = {0, 1, 2, 1, 3, 2};
  DrawState st;
  st.blend = BlendMode::Opaque;
  st.cull = Cull::None;
  st.stencil = clear_stencil ? StencilMode::Write : StencilMode::Disabled;
  st.stencil_ref = stencil_value;
  m.encode(st, q, 4, idx, 6, SCE_GXM_PRIMITIVE_TRIANGLES, clear_color);
}

void GxmDevice::draw(const DrawState& st, const Vertex* v, u32 vcount, const u16* idx, u32 icount) {
  impl_->encode(st, v, vcount, idx, icount, SCE_GXM_PRIMITIVE_TRIANGLES);
}

void GxmDevice::draw_lines(const Vertex* v, u32 vcount) {
  DrawState st;
  st.cull = Cull::None;
  impl_->encode(st, v, vcount, nullptr, 0, SCE_GXM_PRIMITIVE_LINES);
}

void GxmDevice::end_frame() {
  Impl& m = *impl_;
  if (!m.ok) return;
  if (m.target != BACKBUFFER) set_render_target(BACKBUFFER);
  m.begin_scene();  // a frame that drew nothing still flips
  m.end_scene();
  sceGxmPadHeartbeat(&m.display_surface[m.back], m.display_sync[m.back]);
  DisplayData d = {m.display_mem[m.back].ptr};
  sceGxmDisplayQueueAddEntry(m.display_sync[m.front], m.display_sync[m.back], &d);
  m.front = m.back;
  m.back = (m.back + 1) % DISPLAY_BUFFERS;
  // The vertex pool of this frame is reused two frames later; wait for the GPU so that is safe.
  // (A notification per pool would let the CPU run ahead; measure first, on hardware.)
  sceGxmFinish(m.ctx);
  m.pool_index ^= 1;
  m.pool_offset = 0;
  m.wrote_texture = false;
}

bool GxmDevice::read_pixels(Array<u8>& rgba, u32& w, u32& h) {
  Impl& m = *impl_;
  Tex& t = m.target == BACKBUFFER ? m.textures[0] : m.textures[m.target];
  w = t.width;
  h = t.height;
  if (!m.ok) return false;
  m.end_scene();
  sceGxmFinish(m.ctx);
  const u8* base = m.target == BACKBUFFER ? (const u8*)m.display_mem[m.back].ptr : (const u8*)t.mem.ptr;
  rgba.resize(w * h * 4);
  for (u32 y = 0; y < h; ++y) memcpy(rgba.data() + y * w * 4, base + y * t.stride * 4, w * 4);
  return true;
}

}  // namespace brain
