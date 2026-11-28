#include <string.h>

#include "codec/codec.h"

namespace brain {

namespace {

u32 be32(const u8* p) { return ((u32)p[0] << 24) | ((u32)p[1] << 16) | ((u32)p[2] << 8) | p[3]; }

bool fail(String* error, const char* msg) {
  if (error) *error = msg;
  return false;
}

u8 paeth(u8 a, u8 b, u8 c) {
  i32 p = (i32)a + b - c;
  i32 pa = p > a ? p - a : a - p;
  i32 pb = p > b ? p - b : b - p;
  i32 pc = p > c ? p - c : c - p;
  if (pa <= pb && pa <= pc) return a;
  return pb <= pc ? b : c;
}

}  // namespace

bool png_decode(const u8* data, u32 size, Image& out, String* error) {
  static const u8 sig[8] = {0x89, 'P', 'N', 'G', 0x0D, 0x0A, 0x1A, 0x0A};
  if (size < 8 || memcmp(data, sig, 8) != 0) return fail(error, "not a PNG file");

  u32 w = 0, h = 0, depth = 0, ctype = 0;
  bool have_header = false;
  u8 palette[256][4];
  u32 palette_size = 0;
  for (u32 i = 0; i < 256; ++i) palette[i][0] = palette[i][1] = palette[i][2] = 0, palette[i][3] = 255;
  bool have_trns_key = false;
  u16 trns_key[3] = {0, 0, 0};
  Array<u8> idat;

  u32 pos = 8;
  for (;;) {
    if (pos + 12 > size) return fail(error, "truncated chunk");
    u32 len = be32(data + pos);
    const u8* type = data + pos + 4;
    const u8* body = data + pos + 8;
    if (len > size - pos - 12) return fail(error, "chunk length out of range");
    if (crc32(type, len + 4) != be32(body + len)) return fail(error, "chunk CRC mismatch");
    pos += 12 + len;

    if (memcmp(type, "IHDR", 4) == 0) {
      if (len != 13) return fail(error, "bad IHDR");
      w = be32(body);
      h = be32(body + 4);
      depth = body[8];
      ctype = body[9];
      if (body[10] != 0 || body[11] != 0) return fail(error, "unknown compression or filter method");
      if (body[12] != 0) return fail(error, "interlaced PNGs are not supported");
      if (w == 0 || h == 0 || w > 16384 || h > 16384) return fail(error, "image size out of range");
      bool ok = (ctype == 0 && (depth == 1 || depth == 2 || depth == 4 || depth == 8 || depth == 16)) ||
                (ctype == 3 && (depth == 1 || depth == 2 || depth == 4 || depth == 8)) ||
                ((ctype == 2 || ctype == 4 || ctype == 6) && (depth == 8 || depth == 16));
      if (!ok) return fail(error, "invalid colour type / bit depth");
      have_header = true;
    } else if (memcmp(type, "PLTE", 4) == 0) {
      if (len % 3 || len > 768) return fail(error, "bad PLTE");
      palette_size = len / 3;
      for (u32 i = 0; i < palette_size; ++i)
        for (u32 c = 0; c < 3; ++c) palette[i][c] = body[i * 3 + c];
    } else if (memcmp(type, "tRNS", 4) == 0) {
      if (ctype == 3) {
        if (len > palette_size) return fail(error, "bad tRNS");
        for (u32 i = 0; i < len; ++i) palette[i][3] = body[i];
      } else if (ctype == 0 && len == 2) {
        have_trns_key = true;
        trns_key[0] = (u16)((body[0] << 8) | body[1]);
      } else if (ctype == 2 && len == 6) {
        have_trns_key = true;
        for (u32 c = 0; c < 3; ++c) trns_key[c] = (u16)((body[c * 2] << 8) | body[c * 2 + 1]);
      }
    } else if (memcmp(type, "IDAT", 4) == 0) {
      for (u32 i = 0; i < len; ++i) idat.push(body[i]);
    } else if (memcmp(type, "IEND", 4) == 0) {
      break;
    } else if (!(type[0] & 0x20)) {
      return fail(error, "unknown critical chunk");
    }
  }
  if (!have_header) return fail(error, "missing IHDR");
  if (ctype == 3 && palette_size == 0) return fail(error, "missing PLTE");

  Array<u8> raw;
  if (!zlib_inflate(idat.data(), idat.size(), raw)) return fail(error, "corrupt image data");

  u32 channels = ctype == 0 ? 1 : ctype == 2 ? 3 : ctype == 3 ? 1 : ctype == 4 ? 2 : 4;
  u32 bpp = (channels * depth + 7) / 8;  // bytes per complete pixel, at least 1 (for filtering)
  u32 stride = (w * channels * depth + 7) / 8;
  if (raw.size() != (u64)(stride + 1) * h) return fail(error, "image data size mismatch");

  // Unfilter in place.
  for (u32 y = 0; y < h; ++y) {
    u8* line = raw.data() + y * (stride + 1);
    u8 filter = line[0];
    u8* cur = line + 1;
    const u8* prev = y ? raw.data() + (y - 1) * (stride + 1) + 1 : nullptr;
    for (u32 x = 0; x < stride; ++x) {
      u8 a = x >= bpp ? cur[x - bpp] : 0;
      u8 b = prev ? prev[x] : 0;
      u8 c = (prev && x >= bpp) ? prev[x - bpp] : 0;
      switch (filter) {
        case 0: break;
        case 1: cur[x] = (u8)(cur[x] + a); break;
        case 2: cur[x] = (u8)(cur[x] + b); break;
        case 3: cur[x] = (u8)(cur[x] + ((a + b) >> 1)); break;
        case 4: cur[x] = (u8)(cur[x] + paeth(a, b, c)); break;
        default: return fail(error, "unknown filter type");
      }
    }
  }

  out.width = w;
  out.height = h;
  out.rgba.resize(w * h * 4);
  u8* dst = out.rgba.data();
  for (u32 y = 0; y < h; ++y) {
    const u8* src = raw.data() + y * (stride + 1) + 1;
    for (u32 x = 0; x < w; ++x, dst += 4) {
      u16 s[4] = {0, 0, 0, 0};  // samples at the file's depth
      if (depth < 8) {
        u32 bit = x * depth;
        s[0] = (u16)((src[bit >> 3] >> (8 - depth - (bit & 7))) & ((1 << depth) - 1));
      } else {
        for (u32 c = 0; c < channels; ++c)
          s[c] = depth == 8 ? src[x * channels + c]
                            : (u16)((src[(x * channels + c) * 2] << 8) | src[(x * channels + c) * 2 + 1]);
      }
      auto to8 = [depth](u16 v) -> u8 {
        if (depth == 16) return (u8)(v >> 8);
        if (depth == 8) return (u8)v;
        return (u8)(v * 255 / ((1 << depth) - 1));
      };
      switch (ctype) {
        case 0:
          dst[0] = dst[1] = dst[2] = to8(s[0]);
          dst[3] = (have_trns_key && s[0] == trns_key[0]) ? 0 : 255;
          break;
        case 2:
          dst[0] = to8(s[0]); dst[1] = to8(s[1]); dst[2] = to8(s[2]);
          dst[3] = (have_trns_key && s[0] == trns_key[0] && s[1] == trns_key[1] && s[2] == trns_key[2]) ? 0 : 255;
          break;
        case 3:
          if (s[0] >= palette_size) return fail(error, "palette index out of range");
          memcpy(dst, palette[s[0]], 4);
          break;
        case 4:
          dst[0] = dst[1] = dst[2] = to8(s[0]);
          dst[3] = to8(s[1]);
          break;
        default:
          dst[0] = to8(s[0]); dst[1] = to8(s[1]); dst[2] = to8(s[2]); dst[3] = to8(s[3]);
      }
    }
  }
  return true;
}

namespace {
void push_be32(Array<u8>& o, u32 v) { for (int i = 3; i >= 0; --i) o.push((u8)(v >> (i * 8))); }
void write_chunk(Array<u8>& out, const char* type, const Array<u8>& body) {
  push_be32(out, body.size());
  u32 start = out.size();
  for (int i = 0; i < 4; ++i) out.push((u8)type[i]);
  for (u8 b : body) out.push(b);
  push_be32(out, crc32(out.data() + start, body.size() + 4));
}
}  // namespace

void png_encode(const Image& img, Array<u8>& out) {
  static const u8 sig[8] = {0x89, 'P', 'N', 'G', 0x0D, 0x0A, 0x1A, 0x0A};
  out.clear();
  for (u8 b : sig) out.push(b);
  Array<u8> ihdr;
  push_be32(ihdr, img.width);
  push_be32(ihdr, img.height);
  static const u8 fmt[5] = {8, 6, 0, 0, 0};  // 8-bit RGBA, deflate, no filter method, no interlace
  for (u8 b : fmt) ihdr.push(b);
  write_chunk(out, "IHDR", ihdr);

  // Raw scanlines with filter byte 0, wrapped in zlib stored blocks (max 65535 bytes each).
  Array<u8> raw;
  u32 stride = img.width * 4;
  raw.reserve((stride + 1) * img.height);
  for (u32 y = 0; y < img.height; ++y) {
    raw.push(0);
    for (u32 x = 0; x < stride; ++x) raw.push(img.rgba[y * stride + x]);
  }
  Array<u8> z;
  z.push(0x78);
  z.push(0x01);
  u32 pos = 0;
  do {
    u32 n = min(raw.size() - pos, 65535u);
    z.push(pos + n == raw.size() ? 1 : 0);
    z.push((u8)n);
    z.push((u8)(n >> 8));
    z.push((u8)~n);
    z.push((u8)(~n >> 8));
    for (u32 i = 0; i < n; ++i) z.push(raw[pos + i]);
    pos += n;
  } while (pos < raw.size());
  u32 a = 1, b = 0;
  for (u8 c : raw) { a = (a + c) % 65521; b = (b + a) % 65521; }
  push_be32(z, (b << 16) | a);
  write_chunk(out, "IDAT", z);
  write_chunk(out, "IEND", Array<u8>());
}

void premultiply_alpha(Image& img) {
  u8* p = img.rgba.data();
  for (u32 i = 0, n = img.width * img.height; i < n; ++i, p += 4) {
    u32 a = p[3];
    p[0] = (u8)(p[0] * a / 255);
    p[1] = (u8)(p[1] * a / 255);
    p[2] = (u8)(p[2] * a / 255);
  }
}

}  // namespace brain
