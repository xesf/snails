#pragma once
// Port of BrainEngine.UI: Types, IUIControl, ControlCollection, UIControl and UITimer.
//
// Controls are reference counted (the original relied on the garbage collector): a collection and the
// screen fields that name a control both hold it. Positions and sizes are in screen units (a 10000 x
// 10000 grid over the screen) unless a property says pixels, as in the original.

#include "audio/audio_managers.h"
#include "effects/transform_effects.h"

namespace brain {

class UIScreen;
class UIControl;
class InputBase;

enum class UnitsType : u8 { Point, Pixel };
namespace align {
enum : u32 { None = 0, Horizontaly = 0x01, Vertically = 0x02, HorizontalyVertically = 0x03, Right = 0x04,
             Bottom = 0x08, Top = 0x100, Left = 0x200 };
}
typedef u32 AlignModes;
enum class ImageSizeMode : u8 { None, Stretch, Center, Autosize, HorizontalCenter };
enum class MenuItemStyle : u8 { Image, Text, ImageAndText };
enum class MenuItemPlacement : u8 { Horizontal, Vertical, Free };
enum class SliderOrientation : u8 { Horizontal, Vertical };
enum class ScreenBackgroundImageMode : u8 { Normal, FitToScreen };
enum class HorizontalTextAlignment : u8 { Left, Right, Center };
enum class VerticalTextAlignment : u8 { Top, Bottom, Center };
namespace snap {
enum : u32 { None = 0, Left = 1, Right = 2, Up = 4, Down = 8, All = 15 };
}

struct Size {
  f32 width = 0, height = 0;
  Size() = default;
  Size(f32 w, f32 h) : width(w), height(h) {}
  explicit Size(Vector2 v) : width(v.x), height(v.y) {}
};

class ControlCollection;

// IUIControl: what a control needs from its parent (another control or the screen).
class UIParent {
 public:
  virtual ~UIParent() = default;
  virtual Vector2 absolute_position() const = 0;
  virtual Vector2 scale() const = 0;
  virtual Size size_scaled() const = 0;
  virtual Size unscaled_size() const = 0;  // IUIControl.Size
  virtual Color blend_color() const = 0;
  virtual bool accept_controller_input() const = 0;
  virtual ControlCollection& controls() = 0;
  virtual bool cursor_inside() const = 0;
  virtual bool can_focus() const = 0;
  virtual bool check_cursor_inside() = 0;
  virtual UIControl* as_control() { return nullptr; }
};

// Screen units <-> pixels: the screen is MAX_SCREEN x MAX_SCREEN units.
constexpr i32 MAX_SCREEN_UNITS = 10000;
f32 units_to_pixels_x(f32 v);
f32 units_to_pixels_y(f32 v);
f32 pixels_to_units_x(f32 v);
f32 pixels_to_units_y(f32 v);
// NativeResolution / FromNativeResolution: between the settings' NativeScreen size and the back buffer.
f32 native_resolution_x(f32 v);
f32 native_resolution_y(f32 v);
f32 from_native_resolution_x(f32 v);
f32 from_native_resolution_y(f32 v);

class ControlCollection {
 public:
  explicit ControlCollection(UIParent* owner) : owner_(owner) {}
  u32 count() const { return items_.size(); }
  UIControl* operator[](u32 i) const { return items_[i].get(); }
  void add(Ref<UIControl> c);
  void remove(UIControl* c);
  void remove_at(u32 i);
  void insert(u32 i, Ref<UIControl> c);
  void clear();
  bool contains(const UIControl* c) const;
  // Iteration over a snapshot, so controls can change the collection from their callbacks (the C#
  // enumerator read the live list; callbacks there only appended or removed already-visited items).
  Array<Ref<UIControl>> snapshot() const { return items_; }

 private:
  Array<Ref<UIControl>> items_;
  UIParent* owner_;
};

class Margin {
 public:
  explicit Margin(UIControl* owner) : owner_(owner) {}
  f32 left() const { return left_; }
  f32 top() const { return top_; }
  f32 right() const { return right_; }
  f32 bottom() const { return bottom_; }
  void set_left(f32 v);
  void set_top(f32 v);
  void set_right(f32 v);
  void set_bottom(f32 v);
  void clear() { set_left(0); set_top(0); set_bottom(0); set_right(0); }

 private:
  f32 left_ = 0, top_ = 0, right_ = 0, bottom_ = 0;
  UIControl* owner_;
};

class UIControl : public RefCounted, public UIParent, public Hideable {
 public:
  typedef Event<UIControl*> UIEvent;

  UIEvent on_size_changed, on_hide, on_hide_begin, on_show, on_show_begin, on_enter, on_leave, on_accept,
      on_accept_begin, on_double_tap_accept, on_double_tap_accept_begin, on_back, on_cancel, on_controller_action,
      on_focus, on_lost_focus, on_motion_pointer_down, on_motion_pointer_up, on_language_changed, on_screen_start,
      on_initialize_from_content, on_after_initialize_from_content, on_gameplay_mode_changed;
  Delegate<bool(UIControl*, UIControl*)> on_before_control_added;  // false keeps the control out

  explicit UIControl(UIScreen* owner);
  ~UIControl() override;

  String name;
  UIScreen* screen_owner;
  Ref<Sample> show_sound_effect;
  f32 rotation = 0;
  Color background_color = Color::transparent();
  bool use_blend_color_on_background = false;
  bool enabled = true;
  bool cursor_stop = true;
  bool hidden = false;  // invisible, but still updated
  bool cursor_inside_ = false;
  bool blend_color_with_parent = true;
  bool blend_scale_with_parent = true;
  bool can_be_scaled = true;
  i32 controller_action_code = 0;
  Vector2 parent_alignment_offset;
  bool drop_shadow = false;
  Color shadow_color;
  Vector2 shadow_distance{10, 10};
  bool invoke_on_accept_on_motion_up = false;
  bool launch_on_size_changed = true;
  Vector2 pivot_position;
  TransformBlender effects_blender;
  Ref<TransformEffect> show_effect, hide_effect, on_focus_effect, on_accept_effect;
  Margin margins;

  // Hideable (BlinkEffect)
  void set_hidden(bool h) override { hidden = h; }

  // IUIControl
  Vector2 absolute_position() const override;
  Vector2 scale() const override;
  Size size_scaled() const override;
  Size unscaled_size() const override { return size_; }
  Color blend_color() const override;
  bool accept_controller_input() const override;
  ControlCollection& controls() override { return controls_; }
  bool cursor_inside() const override { return cursor_inside_; }
  bool can_focus() const override;
  bool check_cursor_inside() override;
  UIControl* as_control() override { return this; }

  UIParent* parent() const { return parent_; }
  void set_parent(UIParent* p);
  Vector2 position() const { return position_; }
  void set_position(Vector2 p);
  void set_scale(Vector2 s);
  void set_blend_color(Color c) { blend_color_ = c; }
  void set_accept_controller_input(bool v) { accept_controller_input_ = v; }
  virtual bool visible() const { return visible_; }
  virtual void set_visible(bool v);
  Size size() const { return size_; }
  virtual void set_size(Size s);
  void set_size_scaled(Size s) { set_size(Size(s.width * scale().x, s.height * scale().y)); }
  AlignModes parent_alignment() const { return parent_alignment_; }
  void set_parent_alignment(AlignModes a);
  UnitsType unit_type() const;
  void set_unit_type(UnitsType t) { unit_type_ = t; }
  bool has_focus() const;
  bool with_focus() const;
  const Rectangle& client_rect() const { return client_rect_; }
  const Rectangle& client_rect_in_pixels() const { return client_rect_in_pixels_; }

  Size size_in_pixels() const { return units_to_pixels(size_); }
  Size size_in_pixels_scaled() const { return units_to_pixels(size_scaled()); }
  Vector2 position_in_pixels() const { return units_to_pixels(position_); }
  void set_position_in_pixels(Vector2 p) { set_position(pixels_to_units(p)); }
  Vector2 center_in_pixels() const;
  Vector2 center() const;
  virtual BoundingSquare bounding_box() const;
  virtual Vector2 absolute_position_in_pixels() const { return units_to_pixels(absolute_position()); }
  f32 top() const { return position_.y; }
  f32 left() const { return position_.x; }
  f32 right() const { return position_.x + size_.width; }
  f32 bottom() const { return position_.y + size_.height; }
  f32 width() const { return size_.width; }
  f32 height() const { return size_.height; }
  void set_width(f32 w) { set_size(Size(w, size_.height)); }
  void set_height(f32 h) { set_size(Size(size_.width, h)); }
  virtual const String& text() const { return text_; }
  virtual void set_text(StrView t) { text_ = t; }
  virtual const String& text_resource_id() const { return text_resource_id_; }
  virtual void set_text_resource_id(StrView id);

  TransformEffect* effect() const { return effects_blender.count() ? effects_blender[0] : nullptr; }
  void set_effect(Ref<TransformEffect> e);

  // Lifecycle, as in the original.
  void internal_load();
  virtual void initialize_from_content();
  void internal_after_initialize_from_content();
  void internal_update(const BrainGameTime& t);
  void internal_draw();
  virtual void internal_language_changed();
  void internal_gameplay_mode_changed();
  void invalidate_childs_layout();
  void internal_on_screen_start();
  void margin_changed() { need_update_layout_ = true; }
  bool invoke_on_before_control_added(UIControl* c) { return on_before_control_added ? on_before_control_added(this, c) : true; }

  virtual void load() {}
  virtual void begin_draw() {}
  virtual void draw() {}
  virtual void end_draw() {}
  virtual void on_resize() {}
  virtual void update(const BrainGameTime&) {}

  bool any_child_allows_focus();
  void update_layout();
  virtual void un_focus();
  virtual void parent_changed() {}
  virtual void focus();
  void apply_single_effect(TransformEffect* e);
  void apply_effects(TransformBlender& b) { blend_color_ = b.color(); }
  void send_to_back();
  void bring_to_front();
  void scale_childs(Vector2 factor);
  virtual void show();
  virtual void hide();

  Vector2 units_to_pixels(Vector2 v) const { return Vector2(units_to_pixels_x(v.x), units_to_pixels_y(v.y)); }
  Size units_to_pixels(Size s) const { return Size(units_to_pixels_x(s.width), units_to_pixels_y(s.height)); }
  Vector2 pixels_to_units(Vector2 v) const { return Vector2(pixels_to_units_x(v.x), pixels_to_units_y(v.y)); }
  Size pixels_to_units(Size s) const { return Size(pixels_to_units_x(s.width), pixels_to_units_y(s.height)); }
  Vector2 native_resolution(Vector2 v) const { return Vector2(native_resolution_x(v.x), native_resolution_y(v.y)); }
  Size native_resolution(Size s) const { return Size(native_resolution_x(s.width), native_resolution_y(s.height)); }
  Vector2 from_native_resolution(Vector2 v) const { return Vector2(from_native_resolution_x(v.x), from_native_resolution_y(v.y)); }

 protected:
  enum class EffectContext : u8 { None, Hidding, Showing, Focus };
  static constexpr i32 ONACCEPT_EFFECT_IDX = 0, ONFOCUS_EFFECT_IDX = 1;

  void initialize_from_content(StrView content_name);  // from Settings.NavigatorControlContentFolder
  void initialize_from_content(StrView folder, StrView content_name);
  // GetContentPropertyValue: the value under <Properties presentationMode=""> overridden by the one
  // for the current presentation mode.
  const Field* content_property(StrView name) const;
  String content_string(StrView name, StrView def) const;
  f32 content_float(StrView name, f32 def) const;
  i32 content_int(StrView name, i32 def) const;
  bool content_bool(StrView name, bool def) const;
  Color content_color(StrView name, Color def) const;
  Vector2 content_vector2(StrView name, Vector2 def) const;
  void update_current_effect(const BrainGameTime& t);
  void update_effects(const BrainGameTime& t);
  SpriteBatch& sprite_batch() const;
  void invoke_on_accept() { on_accept(this); }
  void invoke_on_accept_begin() { on_accept_begin(this); }
  void invoke_on_show() { on_show(this); }
  void invoke_on_hide() { on_hide(this); }
  void invoke_on_double_tap_accept() { on_double_tap_accept(this); }
  void invoke_on_double_tap_accept_begin() { on_double_tap_accept_begin(this); }

  bool busy_ = false;
  const Record* control_content_root_ = nullptr;
  Ref<TransformEffect> current_effect_;
  EffectContext current_effect_context_ = EffectContext::None;

 private:
  bool active() const { return enabled && !busy_; }
  void process_controller();
  void hide_effect_ended();
  void show_effect_ended();
  void on_accept_effect_ended(void*);
  void initialize_from_record();
  void set_client_rect(const Rectangle& r);

  ControlCollection controls_;  // initialised with `this` in the constructor
  TransformBlender events_effects_blender_;
  Size size_;
  UnitsType unit_type_ = UnitsType::Point;
  bool visible_ = true;
  Color blend_color_ = Color::white();
  Vector2 scale_{1, 1};
  bool accept_controller_input_ = true;
  bool cursor_down_on_control_ = false;
  Rectangle client_rect_, client_rect_in_pixels_;
  UIParent* parent_ = nullptr;
  String text_, text_resource_id_;
  Vector2 position_;
  AlignModes parent_alignment_ = align::None;
  bool need_update_layout_ = true;
};

class UITimer : public UIControl {
 public:
  UIEvent on_timer;
  f64 time = 0;
  bool snooze = false;
  bool raises_on_timer_when_starts = false;

  UITimer(UIScreen* owner, f64 time = 0, bool snooze = false);
  void update(const BrainGameTime& t) override;
  void reset() { elapsed_ = raises_on_timer_when_starts ? time : 0; }

 private:
  f64 elapsed_ = 0;
};

}  // namespace brain
