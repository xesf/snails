// Metal backend for GfxDevice (macOS). Shaders are Metal Shading Language source compiled at startup,
// so no offline shader tools are needed.
//
// The backbuffer is an offscreen RGBA8 texture with a stencil buffer: it behaves like every other
// target (read_pixels, same pixel format as the software renderer) and is copied to the window's
// drawable in end_frame.

#import <Metal/Metal.h>
#import <QuartzCore/CAMetalLayer.h>

#include "metal_device.h"

#include <string.h>

#include "core/log.h"

namespace brain {

namespace {

const char* kShaderSource = R"(
#include <metal_stdlib>
using namespace metal;

struct VertexIn {
  float2 pos [[attribute(0)]];
  float2 uv [[attribute(1)]];
  float4 color [[attribute(2)]];
};
struct VertexOut {
  float4 pos [[position]];
  float2 uv;
  float4 color;
};

vertex VertexOut sprite_vs(VertexIn in [[stage_in]]) {
  VertexOut o;
  o.pos = float4(in.pos, 0.0, 1.0);
  o.uv = in.uv;
  o.color = in.color;
  return o;
}

fragment float4 sprite_fs(VertexOut in [[stage_in]], texture2d<float> tex [[texture(0)]],
                          sampler smp [[sampler(0)]]) {
  return tex.sample(smp, in.uv) * in.color;
}

// XNA AlphaTestEffect (AlphaFunction NotEqual, ReferenceAlpha 0): drop pixels whose 8-bit alpha is 0.
fragment float4 alpha_test_fs(VertexOut in [[stage_in]], texture2d<float> tex [[texture(0)]],
                              sampler smp [[sampler(0)]]) {
  float4 c = tex.sample(smp, in.uv) * in.color;
  if (c.a * 255.0 < 0.5) discard_fragment();
  return c;
}

// Original effects (effects/*.fx). Like the HLSL pixel shaders, they ignore the vertex colour.
// Layout matches brain::EffectParams (packed_float2 keeps offsets right after the weights).
struct EffectParams {
  float weights[15];
  packed_float2 offsets[15];
  float timer;
};

float4 blur15(VertexOut in, texture2d<float> tex, sampler smp, constant EffectParams& p) {
  float4 c = float4(0.0);
  for (int i = 0; i < 15; ++i) c += tex.sample(smp, in.uv + float2(p.offsets[i])) * p.weights[i];
  return c;
}

fragment float4 blur_fs(VertexOut in [[stage_in]], texture2d<float> tex [[texture(0)]], sampler smp [[sampler(0)]],
                        constant EffectParams& p [[buffer(0)]]) {
  return blur15(in, tex, smp, p);
}

fragment float4 blur_gray_fs(VertexOut in [[stage_in]], texture2d<float> tex [[texture(0)]],
                             sampler smp [[sampler(0)]], constant EffectParams& p [[buffer(0)]]) {
  float4 c = blur15(in, tex, smp, p);
  float v = (c.r + c.g + c.b) / 3.0;
  return float4(v, v, v, c.a);
}

fragment float4 water_fs(VertexOut in [[stage_in]], texture2d<float> tex [[texture(0)]], sampler smp [[sampler(0)]],
                         constant EffectParams& p [[buffer(0)]]) {
  float2 uv = in.uv;
  uv.y += sin(p.timer + uv.x * 200.0) * 0.002;
  return tex.sample(smp, uv);
}

// Copies the RGBA backbuffer to the BGRA drawable (the swizzle happens in the pixel format).
struct BlitOut { float4 pos [[position]]; float2 uv; };
vertex BlitOut blit_vs(uint vid [[vertex_id]]) {
  float2 p = float2((vid << 1) & 2, vid & 2);
  BlitOut o;
  o.pos = float4(p * 2.0 - 1.0, 0.0, 1.0);
  o.uv = float2(p.x, 1.0 - p.y);
  return o;
}
fragment float4 blit_fs(BlitOut in [[stage_in]], texture2d<float> tex [[texture(0)]]) {
  constexpr sampler s(filter::nearest, address::clamp_to_edge);
  return tex.sample(s, in.uv);
}
)";

constexpr u32 FRAMES_IN_FLIGHT = 3;
constexpr u32 RING_SIZE = 8u << 20;  // bytes of vertex/index data per frame

struct Tex {
  id<MTLTexture> color = nil;
  id<MTLTexture> stencil = nil;
  u32 width = 0, height = 0;
  bool used = false;
};

}  // namespace

struct MetalDevice::Impl {
  CAMetalLayer* layer = nil;
  id<MTLDevice> device = nil;
  id<MTLCommandQueue> queue = nil;
  id<MTLLibrary> library = nil;
  id<MTLRenderPipelineState> pipelines[5 * 8 * 4] = {};  // see pipeline_index
  id<MTLRenderPipelineState> blit_pipeline = nil;
  id<MTLDepthStencilState> ds_disabled = nil, ds_write = nil, ds_equal = nil;
  id<MTLSamplerState> samplers[4] = {};  // filter * 2 + address
  id<MTLTexture> white = nil;
  id<MTLBuffer> ring[FRAMES_IN_FLIGHT] = {};
  u32 ring_index = 0, ring_offset = 0;
  dispatch_semaphore_t frame_semaphore;

  Array<Tex> textures;  // index 0 = backbuffer
  TextureId target = BACKBUFFER;
  id<MTLCommandBuffer> cmd = nil;
  id<MTLRenderCommandEncoder> enc = nil;
  Rectangle viewport;
  bool scissor_on = false;
  Rectangle scissor;
  bool in_frame = false;

  static u32 pipeline_index(BlendMode b, Program p, bool stencil_attachment, bool color_write) {
    return ((u32)b * 8 + (u32)p) * 4 + (stencil_attachment ? 2 : 0) + (color_write ? 1 : 0);
  }

  id<MTLRenderPipelineState> pipeline(BlendMode b, Program p, bool has_stencil, bool color_write) {
    u32 idx = pipeline_index(b, p, has_stencil, color_write);
    if (pipelines[idx]) return pipelines[idx];
    MTLRenderPipelineDescriptor* d = [[MTLRenderPipelineDescriptor alloc] init];
    d.vertexFunction = [library newFunctionWithName:@"sprite_vs"];
    NSString* fs = @"sprite_fs";
    switch (p) {
      case Program::AlphaTest: fs = @"alpha_test_fs"; break;
      case Program::GaussianBlur: fs = @"blur_fs"; break;
      case Program::GaussianBlurGray: fs = @"blur_gray_fs"; break;
      case Program::Water: fs = @"water_fs"; break;
      default: break;
    }
    d.fragmentFunction = [library newFunctionWithName:fs];
    MTLVertexDescriptor* vd = [MTLVertexDescriptor vertexDescriptor];
    vd.attributes[0].format = MTLVertexFormatFloat2;
    vd.attributes[0].offset = offsetof(Vertex, x);
    vd.attributes[1].format = MTLVertexFormatFloat2;
    vd.attributes[1].offset = offsetof(Vertex, u);
    vd.attributes[2].format = MTLVertexFormatUChar4Normalized;
    vd.attributes[2].offset = offsetof(Vertex, color);
    for (int i = 0; i < 3; ++i) vd.attributes[i].bufferIndex = 0;
    vd.layouts[0].stride = sizeof(Vertex);
    d.vertexDescriptor = vd;
    MTLRenderPipelineColorAttachmentDescriptor* ca = d.colorAttachments[0];
    ca.pixelFormat = MTLPixelFormatRGBA8Unorm;
    ca.writeMask = color_write ? MTLColorWriteMaskAll : MTLColorWriteMaskNone;
    if (b != BlendMode::Opaque) {
      ca.blendingEnabled = YES;
      ca.rgbBlendOperation = ca.alphaBlendOperation = MTLBlendOperationAdd;
      switch (b) {
        case BlendMode::AlphaBlend:
          ca.sourceRGBBlendFactor = ca.sourceAlphaBlendFactor = MTLBlendFactorOne;
          ca.destinationRGBBlendFactor = ca.destinationAlphaBlendFactor = MTLBlendFactorOneMinusSourceAlpha;
          break;
        case BlendMode::Additive:
          ca.sourceRGBBlendFactor = ca.sourceAlphaBlendFactor = MTLBlendFactorSourceAlpha;
          ca.destinationRGBBlendFactor = ca.destinationAlphaBlendFactor = MTLBlendFactorOne;
          break;
        case BlendMode::NonPremultiplied:
          ca.sourceRGBBlendFactor = ca.sourceAlphaBlendFactor = MTLBlendFactorSourceAlpha;
          ca.destinationRGBBlendFactor = ca.destinationAlphaBlendFactor = MTLBlendFactorOneMinusSourceAlpha;
          break;
        case BlendMode::LightMask:
          ca.rgbBlendOperation = ca.alphaBlendOperation = MTLBlendOperationReverseSubtract;
          ca.sourceRGBBlendFactor = ca.sourceAlphaBlendFactor = MTLBlendFactorDestinationAlpha;
          ca.destinationRGBBlendFactor = ca.destinationAlphaBlendFactor = MTLBlendFactorOne;
          break;
        default: break;
      }
    }
    if (has_stencil) d.stencilAttachmentPixelFormat = MTLPixelFormatStencil8;
    NSError* err = nil;
    pipelines[idx] = [device newRenderPipelineStateWithDescriptor:d error:&err];
    if (!pipelines[idx]) BRAIN_LOG_ERROR("Metal pipeline: %s", err.localizedDescription.UTF8String);
    return pipelines[idx];
  }

  id<MTLDepthStencilState> make_ds(MTLCompareFunction cmp, MTLStencilOperation pass) {
    MTLDepthStencilDescriptor* d = [[MTLDepthStencilDescriptor alloc] init];
    MTLStencilDescriptor* s = [[MTLStencilDescriptor alloc] init];
    s.stencilCompareFunction = cmp;
    s.depthStencilPassOperation = pass;
    s.stencilFailureOperation = MTLStencilOperationKeep;
    s.depthFailureOperation = MTLStencilOperationKeep;
    d.frontFaceStencil = s;
    d.backFaceStencil = s;
    return [device newDepthStencilStateWithDescriptor:d];
  }

  id<MTLTexture> new_texture(u32 w, u32 h, MTLPixelFormat fmt, bool render_target) {
    MTLTextureDescriptor* td = [MTLTextureDescriptor texture2DDescriptorWithPixelFormat:fmt width:w height:h mipmapped:NO];
    td.usage = MTLTextureUsageShaderRead | (render_target ? MTLTextureUsageRenderTarget : 0);
    td.storageMode = fmt == MTLPixelFormatStencil8 ? MTLStorageModePrivate : MTLStorageModeManaged;
    return [device newTextureWithDescriptor:td];
  }

  void ensure_frame() {
    if (in_frame) return;
    dispatch_semaphore_wait(frame_semaphore, DISPATCH_TIME_FOREVER);
    ring_index = (ring_index + 1) % FRAMES_IN_FLIGHT;
    ring_offset = 0;
    cmd = [queue commandBuffer];
    dispatch_semaphore_t sem = frame_semaphore;
    [cmd addCompletedHandler:^(id<MTLCommandBuffer>) { dispatch_semaphore_signal(sem); }];
    in_frame = true;
  }

  void ensure_encoder() {
    ensure_frame();
    if (enc) return;
    Tex& t = textures[target];
    MTLRenderPassDescriptor* rp = [MTLRenderPassDescriptor renderPassDescriptor];
    rp.colorAttachments[0].texture = t.color;
    rp.colorAttachments[0].loadAction = MTLLoadActionLoad;
    rp.colorAttachments[0].storeAction = MTLStoreActionStore;
    if (t.stencil) {
      rp.stencilAttachment.texture = t.stencil;
      rp.stencilAttachment.loadAction = MTLLoadActionLoad;
      rp.stencilAttachment.storeAction = MTLStoreActionStore;
    }
    enc = [cmd renderCommandEncoderWithDescriptor:rp];
    apply_viewport_scissor();
  }

  void end_encoder() {
    if (enc) {
      [enc endEncoding];
      enc = nil;
    }
  }

  void apply_viewport_scissor() {
    if (!enc) return;
    Tex& t = textures[target];
    MTLViewport vp = {(double)viewport.x, (double)viewport.y, (double)viewport.width, (double)viewport.height, 0.0, 1.0};
    [enc setViewport:vp];
    // Metal needs the scissor inside the target; the viewport also bounds rasterization like D3D.
    i32 x0 = max(0, viewport.x), y0 = max(0, viewport.y);
    i32 x1 = min((i32)t.width, viewport.right()), y1 = min((i32)t.height, viewport.bottom());
    if (scissor_on) {
      x0 = max(x0, scissor.x); y0 = max(y0, scissor.y);
      x1 = min(x1, scissor.right()); y1 = min(y1, scissor.bottom());
    }
    if (x1 < x0) x1 = x0;
    if (y1 < y0) y1 = y0;
    MTLScissorRect sr = {(NSUInteger)x0, (NSUInteger)y0, (NSUInteger)(x1 - x0), (NSUInteger)(y1 - y0)};
    [enc setScissorRect:sr];
  }

  // Copies vertex/index data into this frame's ring buffer; returns the offset.
  bool upload(const void* data, u32 size, u32& offset) {
    u32 aligned = (ring_offset + 255) & ~255u;
    if (aligned + size > RING_SIZE) {
      BRAIN_LOG_ERROR("Metal: per-frame vertex ring buffer full");
      return false;
    }
    memcpy((u8*)ring[ring_index].contents + aligned, data, size);
    offset = aligned;
    ring_offset = aligned + size;
    return true;
  }

  bool zero_area() {
    Tex& t = textures[target];
    i32 x0 = max(0, viewport.x), y0 = max(0, viewport.y);
    i32 x1 = min((i32)t.width, viewport.right()), y1 = min((i32)t.height, viewport.bottom());
    if (scissor_on) {
      x0 = max(x0, scissor.x); y0 = max(y0, scissor.y);
      x1 = min(x1, scissor.right()); y1 = min(y1, scissor.bottom());
    }
    return x1 <= x0 || y1 <= y0;
  }

  void encode(const DrawState& st, const Vertex* v, u32 vcount, const u16* idx, u32 icount, MTLPrimitiveType prim,
              bool color_write = true) {
    if (vcount == 0 || zero_area()) return;
    ensure_encoder();
    Tex& t = textures[target];
    u32 voff, ioff = 0;
    if (!upload(v, vcount * sizeof(Vertex), voff)) return;
    if (idx && !upload(idx, icount * sizeof(u16), ioff)) return;
    [enc setRenderPipelineState:pipeline(st.blend, st.program, t.stencil != nil, color_write)];
    if (t.stencil) {
      [enc setDepthStencilState:st.stencil == StencilMode::Write ? ds_write
                                : st.stencil == StencilMode::Equal ? ds_equal : ds_disabled];
      [enc setStencilReferenceValue:st.stencil_ref];
    }
    [enc setCullMode:st.cull == Cull::CounterClockwise ? MTLCullModeBack : MTLCullModeNone];
    // Metal judges winding in window coordinates (y down), like the screen: a normal sprite (clockwise
    // on screen) is front-facing; a mirrored one is culled, as with XNA's CullCounterClockwise.
    [enc setFrontFacingWinding:MTLWindingClockwise];
    id<MTLTexture> tex = white;
    if (st.texture && st.texture < textures.size() && textures[st.texture].used) tex = textures[st.texture].color;
    [enc setFragmentTexture:tex atIndex:0];
    // The effect programs sample with linear filtering (their sampler_state), keeping the address mode.
    bool effect = st.program == Program::GaussianBlur || st.program == Program::GaussianBlurGray ||
                  st.program == Program::Water;
    bool point = st.filter == Filter::Point && !effect;
    [enc setFragmentSamplerState:samplers[(point ? 2 : 0) + (st.address == Address::Wrap ? 1 : 0)] atIndex:0];
    if (effect) {
      EffectParams zero = {};
      [enc setFragmentBytes:st.params ? st.params : &zero length:sizeof(EffectParams) atIndex:0];
    }
    [enc setVertexBuffer:ring[ring_index] offset:voff atIndex:0];
    if (idx)
      [enc drawIndexedPrimitives:prim indexCount:icount indexType:MTLIndexTypeUInt16 indexBuffer:ring[ring_index]
               indexBufferOffset:ioff];
    else
      [enc drawPrimitives:prim vertexStart:0 vertexCount:vcount];
  }
};

MetalDevice::MetalDevice(void* metal_layer, u32 width, u32 height) : impl_(new Impl()) {
  Impl& m = *impl_;
  m.layer = (__bridge CAMetalLayer*)metal_layer;
  m.device = m.layer.device ? m.layer.device : MTLCreateSystemDefaultDevice();
  m.layer.device = m.device;
  m.layer.pixelFormat = MTLPixelFormatBGRA8Unorm;
  m.layer.framebufferOnly = YES;
  m.queue = [m.device newCommandQueue];
  NSError* err = nil;
  m.library = [m.device newLibraryWithSource:[NSString stringWithUTF8String:kShaderSource] options:nil error:&err];
  if (!m.library) BRAIN_LOG_ERROR("Metal shaders: %s", err.localizedDescription.UTF8String);

  MTLRenderPipelineDescriptor* bd = [[MTLRenderPipelineDescriptor alloc] init];
  bd.vertexFunction = [m.library newFunctionWithName:@"blit_vs"];
  bd.fragmentFunction = [m.library newFunctionWithName:@"blit_fs"];
  bd.colorAttachments[0].pixelFormat = MTLPixelFormatBGRA8Unorm;
  m.blit_pipeline = [m.device newRenderPipelineStateWithDescriptor:bd error:&err];

  m.ds_disabled = m.make_ds(MTLCompareFunctionAlways, MTLStencilOperationKeep);
  m.ds_write = m.make_ds(MTLCompareFunctionAlways, MTLStencilOperationReplace);
  m.ds_equal = m.make_ds(MTLCompareFunctionEqual, MTLStencilOperationKeep);
  for (int f = 0; f < 2; ++f)
    for (int a = 0; a < 2; ++a) {
      MTLSamplerDescriptor* sd = [[MTLSamplerDescriptor alloc] init];
      sd.minFilter = sd.magFilter = f ? MTLSamplerMinMagFilterNearest : MTLSamplerMinMagFilterLinear;
      sd.sAddressMode = sd.tAddressMode = a ? MTLSamplerAddressModeRepeat : MTLSamplerAddressModeClampToEdge;
      m.samplers[f * 2 + a] = [m.device newSamplerStateWithDescriptor:sd];
    }
  m.white = m.new_texture(1, 1, MTLPixelFormatRGBA8Unorm, false);
  const u8 white_px[4] = {255, 255, 255, 255};
  [m.white replaceRegion:MTLRegionMake2D(0, 0, 1, 1) mipmapLevel:0 withBytes:white_px bytesPerRow:4];
  for (u32 i = 0; i < FRAMES_IN_FLIGHT; ++i)
    m.ring[i] = [m.device newBufferWithLength:RING_SIZE options:MTLResourceStorageModeShared];
  m.frame_semaphore = dispatch_semaphore_create(FRAMES_IN_FLIGHT);

  m.textures.push();  // backbuffer
  resize_backbuffer(width, height);
}

MetalDevice::~MetalDevice() {
  Impl& m = *impl_;
  m.end_encoder();
  if (m.cmd) {
    [m.cmd commit];
    [m.cmd waitUntilCompleted];
  }
  delete impl_;
}

void MetalDevice::resize_backbuffer(u32 w, u32 h) {
  Impl& m = *impl_;
  Tex& bb = m.textures[0];
  if (bb.used && bb.width == w && bb.height == h) return;
  m.end_encoder();
  bb.color = m.new_texture(w, h, MTLPixelFormatRGBA8Unorm, true);
  bb.stencil = m.new_texture(w, h, MTLPixelFormatStencil8, true);
  bb.width = w;
  bb.height = h;
  bb.used = true;
  m.layer.drawableSize = CGSizeMake(w, h);
  if (m.target == BACKBUFFER) set_render_target(BACKBUFFER);
}

TextureId MetalDevice::create_texture(u32 w, u32 h, const u8* rgba) {
  Impl& m = *impl_;
  u32 id = 1;
  while (id < m.textures.size() && m.textures[id].used) ++id;
  if (id == m.textures.size()) m.textures.push();
  Tex& t = m.textures[id];
  t = Tex();
  t.color = m.new_texture(w, h, MTLPixelFormatRGBA8Unorm, false);
  t.width = w;
  t.height = h;
  t.used = true;
  if (rgba) update_texture(id, rgba);
  return id;
}

TextureId MetalDevice::create_render_target(u32 w, u32 h, bool with_stencil) {
  Impl& m = *impl_;
  TextureId id = create_texture(w, h, nullptr);
  m.textures[id].color = m.new_texture(w, h, MTLPixelFormatRGBA8Unorm, true);
  if (with_stencil) m.textures[id].stencil = m.new_texture(w, h, MTLPixelFormatStencil8, true);
  return id;
}

void MetalDevice::update_texture(TextureId id, const u8* rgba) {
  Impl& m = *impl_;
  if (id == BACKBUFFER || id >= m.textures.size() || !m.textures[id].used) return;
  Tex& t = m.textures[id];
  [t.color replaceRegion:MTLRegionMake2D(0, 0, t.width, t.height) mipmapLevel:0 withBytes:rgba bytesPerRow:t.width * 4];
}

void MetalDevice::destroy_texture(TextureId id) {
  Impl& m = *impl_;
  if (id == BACKBUFFER || id >= m.textures.size()) return;
  if (m.target == id) set_render_target(BACKBUFFER);
  m.textures[id] = Tex();
}

void MetalDevice::texture_size(TextureId id, u32& w, u32& h) const {
  w = h = 0;
  if (id < impl_->textures.size() && impl_->textures[id].used) {
    w = impl_->textures[id].width;
    h = impl_->textures[id].height;
  }
}

void MetalDevice::begin_frame() { impl_->ensure_frame(); }

void MetalDevice::set_render_target(TextureId t) {
  Impl& m = *impl_;
  m.end_encoder();
  m.target = (t < m.textures.size() && m.textures[t].used) ? t : BACKBUFFER;
  m.viewport = Rectangle(0, 0, (i32)m.textures[m.target].width, (i32)m.textures[m.target].height);
  m.scissor_on = false;
}

void MetalDevice::target_size(u32& w, u32& h) const {
  w = impl_->textures[impl_->target].width;
  h = impl_->textures[impl_->target].height;
}

void MetalDevice::set_viewport(const Rectangle& r) {
  impl_->viewport = r;
  impl_->apply_viewport_scissor();
}

void MetalDevice::set_scissor(bool enabled, const Rectangle& r) {
  impl_->scissor_on = enabled;
  impl_->scissor = r;
  impl_->apply_viewport_scissor();
}

void MetalDevice::clear(Color color, bool clear_color, bool clear_stencil, u8 stencil_value) {
  // A quad over the viewport (and scissor), like Direct3D 9's Clear: opaque colour write and/or
  // stencil replace.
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
  m.encode(st, q, 4, idx, 6, MTLPrimitiveTypeTriangle, clear_color);
}

void MetalDevice::draw(const DrawState& st, const Vertex* v, u32 vcount, const u16* idx, u32 icount) {
  impl_->encode(st, v, vcount, idx, icount, MTLPrimitiveTypeTriangle);
}

void MetalDevice::draw_lines(const Vertex* v, u32 vcount) {
  DrawState st;
  st.cull = Cull::None;
  impl_->encode(st, v, vcount, nullptr, 0, MTLPrimitiveTypeLine);
}

void MetalDevice::end_frame() {
  Impl& m = *impl_;
  m.ensure_frame();
  m.end_encoder();
  id<CAMetalDrawable> drawable = [m.layer nextDrawable];
  if (drawable) {
    MTLRenderPassDescriptor* rp = [MTLRenderPassDescriptor renderPassDescriptor];
    rp.colorAttachments[0].texture = drawable.texture;
    rp.colorAttachments[0].loadAction = MTLLoadActionDontCare;
    rp.colorAttachments[0].storeAction = MTLStoreActionStore;
    id<MTLRenderCommandEncoder> e = [m.cmd renderCommandEncoderWithDescriptor:rp];
    [e setRenderPipelineState:m.blit_pipeline];
    [e setFragmentTexture:m.textures[0].color atIndex:0];
    [e drawPrimitives:MTLPrimitiveTypeTriangle vertexStart:0 vertexCount:3];
    [e endEncoding];
    [m.cmd presentDrawable:drawable];
  }
  [m.cmd commit];
  m.cmd = nil;
  m.in_frame = false;
}

bool MetalDevice::read_pixels(Array<u8>& rgba, u32& w, u32& h) {
  Impl& m = *impl_;
  Tex& t = m.textures[m.target];
  w = t.width;
  h = t.height;
  m.ensure_frame();
  m.end_encoder();
  id<MTLBlitCommandEncoder> blit = [m.cmd blitCommandEncoder];
  [blit synchronizeResource:t.color];
  [blit endEncoding];
  [m.cmd commit];
  [m.cmd waitUntilCompleted];
  m.cmd = nil;
  m.in_frame = false;
  rgba.resize(w * h * 4);
  [t.color getBytes:rgba.data() bytesPerRow:w * 4 fromRegion:MTLRegionMake2D(0, 0, w, h) mipmapLevel:0];
  return true;
}

}  // namespace brain
