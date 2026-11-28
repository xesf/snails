#include "resources/text_font.h"

#include "gfx/sprite_font.h"  // utf8_next

namespace brain {

void TextFont::init_from_record(const Record& r) {
  image_id = r.get_string("ImageId");
  for (bool& h : has_) h = false;
  const Record* chars = r.child("Characters");
  if (!chars) return;
  space_width_ = chars->get_int("SpaceWidth", 0);
  char_spacing_ = chars->get_int("BetweenCharsWidth", 0);
  line_height_ = chars->get_int("LineHeight", 0);
  for (const Record& c : chars->children) {
    if (c.name != StrView("Character")) continue;
    TextFontChar ch;
    ch.character = c.get_char("CharMap");
    ch.rect = Rectangle(c.get_int("Left"), c.get_int("Top"), c.get_int("Width"), c.get_int("Height"));
    ch.spacing = c.get_int("Spacing", 0);
    ch.spacing_after = c.get_int("SpacingAfter", 0);
    if (ch.character < 256) {
      chars_[ch.character] = ch;
      has_[ch.character] = true;
    }
  }
}

void TextFont::draw_char(SpriteBatch& sb, Vector2 p, const TextFontChar& ch, Color color, Vector2 scale) const {
  Rectangle dest((i32)p.x, (i32)p.y, (i32)((f32)ch.rect.width * scale.x), (i32)((f32)ch.rect.height * scale.y));
  sb.draw(texture, dest, &ch.rect, color);
}

static void default_draw(SpriteBatch& sb, const TextFont& font, Vector2 pos, const TextFontChar& ch, Color color,
                         void*, Vector2 scale) {
  font.draw_char(sb, pos, ch, color, scale);
}

void TextFont::draw_with_callback(SpriteBatch& sb, StrView text, Vector2 position, Color color, DrawCharFn fn,
                                  void* param, Vector2 scale) const {
  for (u32 i = 0; i < text.len;) {
    u32 c = utf8_next(text, i);
    if (c == ' ') {
      position.x += (f32)(space_width_ + char_spacing_) * scale.x;
      continue;
    }
    const TextFontChar* ch = glyph(c);
    if (!ch) continue;
    if (fn) fn(sb, *this, Vector2(position.x + (f32)ch->spacing, position.y), *ch, color, param, scale);
    position.x += (f32)(ch->rect.width + char_spacing_ + ch->spacing + ch->spacing_after) * scale.x;
  }
}

void TextFont::draw(SpriteBatch& sb, StrView text, Vector2 position, Vector2 scale, Color color) const {
  draw_with_callback(sb, text, position, color, default_draw, nullptr, scale);
}

void TextFont::draw(SpriteBatch& sb, StrView text, const Rectangle& dest, HAlign align, Color color) const {
  Vector2 position((f32)dest.x, (f32)dest.y);
  f32 width = measure(text);
  if (align == HAlign::Right) position = Vector2((f32)(dest.x + dest.width) - width, (f32)dest.y);
  else if (align == HAlign::Center) position = Vector2((f32)(dest.x + dest.width / 2) - width / 2, (f32)dest.y);
  draw_with_callback(sb, text, position, color, default_draw, nullptr, Vector2(1, 1));
}

f32 TextFont::measure(StrView text, Vector2) const {
  f32 width = 0;
  for (u32 i = 0; i < text.len;) {
    u32 c = utf8_next(text, i);
    if (c == ' ') {
      width += (f32)(space_width_ + char_spacing_);
      continue;
    }
    const TextFontChar* ch = glyph(c);
    if (!ch) continue;
    width += (f32)ch->rect.width;
    if (i < text.len) width += (f32)(char_spacing_ + ch->spacing + ch->spacing_after);  // not after the last char
  }
  return width;
}

f32 TextFont::measure_height(StrView text) const {
  f32 h = 0;
  for (u32 i = 0; i < text.len;) {
    const TextFontChar* ch = glyph(utf8_next(text, i));
    if (ch && (f32)ch->rect.height > h) h = (f32)ch->rect.height;
  }
  return h;
}

}  // namespace brain
