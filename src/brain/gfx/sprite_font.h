#pragma once
// XNA SpriteFont: glyph table baked from the original compiled fonts (snailsc import-fonts) and the
// XNA 4 DrawString layout rules.

#include "core/hashmap.h"
#include "data/record.h"
#include "gfx/sprite_batch.h"

namespace brain {

struct SpriteFontGlyph {
  Rectangle glyph;     // in the texture
  Rectangle cropping;  // offset of the glyph inside its cell
  f32 left = 0, advance = 0, right = 0;  // kerning: left bearing, width, right bearing
};

class SpriteFont {
 public:
  // From the SpriteFont record written by import-fonts; texture is the font's atlas.
  bool load(const Record& rec, TextureId texture, String* error = nullptr);

  TextureId texture() const { return texture_; }
  i32 line_spacing() const { return line_spacing_; }
  const SpriteFontGlyph* glyph(u32 codepoint) const;  // falls back to the default character

  Vector2 measure(StrView utf8) const;  // SpriteFont.MeasureString
  // SpriteBatch.DrawString(font, text, position, color, rotation, origin, scale, SpriteEffects.None, 0)
  void draw(SpriteBatch& batch, StrView utf8, Vector2 position, Color color, f32 rotation = 0,
            Vector2 origin = Vector2(), Vector2 scale = Vector2(1, 1)) const;

 private:
  TextureId texture_ = 0;
  i32 line_spacing_ = 0;
  f32 spacing_ = 0;
  bool has_default_ = false;
  u32 default_char_ = 0;
  U32Map<SpriteFontGlyph> glyphs_;
};

// Decodes one UTF-8 code point at s[i], advancing i (invalid bytes decode as U+FFFD).
u32 utf8_next(StrView s, u32& i);

}  // namespace brain
