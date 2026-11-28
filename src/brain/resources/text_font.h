#pragma once
// Port of BrainEngine.Resources.TextFont / TextFontChar: the game's own bitmap fonts (.fnt).
// Characters are indexed by their UTF-16 code in a 256-entry table, as in the original; the original
// throws for codes above 255 when drawing, the port skips them.

#include "gfx/sprite_batch.h"
#include "data/record.h"

namespace brain {

struct TextFontChar {
  u32 character = 0;
  Rectangle rect;
  i32 spacing = 0;        // before the glyph
  i32 spacing_after = 0;  // after the glyph
};

class TextFont {
 public:
  enum class HAlign : u8 { Left, Right, Center };

  String image_id;
  TextureId texture = 0;

  void init_from_record(const Record& r);
  i32 line_height() const { return line_height_; }

  // DrawString overloads; text is UTF-8.
  void draw(SpriteBatch& sb, StrView text, Vector2 position, Vector2 scale = Vector2(1, 1),
            Color color = Color::white()) const;
  void draw(SpriteBatch& sb, StrView text, const Rectangle& dest, HAlign align, Color color = Color::white()) const;
  f32 measure(StrView text, Vector2 scale = Vector2(1, 1)) const;  // width; the original ignores scale here
  f32 measure_height(StrView text) const;

  // DrawStringWithCallback: calls `fn` for every glyph (the game uses this for effects on letters).
  typedef void (*DrawCharFn)(SpriteBatch& sb, const TextFont& font, Vector2 pos, const TextFontChar& ch, Color color,
                             void* param, Vector2 scale);
  void draw_with_callback(SpriteBatch& sb, StrView text, Vector2 position, Color color, DrawCharFn fn, void* param,
                          Vector2 scale) const;
  // DrawChar: the default per-glyph draw.
  void draw_char(SpriteBatch& sb, Vector2 position, const TextFontChar& ch, Color color, Vector2 scale) const;

 private:
  const TextFontChar* glyph(u32 code) const { return code < 256 && chars_[code].character == code && has_[code] ? &chars_[code] : nullptr; }
  TextFontChar chars_[256];
  bool has_[256] = {};
  i32 space_width_ = 0, char_spacing_ = 0, line_height_ = 0;
};

}  // namespace brain
