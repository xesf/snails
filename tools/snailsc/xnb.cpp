#include "xnb.h"

#include <string.h>

using namespace brain;

namespace snailsc {

namespace {

struct Reader {
  const u8* p;
  u32 n;
  u32 pos = 0;
  bool ok = true;

  bool need(u32 k) { if (!ok || pos + k > n) ok = false; return ok; }
  u8 u8v() { return need(1) ? p[pos++] : 0; }
  u32 u32v() {
    if (!need(4)) return 0;
    u32 v = (u32)p[pos] | ((u32)p[pos + 1] << 8) | ((u32)p[pos + 2] << 16) | ((u32)p[pos + 3] << 24);
    pos += 4;
    return v;
  }
  i32 i32v() { return (i32)u32v(); }
  f32 f32v() { u32 b = u32v(); f32 f; memcpy(&f, &b, 4); return f; }
  u32 v7() {
    u32 v = 0, sh = 0;
    for (;;) {
      u8 c = u8v();
      if (!ok || sh > 28) { ok = false; return 0; }
      v |= (u32)(c & 0x7F) << sh;
      sh += 7;
      if (!(c & 0x80)) return v;
    }
  }
  String str() {
    u32 len = v7();
    if (!need(len)) return String();
    String s((const char*)p + pos, len);
    pos += len;
    return s;
  }
  u32 utf8_char() {
    u8 b0 = u8v();
    if (b0 < 0x80) return b0;
    int extra = (b0 & 0xE0) == 0xC0 ? 1 : (b0 & 0xF0) == 0xE0 ? 2 : 3;
    u32 cp = b0 & (0x3F >> extra);
    for (int i = 0; i < extra; ++i) cp = (cp << 6) | (u8v() & 0x3Fu);
    return cp;
  }
  Rectangle rect() {
    i32 x = i32v(), y = i32v(), w = i32v(), h = i32v();
    return Rectangle(x, y, w, h);
  }
};

bool fail(String* e, const String& m) { if (e) *e = m; return false; }

// DXT3 (BC2): explicit 4-bit alpha + a DXT1 colour block (always 4-colour mode).
void decode_dxt3(const u8* src, u32 w, u32 h, u8* rgba) {
  for (u32 by = 0; by < (h + 3) / 4; ++by)
    for (u32 bx = 0; bx < (w + 3) / 4; ++bx, src += 16) {
      u16 c0 = (u16)(src[8] | (src[9] << 8)), c1 = (u16)(src[10] | (src[11] << 8));
      u8 pal[4][3];
      auto expand = [](u16 c, u8* o) {
        o[0] = (u8)(((c >> 11) & 31) * 255 / 31);
        o[1] = (u8)(((c >> 5) & 63) * 255 / 63);
        o[2] = (u8)((c & 31) * 255 / 31);
      };
      expand(c0, pal[0]);
      expand(c1, pal[1]);
      for (int k = 0; k < 3; ++k) {
        pal[2][k] = (u8)((2 * pal[0][k] + pal[1][k]) / 3);
        pal[3][k] = (u8)((pal[0][k] + 2 * pal[1][k]) / 3);
      }
      u32 idx = (u32)src[12] | ((u32)src[13] << 8) | ((u32)src[14] << 16) | ((u32)src[15] << 24);
      for (u32 py = 0; py < 4; ++py)
        for (u32 px = 0; px < 4; ++px) {
          u32 x = bx * 4 + px, y = by * 4 + py;
          u32 i = py * 4 + px;
          if (x >= w || y >= h) continue;
          u8* o = rgba + (y * w + x) * 4;
          const u8* c = pal[(idx >> (i * 2)) & 3];
          o[0] = c[0];
          o[1] = c[1];
          o[2] = c[2];
          u8 a4 = (u8)((src[i / 2] >> ((i & 1) * 4)) & 15);
          o[3] = (u8)(a4 * 17);
        }
    }
}

bool read_texture_body(Reader& r, XnbTexture& out, String* error) {
  out.format = r.i32v();
  out.width = r.u32v();
  out.height = r.u32v();
  u32 levels = r.u32v();
  u32 size = r.u32v();
  if (!r.ok || levels == 0 || !r.need(size) || out.width == 0 || out.height == 0 || out.width > 16384 ||
      out.height > 16384)
    return fail(error, "bad Texture2D header");
  out.rgba.resize(out.width * out.height * 4);
  if (out.format == 0) {  // SurfaceFormat.Color: RGBA8
    if (size != out.width * out.height * 4) return fail(error, "Texture2D size mismatch");
    memcpy(out.rgba.data(), r.p + r.pos, size);
  } else if (out.format == 5) {  // SurfaceFormat.Dxt3
    if (size != ((out.width + 3) / 4) * ((out.height + 3) / 4) * 16) return fail(error, "DXT3 size mismatch");
    decode_dxt3(r.p + r.pos, out.width, out.height, out.rgba.data());
  } else {
    return fail(error, String::format("unsupported SurfaceFormat %d", out.format));
  }
  r.pos += size;
  for (u32 i = 1; i < levels && r.ok; ++i) {  // skip mipmaps
    u32 s = r.u32v();
    if (r.need(s)) r.pos += s;
  }
  return r.ok;
}

}  // namespace

bool xnb_read(const u8* d, u32 size, XnbFile& out, String* error) {
  if (size < 10 || memcmp(d, "XNB", 3) != 0) return fail(error, String("not an XNB file"));
  out.platform = (char)d[3];
  u8 version = d[4], flags = d[5];
  u32 file_size = (u32)d[6] | ((u32)d[7] << 8) | ((u32)d[8] << 16) | ((u32)d[9] << 24);
  if (version != 5 && version != 4) return fail(error, String::format("unsupported XNB version %u", version));
  if (file_size != size) return fail(error, String("XNB size field does not match the file"));
  if (flags & 0x80) {
    if (size < 14) return fail(error, String("truncated XNB"));
    u32 raw = (u32)d[10] | ((u32)d[11] << 8) | ((u32)d[12] << 16) | ((u32)d[13] << 24);
    if (!lzx_decompress_xnb(d + 14, size - 14, raw, out.payload, error)) return false;
  } else {
    out.payload.resize(size - 10);
    memcpy(out.payload.data(), d + 10, size - 10);
  }
  Reader r{out.payload.data(), out.payload.size()};
  u32 count = r.v7();
  for (u32 i = 0; i < count && r.ok; ++i) {
    out.readers.push(r.str());
    r.i32v();  // reader version
  }
  r.v7();  // shared resource count
  out.object_reader = r.v7();
  out.object_pos = r.pos;
  if (!r.ok) return fail(error, String("bad XNB reader table"));
  return true;
}

static bool reader_is(const XnbFile& x, u32 index, const char* prefix) {
  return index >= 1 && index <= x.readers.size() && x.readers[index - 1].view().starts_with(prefix);
}

bool xnb_texture(const XnbFile& x, XnbTexture& out, String* error) {
  if (!reader_is(x, x.object_reader, "Microsoft.Xna.Framework.Content.Texture2DReader"))
    return fail(error, String("not a Texture2D"));
  Reader r{x.payload.data(), x.payload.size(), x.object_pos};
  return read_texture_body(r, out, error);
}

bool xnb_sprite_font(const XnbFile& x, XnbSpriteFont& out, String* error) {
  if (!reader_is(x, x.object_reader, "Microsoft.Xna.Framework.Content.SpriteFontReader"))
    return fail(error, String("not a SpriteFont"));
  Reader r{x.payload.data(), x.payload.size(), x.object_pos};
  // Each reference-type field is prefixed by its reader index; value-type list items are raw.
  r.v7();
  if (!read_texture_body(r, out.texture, error)) return false;
  r.v7();
  for (u32 i = 0, n = r.u32v(); i < n && r.ok; ++i) out.glyphs.push(r.rect());
  r.v7();
  for (u32 i = 0, n = r.u32v(); i < n && r.ok; ++i) out.cropping.push(r.rect());
  r.v7();
  for (u32 i = 0, n = r.u32v(); i < n && r.ok; ++i) out.characters.push(r.utf8_char());
  out.line_spacing = r.i32v();
  out.spacing = r.f32v();
  r.v7();
  for (u32 i = 0, n = r.u32v(); i < n && r.ok; ++i) {
    f32 a = r.f32v(), b = r.f32v(), c = r.f32v();
    out.kerning_xz.push(Vector2(a, c));
    out.kerning_width.push(b);
  }
  u32 nullable_reader = r.v7();
  if (nullable_reader) {
    out.has_default_char = r.u8v() != 0;
    if (out.has_default_char) out.default_char = r.utf8_char();
  }
  if (!r.ok) return fail(error, String("truncated SpriteFont"));
  if (out.glyphs.size() != out.characters.size() || out.cropping.size() != out.characters.size() ||
      out.kerning_width.size() != out.characters.size())
    return fail(error, String("SpriteFont tables have different lengths"));
  return true;
}

}  // namespace snailsc
