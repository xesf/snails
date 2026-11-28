#pragma once
// Reader for compiled XNA content (.xnb), used once at import to recover data that only exists
// compiled (sprite fonts, a truncated sound). Not part of the game runtime.

#include "codec/codec.h"
#include "core/math.h"

namespace snailsc {

// XNA's LZX variant: 64 KB window, input split into frames that each produce up to 32 KB.
bool lzx_decompress_xnb(const brain::u8* src, brain::u32 size, brain::u32 out_size, brain::Array<brain::u8>& out,
                        brain::String* error);

struct XnbFile {
  char platform = 0;
  brain::Array<brain::String> readers;  // type reader names, in index order (index 1 = readers[0])
  brain::Array<brain::u8> payload;      // decompressed bytes after the reader table
  brain::u32 object_pos = 0;            // offset in payload of the primary object (after its reader index)
  brain::u32 object_reader = 0;         // 1-based reader index of the primary object
};

bool xnb_read(const brain::u8* data, brain::u32 size, XnbFile& out, brain::String* error);

struct XnbTexture {
  brain::u32 width = 0, height = 0;
  brain::i32 format = 0;       // XNA SurfaceFormat (0 = Color, 5 = Dxt3, ...)
  brain::Array<brain::u8> rgba;  // level 0, decoded to RGBA8 (as stored: XNA textures are premultiplied)
};

struct XnbSpriteFont {
  XnbTexture texture;
  brain::Array<brain::Rectangle> glyphs;
  brain::Array<brain::Rectangle> cropping;
  brain::Array<brain::u32> characters;  // code points
  brain::Array<brain::Vector2> kerning_xz;  // per glyph: (left bearing, right bearing)
  brain::Array<brain::f32> kerning_width;   // per glyph: advance width (Vector3.Y)
  brain::i32 line_spacing = 0;
  brain::f32 spacing = 0;
  bool has_default_char = false;
  brain::u32 default_char = 0;
};

bool xnb_texture(const XnbFile& xnb, XnbTexture& out, brain::String* error);
bool xnb_sprite_font(const XnbFile& xnb, XnbSpriteFont& out, brain::String* error);

}  // namespace snailsc
