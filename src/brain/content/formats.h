#pragma once
// Runtime binary formats (docs/PLAN.md section 5.2). All little-endian.
//
// Pack (.spk):
//   header 32 B : "SNPK" | u16 version | u16 flags | u32 entryCount | u32 tocOffset
//                 | u32 pathsOffset | u32 contentHash | u32 reserved[2]
//   TOC entry 24 B (sorted by id): u32 id | u32 type | u32 offset | u32 size | u32 rawSize
//                 | u16 codec | u16 flags
//   paths       : entryCount NUL-terminated asset paths in TOC order (dump and error messages)
//   payloads    : 16-byte aligned; codec 0 = stored, 1 = LZ4 block
//
// REC1 (a record tree, the binary form of record JSON):
//   header 24 B : "REC1" | u32 version | u32 recordCount | u32 fieldCount | u32 stringsSize | u32 reserved
//   records     : recordCount x 16 B: u32 nameStr | u16 fieldCount | u16 childCount | u32 firstField | u32 firstChild
//                 record 0 is the root; the children of each record are contiguous
//   fields      : fieldCount x 16 B: u32 nameStr | u8 type (FieldType) | u8 pad[3] | u64 value
//                 Str: string offset; Int/Long: i64; Float/Double: f64 bits; Bool: 0/1; Char: code point;
//                 TimeSpan: ticks; Color: r | g<<8 | b<<16 | a<<24; Vector2/Size: f32 x | f32 y<<32
//   strings     : each string is u32 byteLength, the bytes, NUL; offsets point at the length
//
// TEX1 (a texture):
//   u16 width | u16 height | u8 format | u8 addressMode | u8 filter | u8 reserved | pixels
//   format 0 = RGBA8 premultiplied alpha (XNA TextureProcessor default)

#include "core/array.h"
#include "data/record.h"

namespace brain {

constexpr u32 fourcc(char a, char b, char c, char d) {
  return (u32)(u8)a | ((u32)(u8)b << 8) | ((u32)(u8)c << 16) | ((u32)(u8)d << 24);
}

constexpr u32 PACK_MAGIC = fourcc('S', 'N', 'P', 'K');
constexpr u16 PACK_VERSION = 1;
constexpr u32 PACK_HEADER_SIZE = 32;
constexpr u32 PACK_TOC_ENTRY_SIZE = 24;

constexpr u32 ASSET_REC1 = fourcc('R', 'E', 'C', '1');
constexpr u32 ASSET_TEX1 = fourcc('T', 'E', 'X', '1');

enum class PackCodec : u16 { Stored = 0, Lz4 = 1 };

constexpr u32 REC1_MAGIC = fourcc('R', 'E', 'C', '1');
constexpr u32 REC1_VERSION = 1;

enum class TexFormat : u8 { Rgba8Premultiplied = 0 };
enum class TexAddress : u8 { Clamp = 0, Wrap = 1 };
enum class TexFilter : u8 { Linear = 0, Point = 1 };
constexpr u32 TEX1_HEADER_SIZE = 8;

void rec1_encode(const Record& root, Array<u8>& out);
bool rec1_decode(const u8* data, u32 size, Record& out, String* error = nullptr);

}  // namespace brain
