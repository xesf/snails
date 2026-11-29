#pragma once
// Port of BrainEngine.UI.Controls: UIPanel, UIMask, UILabel, UISpriteFontLabel, UITextFontLabel, UIImage,
// UIButton, UIMenu, UIMenuItem and UIMenuItemCollection.
//
// C# base constructors dispatch virtual calls to the derived class; C++ ones do not. Where the result
// differs, the derived constructor repeats the call (noted at each place).

#include "graphics/sprite_animation.h"
#include "resources/text_font.h"
#include "ui/ui_control.h"

namespace brain {

class RenderMask;
class SpriteFont;

class UIPanel : public UIControl {
 public:
  explicit UIPanel(UIScreen* owner) : UIControl(owner) {}
  UIPanel(UIScreen* owner, Vector2 position) : UIControl(owner) { set_position(position); }
};

class UIMask : public UIControl {
 public:
  enum class MaskAction : u8 { Apply, Remove };
  MaskAction action = MaskAction::Apply;

  explicit UIMask(UIScreen* owner, StrView sprite_name = StrView());
  ~UIMask() override;
  void update(const BrainGameTime& t) override;
  void draw() override;

 private:
  RenderMask* mask_ = nullptr;
};

class UILabel : public UIControl {
 public:
  static constexpr char LINE_SEPARATOR = '|';

  explicit UILabel(UIScreen* owner);

  void set_text(StrView t) override;
  const Array<String>& text_lines() const { return text_lines_; }
  i32 line_count() const { return (i32)text_lines_.size(); }
  bool autosize() const { return autosize_; }
  void set_autosize(bool v);
  HorizontalTextAlignment horizontal_alignment() const { return h_align_; }
  void set_horizontal_alignment(HorizontalTextAlignment a);
  VerticalTextAlignment vertical_alignment() const { return v_align_; }
  void set_vertical_alignment(VerticalTextAlignment a);

 protected:
  virtual void calculate_size() {}
  bool autosize_ = false;
  Array<String> text_lines_;

 private:
  HorizontalTextAlignment h_align_ = HorizontalTextAlignment::Left;
  VerticalTextAlignment v_align_ = VerticalTextAlignment::Top;
};

class UISpriteFontLabel : public UILabel {
 public:
  const SpriteFont* font = nullptr;

  explicit UISpriteFontLabel(UIScreen* owner, const SpriteFont* font = nullptr, StrView text = StrView());
  UISpriteFontLabel(UIScreen* owner, StrView font_resource, StrView text);
  void draw() override;

 protected:
  void calculate_size() override;

 private:
  void initialize(const SpriteFont* f, StrView text);
};

class UITextFontLabel : public UILabel {
 public:
  explicit UITextFontLabel(UIScreen* owner);
  UITextFontLabel(UIScreen* owner, const TextFont* font, StrView text = StrView());

  const TextFont* font() const { return font_; }
  void set_font(const TextFont* f);
  f32 line_spacing() const { return line_spacing_; }
  void set_line_spacing(f32 v);
  void set_size(Size s) override;
  void draw() override;

 protected:
  void calculate_size() override;
  f32 measure_width() const;
  f32 measure_height() const;

 private:
  f32 spacing() const { return (font_ ? (f32)font_->line_height() : 0.0f) + line_spacing_in_pixels_; }
  const TextFont* font_ = nullptr;
  f32 line_spacing_ = 0, line_spacing_in_pixels_ = 0;
  Array<Vector2> line_positions_;  // pixels
};

class UIImage : public UIControl {
 public:
  Event<> on_last_frame;
  String resource_name;  // loaded from the temporary cache by load()
  bool animate = true;
  Vector2 offset;
  bool use_hot_spot = false;

  explicit UIImage(UIScreen* owner, const Sprite* sprite = nullptr);
  UIImage(UIScreen* owner, StrView resource_name, StrView cache);
  explicit UIImage(UIScreen* owner, const char* resource_name) : UIImage(owner, StrView(resource_name), "static") {}
  ~UIImage() override;

  i32 frame_count() const { return animation_->frame_count(); }
  i32 current_frame() const { return animation_->current_frame; }
  void set_current_frame(i32 f) { animation_->current_frame = f; }
  ImageSizeMode size_mode() const { return size_mode_; }
  void set_size_mode(ImageSizeMode m);
  const Sprite* sprite() const { return animation_ ? animation_->sprite : nullptr; }
  void set_sprite(const Sprite* s);
  SpriteAnimation* animation() const { return animation_.get(); }

  Vector2 absolute_position_in_pixels() const override;
  BoundingSquare bounding_box() const override;
  void parent_changed() override;
  void on_resize() override { calculate_size(); }
  void load() override;
  void update(const BrainGameTime& t) override;
  void draw() override;

 private:
  void initialize(const Sprite* s);
  void animation_last_frame() { on_last_frame(); }
  void draw_at(Vector2 position, Vector2 sprite_offset, Color color);
  Vector2 sprite_offset() const;
  void calculate_size();
  Ref<SpriteAnimation> animation_;
  ImageSizeMode size_mode_ = ImageSizeMode::None;
};

class UIButton : public UIControl {
 public:
  UIEvent on_press, on_before_press, on_double_press, on_before_double_press;
  Ref<UIImage> image;
  Ref<TransformEffect> press_effect;
  Ref<Sample> press_sound;

  explicit UIButton(UIScreen* owner, StrView sprite_resource = StrView());
  ~UIButton() override;

  ImageSizeMode size_mode() const { return size_mode_; }
  void set_size_mode(ImageSizeMode m);
  const Sprite* sprite() const { return enabled_sprite_; }
  void set_sprite(const Sprite* s);
  const Sprite* disabled_sprite() const { return disabled_sprite_ ? disabled_sprite_ : enabled_sprite_; }
  void set_disabled_sprite(const Sprite* s);
  // `new` members of the original: they hide the UIControl fields of the same name.
  void set_controller_action_code(i32 code);
  void set_enabled(bool e);
  TransformEffect* effect() const { return image->effect(); }
  void set_effect(Ref<TransformEffect> e) { image->set_effect(move(e)); }
  void set_image_resource(StrView res);
  i32 current_frame() const { return image->current_frame(); }
  void set_current_frame(i32 f) { image->set_current_frame(f); }
  i32 frame_count() const { return image->frame_count(); }
  bool animate_image() const { return image->animate; }
  void set_animate_image(bool v) { image->animate = v; }
  Vector2 image_position() const { return image->position(); }
  void set_image_position(Vector2 p) { image->set_position(p); }
  void set_text(StrView text, StrView font_resource);  // SetText(text, fontResourceName)
  using UIControl::set_text;

  void update(const BrainGameTime& t) override;

 private:
  void compute_size();
  void image_on_accept(UIControl*);
  void on_accept_begin_handler(UIControl*) { on_before_press(this); }
  void on_double_tap_accept_handler(UIControl*);
  void on_double_tap_accept_begin_handler(UIControl*) { on_before_double_press(this); }
  void start_press_effect();
  void press_effect_on_end(void*);
  const Sprite* enabled_sprite_ = nullptr;
  const Sprite* disabled_sprite_ = nullptr;
  ImageSizeMode size_mode_ = ImageSizeMode::None;
  Ref<UITextFontLabel> caption_;
};

class UIMenu;
class UIMenuItem;

class UIMenuItemCollection {
 public:
  explicit UIMenuItemCollection(UIMenu* owner) : owner_(owner) {}
  u32 count() const { return items_.size(); }
  UIMenuItem* operator[](u32 i) const { return items_[i].get(); }
  void add(Ref<UIMenuItem> item);
  void remove(UIMenuItem* item);
  void clear();
  const Ref<UIMenuItem>* begin() const { return items_.begin(); }
  const Ref<UIMenuItem>* end() const { return items_.end(); }

 private:
  Array<Ref<UIMenuItem>> items_;
  UIMenu* owner_;
};

class UIMenuItem : public UIControl {
 public:
  UIEvent on_press;
  i32 identifier = 0;
  MenuItemStyle style = MenuItemStyle::Text;

  UIMenuItem(UIScreen* owner, StrView text_resource_id, const SpriteFont* font);
  UIMenuItem(UIScreen* owner, StrView text_resource_id, const TextFont* font);

  UIMenu* menu_owner() const;
  UILabel* label() const { return label_.get(); }
  const Sprite* image() const { return sprite_; }
  void set_image(const Sprite* s);
  void set_blend_color(Color c);  // `new BlendColor`: also tints the label
  Vector2 text_scale() const { return label_ ? label_->scale() : Vector2(1, 1); }
  void set_text_scale(Vector2 s);
  void set_enabled(bool e);  // `new Enabled`: repositions the menu's items
  i32 hot_spot_bb_index() const { return hot_spot_bb_index_; }
  void set_hot_spot_bb_index(i32 i);

  const String& text_resource_id() const override { return label_->text_resource_id(); }
  void set_text_resource_id(StrView id) override { label_->set_text_resource_id(id); }
  const String& text() const override { return label_->text(); }
  void set_text(StrView t) override { label_->set_text(t); }
  BoundingSquare bounding_box() const override;
  void update(const BrainGameTime& t) override;

 protected:
  virtual void resize();
  Ref<UIImage> background_image_;

 private:
  void initialize(StrView text_resource_id, Ref<UILabel> label);
  const Sprite* sprite_ = nullptr;
  i32 hot_spot_bb_index_ = 0;
  Ref<UILabel> label_;
};

class UIMenu : public UIControl {
 public:
  UIMenuItemCollection items;
  Ref<TransformEffect> item_on_focus_effect;
  bool show_disabled_items = true;
  f32 item_spacing = 0;
  i32 columns = 1;

  explicit UIMenu(UIScreen* owner);
  UIMenuItem* selected_item() const { return selected_item_; }
  MenuItemPlacement item_placement() const { return item_placement_; }
  void set_item_placement(MenuItemPlacement p);

  void load() override { reposition_items(); }
  void update(const BrainGameTime& t) override;
  void refresh() { reposition_items(); }
  void reposition_items();
  void adjust_size_to_fit_items();
  void on_item_enter(UIControl* sender);
  void on_item_leave(UIControl*) { selected_item_ = nullptr; }

 private:
  MenuItemPlacement item_placement_ = MenuItemPlacement::Horizontal;
  UIMenuItem* selected_item_ = nullptr;
};

}  // namespace brain
