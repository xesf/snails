#include "imui.h"

#include "core/hash.h"
#include "game_services.h"

namespace editor {

namespace {
const Color PANEL_BG(28, 30, 36, 235), TITLE_BG(52, 58, 72, 255), ROW_HOVER(60, 66, 84, 255),
    ROW_SELECTED(70, 110, 170, 255), BUTTON_BG(64, 70, 88, 255), FIELD_BG(40, 44, 54, 255), FIELD_EDIT(20, 20, 24, 255),
    BORDER(90, 96, 116, 255);

u32 id_hash(StrView a, u32 extra = 0) { return fnv1a32(a.ptr, a.len) ^ (extra * 0x9E3779B9u); }

void append_utf8(String& s, u32 cp) {
  char b[4];
  u32 n = 0;
  if (cp < 0x80) b[n++] = (char)cp;
  else if (cp < 0x800) { b[n++] = (char)(0xC0 | (cp >> 6)); b[n++] = (char)(0x80 | (cp & 0x3F)); }
  else if (cp < 0x10000) {
    b[n++] = (char)(0xE0 | (cp >> 12)); b[n++] = (char)(0x80 | ((cp >> 6) & 0x3F)); b[n++] = (char)(0x80 | (cp & 0x3F));
  } else {
    b[n++] = (char)(0xF0 | (cp >> 18)); b[n++] = (char)(0x80 | ((cp >> 12) & 0x3F));
    b[n++] = (char)(0x80 | ((cp >> 6) & 0x3F)); b[n++] = (char)(0x80 | (cp & 0x3F));
  }
  s.append(StrView(b, n));
}

void pop_utf8(String& s) {
  u32 n = s.size();
  while (n > 0 && ((u8)s[n - 1] & 0xC0) == 0x80) --n;  // continuation bytes
  if (n > 0) --n;
  s = String(s.view().sub(0, n));
}
}  // namespace

void Ui::begin(SpriteBatch& sb, GfxDevice& dev, const SpriteFont* font, const UiInput& in, const Matrix& transform,
               Rectangle (*to_pixels)(const Rectangle&)) {
  sb_ = &sb;
  dev_ = &dev;
  font_ = font;
  in_ = in;
  transform_ = transform;
  to_pixels_ = to_pixels;
  mouse_in_ui_next_ = false;
  clicked_somewhere_ = false;
  SpriteBatchState st;
  st.sort = SpriteSortMode::Immediate;
  st.transform = transform_;
  sb_->begin(st);
}

void Ui::end() {
  sb_->end();
  dev_->set_scissor(false, Rectangle());
  // A click outside the field being edited cancels the edit.
  if (in_.pressed && !clicked_somewhere_ && active_) active_ = 0;
  mouse_in_ui_ = mouse_in_ui_next_;
}

Ui::PanelState& Ui::state(u32 id) {
  for (PanelState& p : panels_)
    if (p.id == id) return p;
  PanelState p;
  p.id = id;
  panels_.push(p);
  return panels_[panels_.size() - 1];
}

bool Ui::hovered(const Rectangle& r) const {
  return in_.mouse.x >= r.x && in_.mouse.x < r.right() && in_.mouse.y >= r.y && in_.mouse.y < r.bottom() &&
         (!panel_ || (in_.mouse.y >= clip_.y && in_.mouse.y < clip_.bottom()));
}

void Ui::set_clip(const Rectangle* r) {
  sb_->end();  // the scissor applies to what is drawn after it
  if (r) dev_->set_scissor(true, to_pixels_(*r));
  else dev_->set_scissor(false, Rectangle());
  SpriteBatchState st;
  st.sort = SpriteSortMode::Immediate;
  st.transform = transform_;
  sb_->begin(st);
}

void Ui::fill(const Rectangle& r, Color c) { sb_->draw(services().rect_texture, r, nullptr, c); }

void Ui::frame(const Rectangle& r, Color c) {
  fill(Rectangle(r.x, r.y, r.width, 1), c);
  fill(Rectangle(r.x, r.bottom() - 1, r.width, 1), c);
  fill(Rectangle(r.x, r.y, 1, r.height), c);
  fill(Rectangle(r.right() - 1, r.y, 1, r.height), c);
}

void Ui::text(StrView s, Vector2 pos, Color c) {
  if (font_) font_->draw(*sb_, s, Vector2((f32)(i32)pos.x, (f32)(i32)pos.y), c);
}

void Ui::begin_panel(StrView id, const Rectangle& r, StrView title) {
  panel_ = &state(id_hash(id));
  panel_rect_ = r;
  fill(r, PANEL_BG);
  frame(r, BORDER);
  Rectangle tr(r.x, r.y, r.width, (i32)ROW + 2);
  fill(tr, TITLE_BG);
  text(title, Vector2((f32)r.x + PAD, (f32)r.y + 1), Color::white());
  clip_ = Rectangle(r.x + 1, tr.bottom(), r.width - 2, r.height - tr.height - 1);
  bool inside = in_.mouse.x >= r.x && in_.mouse.x < r.right() && in_.mouse.y >= r.y && in_.mouse.y < r.bottom();
  if (inside) {
    mouse_in_ui_next_ = true;
    if (in_.wheel) panel_->scroll -= (f32)in_.wheel * ROW * 3;
  }
  f32 max_scroll = panel_->content - (f32)clip_.height;
  if (panel_->scroll > max_scroll) panel_->scroll = max_scroll;
  if (panel_->scroll < 0) panel_->scroll = 0;
  cursor_y_ = (f32)clip_.y + PAD - panel_->scroll;
  row_index_ = 0;
  set_clip(&clip_);
}

void Ui::end_panel() {
  panel_->content = cursor_y_ + panel_->scroll - (f32)clip_.y + PAD;
  set_clip(nullptr);
  panel_ = nullptr;
}

Rectangle Ui::next_row(f32 height) {
  Rectangle r(clip_.x + (i32)PAD, (i32)cursor_y_, clip_.width - 2 * (i32)PAD, (i32)height);
  cursor_y_ += height + 2;
  ++row_index_;
  return r;
}

void Ui::label(StrView s, Color color) {
  Rectangle r = next_row();
  text(s, Vector2((f32)r.x, (f32)r.y), color);
}

void Ui::separator() {
  Rectangle r = next_row(6);
  fill(Rectangle(r.x, r.y + 2, r.width, 1), BORDER);
}

bool Ui::button(StrView s) {
  Rectangle r = next_row(ROW + 2);
  bool hot = hovered(r);
  fill(r, hot ? ROW_HOVER : BUTTON_BG);
  frame(r, BORDER);
  f32 w = font_ ? font_->measure(s).x : 0;
  text(s, Vector2((f32)r.x + ((f32)r.width - w) / 2, (f32)r.y + 1), Color::white());
  if (hot && in_.pressed) {
    clicked_somewhere_ = true;
    return true;
  }
  return false;
}

bool Ui::selectable(StrView s, bool selected) {
  Rectangle r = next_row();
  bool hot = hovered(r);
  if (selected || hot) fill(r, selected ? ROW_SELECTED : ROW_HOVER);
  text(s, Vector2((f32)r.x + 4, (f32)r.y), Color::white());
  if (hot && in_.pressed) {
    clicked_somewhere_ = true;
    return true;
  }
  return false;
}

bool Ui::field(StrView name, String& value, bool read_only) {
  Rectangle r = next_row();
  u32 id = id_hash(name, row_index_);
  f32 split = (f32)r.width * 0.42f;
  text(name, Vector2((f32)r.x, (f32)r.y), Color(170, 180, 200, 255));
  Rectangle vr(r.x + (i32)split, r.y, r.width - (i32)split, r.height);
  bool editing = active_ == id;
  fill(vr, editing ? FIELD_EDIT : FIELD_BG);
  if (editing) frame(vr, ROW_SELECTED);
  StrView shown = editing ? edit_.view() : value.view();
  text(shown, Vector2((f32)vr.x + 4, (f32)vr.y), read_only ? Color(130, 130, 130, 255) : Color::white());
  if (editing) {  // caret
    f32 w = font_ ? font_->measure(shown).x : 0;
    fill(Rectangle(vr.x + 4 + (i32)w + 1, vr.y + 3, 1, vr.height - 6), Color::white());
  }
  if (!read_only && hovered(vr) && in_.pressed) {
    clicked_somewhere_ = true;
    if (!editing) {
      active_ = id;
      edit_ = value;
    }
    return false;
  }
  if (!editing) return false;
  for (u32 i = 0; i < in_.text_count; ++i) append_utf8(edit_, in_.text[i]);
  if (in_.backspace) pop_utf8(edit_);
  if (in_.escape) {
    active_ = 0;
    return false;
  }
  if (in_.enter) {
    active_ = 0;
    value = edit_;
    return true;
  }
  return false;
}

}  // namespace editor
