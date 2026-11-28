#include "gfx/sprite_font.h"

namespace brain {

u32 utf8_next(StrView s, u32& i) {
  u8 b0 = (u8)s[i++];
  if (b0 < 0x80) return b0;
  int extra = (b0 & 0xE0) == 0xC0 ? 1 : (b0 & 0xF0) == 0xE0 ? 2 : (b0 & 0xF8) == 0xF0 ? 3 : -1;
  if (extra < 0) return 0xFFFD;
  u32 cp = b0 & (0x3F >> extra);
  for (int k = 0; k < extra; ++k) {
    if (i >= s.len || ((u8)s[i] & 0xC0) != 0x80) return 0xFFFD;
    cp = (cp << 6) | ((u8)s[i++] & 0x3Fu);
  }
  return cp;
}

bool SpriteFont::load(const Record& rec, TextureId texture, String* error) {
  if (rec.name != StrView("SpriteFont")) {
    if (error) *error = "not a SpriteFont record";
    return false;
  }
  texture_ = texture;
  line_spacing_ = rec.get_int("lineSpacing");
  spacing_ = rec.get_float("spacing");
  has_default_ = rec.has("defaultCharacter");
  default_char_ = rec.get_char("defaultCharacter");
  for (const Record& g : rec.children) {
    SpriteFontGlyph sg;
    sg.glyph = Rectangle(g.get_int("x"), g.get_int("y"), g.get_int("width"), g.get_int("height"));
    sg.cropping = Rectangle(g.get_int("cropX"), g.get_int("cropY"), g.get_int("cropWidth"), g.get_int("cropHeight"));
    sg.left = g.get_float("leftBearing");
    sg.advance = g.get_float("advance");
    sg.right = g.get_float("rightBearing");
    glyphs_.set(g.get_char("char"), sg);
  }
  return true;
}

const SpriteFontGlyph* SpriteFont::glyph(u32 cp) const {
  if (const SpriteFontGlyph* g = glyphs_.find(cp)) return g;
  return has_default_ ? glyphs_.find(default_char_) : nullptr;  // XNA throws here; we skip the character
}

// XNA 4 layout: the first glyph of a line starts at max(left bearing, 0); later glyphs add spacing and
// their left bearing; every glyph then advances by width + right bearing.
Vector2 SpriteFont::measure(StrView s) const {
  if (s.empty()) return Vector2();
  Vector2 size(0, (f32)line_spacing_);
  f32 x = 0;
  bool first = true;
  for (u32 i = 0; i < s.len;) {
    u32 cp = utf8_next(s, i);
    if (cp == '\r') continue;
    if (cp == '\n') {
      size.x = max(size.x, x);
      x = 0;
      size.y += (f32)line_spacing_;
      first = true;
      continue;
    }
    const SpriteFontGlyph* g = glyph(cp);
    if (!g) continue;
    if (first) { x = max(g->left, 0.0f); first = false; }
    else x += spacing_ + g->left;
    x += g->advance + g->right;
  }
  size.x = max(size.x, x);
  return size;
}

void SpriteFont::draw(SpriteBatch& batch, StrView s, Vector2 position, Color color, f32 rotation, Vector2 origin,
                      Vector2 scale) const {
  Matrix m = Matrix::translation(-origin.x, -origin.y) * Matrix::scale(scale.x, scale.y) *
             Matrix::rotation_z(rotation) * Matrix::translation(position.x, position.y);
  Vector2 offset;
  bool first = true;
  for (u32 i = 0; i < s.len;) {
    u32 cp = utf8_next(s, i);
    if (cp == '\r') continue;
    if (cp == '\n') {
      offset.x = 0;
      offset.y += (f32)line_spacing_;
      first = true;
      continue;
    }
    const SpriteFontGlyph* g = glyph(cp);
    if (!g) continue;
    if (first) { offset.x = max(g->left, 0.0f); first = false; }
    else offset.x += spacing_ + g->left;
    Vector2 p(offset.x + (f32)g->cropping.x, offset.y + (f32)g->cropping.y);
    batch.draw(texture_, m.transform(p), &g->glyph, color, rotation, Vector2(), scale);
    offset.x += g->advance + g->right;
  }
}

}  // namespace brain
