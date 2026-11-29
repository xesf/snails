#pragma once
// A small immediate-mode UI for the editor (docs/PLAN.md section 7), drawn with the engine's SpriteBatch
// in canvas coordinates. Widgets are laid out top to bottom inside panels; a panel clips its contents
// and scrolls with the mouse wheel. Calls return what the user did this frame.

#include "core/array.h"
#include "core/str.h"
#include "gfx/device.h"
#include "gfx/sprite_batch.h"
#include "gfx/sprite_font.h"

namespace editor {

using namespace brain;

struct UiInput {
  Vector2 mouse;  // canvas coordinates
  bool down = false, pressed = false, released = false;
  i32 wheel = 0;  // notches since the last frame, positive up
  const u32* text = nullptr;  // typed characters (UTF-32)
  u32 text_count = 0;
  bool backspace = false, enter = false, escape = false;
};

class Ui {
 public:
  static constexpr f32 ROW = 24, PAD = 6;  // the debug font's cell is 24 pixels tall
  // `to_pixels` maps canvas rectangles to device pixels, for the panels' scissor.
  void begin(SpriteBatch& sb, GfxDevice& dev, const SpriteFont* font, const UiInput& in, const Matrix& transform,
             Rectangle (*to_pixels)(const Rectangle&));
  void end();

  void begin_panel(StrView id, const Rectangle& r, StrView title);
  void end_panel();
  void label(StrView text, Color color = Color(220, 220, 220, 255));
  bool button(StrView text);
  bool selectable(StrView text, bool selected);
  // A "name: value" row. Clicking edits the value; Enter commits it (returns true with `value` set),
  // Escape or a click elsewhere cancels.
  bool field(StrView name, String& value, bool read_only = false);
  void separator();
  // A free-form block of `height` in the panel's layout, for custom widgets (the tile palette).
  Rectangle reserve(f32 height) { return next_row(height); }
  bool hovered_rect(const Rectangle& r) const { return hovered(r); }
  bool clicked(const Rectangle& r) {
    bool c = hovered(r) && in_.pressed;
    if (c) clicked_somewhere_ = true;
    return c;
  }

  bool mouse_in_ui() const { return mouse_in_ui_; }   // last frame: the pointer was over a panel
  bool editing_text() const { return active_ != 0; }  // keys go to a text field
  const UiInput& input() const { return in_; }

  void fill(const Rectangle& r, Color c);
  void frame(const Rectangle& r, Color c);
  void text(StrView s, Vector2 pos, Color c);

 private:
  struct PanelState {
    u32 id = 0;
    f32 scroll = 0, content = 0;
  };
  PanelState& state(u32 id);
  Rectangle next_row(f32 height = ROW);
  bool hovered(const Rectangle& r) const;
  void set_clip(const Rectangle* r);

  SpriteBatch* sb_ = nullptr;
  GfxDevice* dev_ = nullptr;
  const SpriteFont* font_ = nullptr;
  UiInput in_;
  Matrix transform_ = Matrix::identity();
  Rectangle (*to_pixels_)(const Rectangle&) = nullptr;
  Array<PanelState> panels_;
  PanelState* panel_ = nullptr;
  Rectangle panel_rect_, clip_;
  f32 cursor_y_ = 0;
  u32 row_index_ = 0, active_ = 0;
  String edit_;
  bool mouse_in_ui_ = false, mouse_in_ui_next_ = false, clicked_somewhere_ = false;
};

}  // namespace editor
