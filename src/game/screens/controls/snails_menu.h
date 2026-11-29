#pragma once
// Port of SnailsEngine/Screens/CommonControls: UISnailsMenu, UISnailsMenuItem, UISnailsMenuTitle,
// UIBackButton, UISnailsSliderMenuItem and UISnailsSlider.

#include "screens/controls/screen_bars.h"

namespace snails {

using namespace brain;

class UISnailsMenu;

class UIBackButton : public UIButton {
 public:
  enum class ButtonScreenAlignment : u8 { None, BottomLeft, BottomRight };
  explicit UIBackButton(UIScreen* owner);
  ButtonScreenAlignment screen_alignment() const { return screen_alignment_; }
  void set_screen_alignment(ButtonScreenAlignment a);

 private:
  Ref<UIImage> img_back_;
  ButtonScreenAlignment screen_alignment_ = ButtonScreenAlignment::None;
};

class UISnailsMenuTitle : public UIControl {
 public:
  enum class TitleSize : u8 { Medium, Big };
  static constexpr Color TITLE_COLOR{255, 240, 26, 255};

  explicit UISnailsMenuTitle(UIScreen* owner);
  bool show_subtitle() const { return show_subtitle_; }
  void set_show_subtitle(bool v);
  void set_visible(bool v) override;
  const String& text_resource_id() const override { return lbl_title_->text_resource_id(); }
  void set_text_resource_id(StrView id) override { lbl_title_->set_text_resource_id(id); }
  void set_subtitle_text_resource_id(StrView id) { lbl_subtitle_->set_text_resource_id(id); }
  void set_subtitle_text(StrView t) { lbl_subtitle_->set_text(t); }
  TitleSize board_size() const { return board_size_; }
  void set_board_size(TitleSize s);
  void set_title_scale(Vector2 s);  // `new Scale`: scales the board and the title label too

 private:
  void on_part_hide(UIControl*);
  void on_screen_start_handler(UIControl*) { set_title_scale(Vector2(1, 1)); }
  Ref<UITextFontLabel> lbl_title_, lbl_subtitle_;
  Ref<UIImage> img_title_back_;
  const TextFont *title_font_ = nullptr, *subtitle_font_ = nullptr;
  TitleSize board_size_ = TitleSize::Medium;
  bool show_subtitle_ = false;
};

class UISnailsMenuItem : public UIMenuItem {
 public:
  static constexpr Vector2 DEFAULT_SCALE{0.9f, 0.9f};
  static constexpr f32 SELECTED_ITEM_SCALE = 1.0f;

  UIEvent on_select;
  UIInstructionLabel::LabelActionTypes instruction_label_type = UIInstructionLabel::LabelActionTypes::Accept;
  bool auto_hide_menu = true;

  UISnailsMenuItem(UIScreen* owner, StrView text_resource_id, const TextFont* font, UISnailsMenu* menu_owner, bool allows_selection);
  UISnailsMenu* snails_menu_owner() const { return snails_menu_owner_; }
  bool item_with_focus() const { return with_focus_; }  // `new WithFocus`
  UITextFontLabel* text_label() const { return static_cast<UITextFontLabel*>(label()); }

  virtual void initialize();
  void invoke_on_select() { on_select(this); }
  void show() override;
  virtual void reset();
  void hide() override;
  virtual void got_focus();

 private:
  void on_accept_begin_handler(UIControl*) { if (item_selected_sample_) item_selected_sample_->play(); }
  UISnailsMenu* snails_menu_owner_;
  Ref<Sample> item_selected_sample_, item_focus_sample_;
  bool with_focus_ = false;
};

class UISnailsSlider : public UISlider {
 public:
  bool play_changed_sound = false;
  explicit UISnailsSlider(UIScreen* owner);

 private:
  void on_changed_ended(UIControl*) { if (play_changed_sound && slider_sample_) slider_sample_->stop(); }
  void on_changed(UIControl*) { if (play_changed_sound && slider_sample_) slider_sample_->play(); }
  Ref<Sample> slider_sample_;
};

class UISnailsSliderMenuItem : public UISnailsMenuItem {
 public:
  UIEvent on_value_changed, on_value_changed_ended;

  UISnailsSliderMenuItem(UIScreen* owner, UISnailsMenu* menu_owner);
  f32 value() const { return slider_->value(); }
  void set_value(f32 v) { slider_->set_value(v); }
  bool play_changed_sound() const { return slider_->play_changed_sound; }
  void set_play_changed_sound(bool v) { slider_->play_changed_sound = v; }
  void reset() override;
  void got_focus() override;

 protected:
  void resize() override;

 private:
  void slider_on_lost_focus(UIControl*) { on_lost_focus(this); }
  void slider_on_focus(UIControl*) { on_focus(this); }
  void slider_on_value_changed(UIControl*) { on_value_changed(this); }
  void slider_on_value_changed_ended(UIControl*) { on_value_changed_ended(this); }
  Ref<UISnailsSlider> slider_;
  Ref<UITextFontLabel> plus_label_;
};

class UISnailsMenu : public UIControl {
 public:
  enum class MenuItemSize : u8 { Medium, Big };
  static constexpr f32 MENU_ITEMS_SPACING = -130.0f;

  UIEvent on_menu_shown_begin, on_menu_shown, on_item_selected_begin, on_menu_hide_begin, on_back_pressed;
  i32 idx_last_item_selected = 0;
  i32 default_item_index = -1;
  MenuItemSize item_size = MenuItemSize::Medium;

  explicit UISnailsMenu(UIScreen* owner);
  const TextFont* menu_items_font() const { return items_font_; }
  const TextFont* menu_items_font_unselected() const { return items_font_unselected_; }
  UISnailsMenuItem* item_selected() const { return item_selected_; }
  i32 columns() const { return menu_->columns; }
  void set_columns(i32 c) { menu_->columns = c; }
  i32 item_count() const { return (i32)menu_->items.count(); }
  UISnailsMenuItem* item(i32 i) const { return static_cast<UISnailsMenuItem*>(menu_->items[(u32)i]); }
  UISnailsMenuTitle::TitleSize title_size() const { return title_->board_size(); }
  void set_title_size(UISnailsMenuTitle::TitleSize s) { title_->set_board_size(s); }
  UISnailsMenuTitle* title() const { return title_.get(); }
  bool with_back_button() const { return btn_back_->visible(); }
  void set_with_back_button(bool v) { btn_back_->set_visible(v); }
  const String& text_resource_id() const override { return title_->text_resource_id(); }
  void set_text_resource_id(StrView id) override { title_->set_text_resource_id(id); }
  void set_visible(bool v) override;
  void initialize_from_content() override;

  void show_without_effects();
  void show() override;
  void hide() override;
  UISnailsMenuItem* add_menu_item(StrView text_resource_id, UIEvent::Handler accept, u32 controller_action,
                                  bool autohide_menu = true, bool should_create = true);
  UISnailsSliderMenuItem* add_slider_item(StrView text_resource);
  void update_size();
  void set_focus(i32 idx);
  void set_focus(UISnailsMenuItem* item);
  void set_focus_on_last_selected_item();

 private:
  void init_menu_item(UISnailsMenuItem* item, UIEvent::Handler accept, u32 controller_action, bool with_accept);
  void btn_back_on_accept(UIControl*);
  void on_initialize_from_content_handler(UIControl*);
  void on_screen_start_handler(UIControl*) { update_size(); }
  void show_timer_on_timer(UIControl*);
  void last_item_on_show(UIControl*);
  void item_on_lost_focus(UIControl* sender);
  void item_on_focus(UIControl* sender);
  void reset_all();
  void item_on_accept(UIControl* sender);
  void item_on_accept_begin(UIControl* sender);
  void hide_timer_on_timer(UIControl*);
  void invoke_item_selected() { if (item_selected_) item_selected_->invoke_on_select(); }
  i32 item_index(const UISnailsMenuItem* item) const;

  Ref<UIMenu> menu_;
  Ref<UITimer> tmr_show_, hide_timer_;
  i32 idx_last_item_shown_ = -1;
  Ref<UISnailsMenuTitle> title_;
  Ref<Sample> menu_closed_sample_, menu_shown_sound_;
  Ref<UIBackButton> btn_back_;
  const TextFont *items_font_ = nullptr, *items_font_unselected_ = nullptr;
  UISnailsMenuItem* item_selected_ = nullptr;
  f32 title_menu_spacing_ = 0;
  bool back_pressed_ = false;
};

}  // namespace snails
