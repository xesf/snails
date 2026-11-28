#pragma once
// Small self-contained codecs: CRC-32, LZ4 block format, DEFLATE decoding and PNG decoding.

#include "core/array.h"
#include "core/str.h"

namespace brain {

// CRC-32 (IEEE 802.3, the zlib/PNG polynomial).
u32 crc32(const void* data, u32 size, u32 crc = 0);

// LZ4 block format (no frame header). lz4_decompress returns false on malformed input or if
// the output would not be exactly raw_size bytes.
void lz4_compress(const u8* src, u32 size, Array<u8>& out);
bool lz4_decompress(const u8* src, u32 size, u8* dst, u32 raw_size);

// DEFLATE (RFC 1951). zlib_inflate also checks the zlib header and Adler-32 (RFC 1950).
bool inflate_raw(const u8* src, u32 size, Array<u8>& out);
bool zlib_inflate(const u8* src, u32 size, Array<u8>& out);

struct Image {
  u32 width = 0;
  u32 height = 0;
  Array<u8> rgba;  // width * height * 4, straight (not premultiplied) alpha
};

// PNG: all colour types and bit depths, non-interlaced (every Snails atlas is non-interlaced).
bool png_decode(const u8* data, u32 size, Image& out, String* error = nullptr);

// PNG writer (RGBA8, straight alpha). zlib stream uses stored blocks: simple and exact; the files
// are only written by tools, and the build packs pixels with LZ4 anyway.
void png_encode(const Image& img, Array<u8>& out);

// Premultiplies in place like XNA Color.FromNonPremultiplied: c = c * a / 255, truncated.
void premultiply_alpha(Image& img);

}  // namespace brain
