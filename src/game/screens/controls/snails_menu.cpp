#include "screens/controls/snails_menu.h"

#include "configuration/game_settings.h"
#include "effects/game_effects.h"
#include "resources/resource_manager.h"
#include "screens/snails_screen.h"

namespace snails {

static ResourceManager& rm() { return *services().resources; }

// --- UIBackButton ------------------------------------------------------------------------------------

UIBackButton::UIBackButton(UIScreen* owner) : UIButton(owner) {
  img_back_ = make_ref<UIImage>(owner, StrView("spriteset/button-icons/MenuBackIcon"), StrView(CACHE_STATIC));
  img_back_->set_effect(make_ref<HooverEffect>(0.2f, 0.5f, -90.0f));
  controls().add(img_back_);
  set_size(img_back_->size());
  set_controller_action_code((i32)InputBase::Back);
  press_effect = make_ref<ColorEffect>(Color::white(), Color(128, 128, 128, 255), 0.4f, true, Color::white(), 130);
  show_effect = make_ref<SquashEffect>(0.85f, 4.0f, 0.03f, blend_color(), scale());
  press_sound = rm().sample(audio_tags::MENU_ITEM_SELECTED, CACHE_STATIC);
}

void UIBackButton::set_screen_alignment(ButtonScreenAlignment a) {
  screen_alignment_ = a;
  if (a == ButtonScreenAlignment::BottomLeft) {
    set_parent_alignment(align::Left | align::Bottom);
    margins.set_left(150);
    margins.set_bottom(250);
  } else if (a == ButtonScreenAlignment::BottomRight) {
    set_parent_alignment(align::Right | align::Bottom);
    margins.set_right(150);
    margins.set_bottom(250);
  }
}

// --- UISnailsMenuTitle -------------------------------------------------------------------------------

UISnailsMenuTitle::UISnailsMenuTitle(UIScreen* owner) : UIControl(owner) {
  title_font_ = rm().text_font("fonts/main-font-big", CACHE_STATIC);
  subtitle_font_ = rm().text_font("fonts/main-font-small", CACHE_STATIC);
  img_title_back_ = make_ref<UIImage>(owner);
  img_title_back_->name = "_imgTitleBack";
  img_title_back_->set_position(Vector2(0.0f, -150.0f));
  img_title_back_->set_parent_alignment(align::HorizontalyVertically);
  img_title_back_->on_hide.add(UIEvent::Handler::bind<UISnailsMenuTitle, &UISnailsMenuTitle::on_part_hide>(this));
  controls().add(img_title_back_);
  lbl_title_ = make_ref<UITextFontLabel>(owner, title_font_, "");
  lbl_title_->name = "_lblTitle";
  lbl_title_->set_blend_color(TITLE_COLOR);
  lbl_title_->set_scale(Vector2(1, 1));
  lbl_title_->set_parent_alignment(align::HorizontalyVertically);
  lbl_title_->on_hide.add(UIEvent::Handler::bind<UISnailsMenuTitle, &UISnailsMenuTitle::on_part_hide>(this));
  controls().add(lbl_title_);
  lbl_subtitle_ = make_ref<UITextFontLabel>(owner, subtitle_font_, "");
  lbl_subtitle_->name = "_lblSubTitle";
  lbl_subtitle_->set_blend_color(TITLE_COLOR);
  lbl_subtitle_->set_scale(Vector2(1, 1));
  lbl_subtitle_->set_parent_alignment(align::Horizontaly | align::Bottom);
  lbl_subtitle_->on_hide.add(UIEvent::Handler::bind<UISnailsMenuTitle, &UISnailsMenuTitle::on_part_hide>(this));
  lbl_subtitle_->margins.set_bottom(300);
  controls().add(lbl_subtitle_);
  set_parent_alignment(align::Horizontaly);
  set_size(img_title_back_->size());
  set_accept_controller_input(false);
  set_board_size(TitleSize::Medium);
  name = "_menuTitle";
  show_effect = make_ref<SquashEffect>(0.85f, 4.0f, 0.03f, blend_color(), Vector2(1, 1));
  hide_effect = make_ref<PopOutEffect>(Vector2(1.2f, 1.2f), 6.0f);
  on_screen_start.add(UIEvent::Handler::bind<UISnailsMenuTitle, &UISnailsMenuTitle::on_screen_start_handler>(this));
}

void UISnailsMenuTitle::set_show_subtitle(bool v) {
  show_subtitle_ = v;
  if (v) {
    lbl_subtitle_->set_visible(true);
    lbl_title_->set_parent_alignment(align::Top | align::Horizontaly);
    lbl_title_->margins.set_top(200);
  } else {
    lbl_subtitle_->set_visible(false);
    lbl_title_->set_parent_alignment(align::HorizontalyVertically);
    lbl_title_->margins.set_bottom(0);
  }
}

void UISnailsMenuTitle::set_visible(bool v) {
  UIControl::set_visible(v);
  if (lbl_title_) lbl_title_->set_visible(v);
  if (img_title_back_) img_title_back_->set_visible(v);
}

void UISnailsMenuTitle::set_board_size(TitleSize s) {
  board_size_ = s;
  img_title_back_->set_sprite(rm().sprite("spriteset/boards", s == TitleSize::Big ? "MenuTitleBig" : "MenuTitleMedium", CACHE_STATIC));
  set_size(img_title_back_->size());
}

void UISnailsMenuTitle::set_title_scale(Vector2 s) {
  img_title_back_->set_scale(s);
  lbl_title_->set_scale(Vector2(1, 1) * s);
  set_scale(s);
}

void UISnailsMenuTitle::on_part_hide(UIControl*) {
  if (!img_title_back_->visible() && !lbl_title_->visible()) UIControl::set_visible(false);
}

// --- UISnailsMenuItem --------------------------------------------------------------------------------

UISnailsMenuItem::UISnailsMenuItem(UIScreen* owner, StrView text_resource_id, const TextFont* font, UISnailsMenu* menu_owner,
                                   bool allows_selection)
    : UIMenuItem(owner, text_resource_id, font), snails_menu_owner_(menu_owner) {
  set_hot_spot_bb_index(0);
  set_image(rm().sprite("spriteset/boards", menu_owner->item_size == UISnailsMenu::MenuItemSize::Big ? "MenuItemBig" : "MenuItemMedium",
                        CACHE_STATIC));
  auto_hide_menu = true;
  invoke_on_accept_on_motion_up = true;
  if (allows_selection) on_accept_begin.add(UIEvent::Handler::bind<UISnailsMenuItem, &UISnailsMenuItem::on_accept_begin_handler>(this));
  item_selected_sample_ = rm().sample(audio_tags::MENU_ITEM_SELECTED, CACHE_STATIC);
  initialize();  // C# dispatched to an override; neither subclass overrides Initialize
  if (!settings().use_touch) item_focus_sample_ = rm().sample(audio_tags::MENU_ITEM_FOCUS, CACHE_STATIC);
}

void UISnailsMenuItem::initialize() {
  reset();
  set_text_scale(Vector2(1, 1));
  set_parent_alignment(align::Horizontaly);
  instruction_label_type = UIInstructionLabel::LabelActionTypes::Accept;
  show_effect = make_ref<SquashEffect>(0.73f, 4.0f, 0.04f, blend_color(), scale());
  hide_effect = make_ref<PopOutEffect>(Vector2(1.2f, 1.2f), 6.0f, blend_color(), scale());
  label()->set_blend_color(colors::MenuItem);
  resize();
  set_scale(DEFAULT_SCALE);
}

void UISnailsMenuItem::show() {
  set_scale(DEFAULT_SCALE);
  label()->set_blend_color(colors::MenuItem);
  UIMenuItem::show();
}

void UISnailsMenuItem::reset() {
  set_scale(DEFAULT_SCALE);
  label()->set_effect(Ref<TransformEffect>());
  label()->set_blend_color(colors::MenuItem);
  label()->blend_scale_with_parent = false;
  set_effect(Ref<TransformEffect>());
  with_focus_ = false;
  text_label()->set_font(snails_menu_owner_->menu_items_font_unselected());
}

void UISnailsMenuItem::hide() {
  label()->blend_scale_with_parent = true;
  text_label()->set_font(snails_menu_owner_->menu_items_font());
  UIMenuItem::hide();
}

void UISnailsMenuItem::got_focus() {
  set_effect(make_ref<ScaleEffect>(DEFAULT_SCALE, 2.0f, Vector2(SELECTED_ITEM_SCALE, SELECTED_ITEM_SCALE), false));
  label()->set_blend_color(colors::MenuItemSelected);
  label()->blend_scale_with_parent = true;
  text_label()->set_font(snails_menu_owner_->menu_items_font());
  with_focus_ = true;
  if (item_focus_sample_) item_focus_sample_->play();
}

// --- UISnailsSlider ----------------------------------------------------------------------------------

UISnailsSlider::UISnailsSlider(UIScreen* owner) : UISlider(owner, "spriteset/boards/Slider", "spriteset/boards/SliderManipulator") {
  set_parent_alignment(align::Horizontaly);
  set_slider_slot_to_sprite_bb(true);
  on_value_changed_ended.add(UIEvent::Handler::bind<UISnailsSlider, &UISnailsSlider::on_changed_ended>(this));
  on_value_changed.add(UIEvent::Handler::bind<UISnailsSlider, &UISnailsSlider::on_changed>(this));
  slider_sample_ = rm().sample(audio_tags::SLIDER_VALUE_CHANGED, CACHE_STATIC);
}

// --- UISnailsSliderMenuItem --------------------------------------------------------------------------

UISnailsSliderMenuItem::UISnailsSliderMenuItem(UIScreen* owner, UISnailsMenu* menu_owner)
    : UISnailsMenuItem(owner, StrView(), nullptr, menu_owner, false) {
  set_hot_spot_bb_index(1);
  set_image(nullptr);  // clears the board image's sprite (UIMenuItem.Image quirk)
  slider_ = make_ref<UISnailsSlider>(owner);
  slider_->on_value_changed.add(UIEvent::Handler::bind<UISnailsSliderMenuItem, &UISnailsSliderMenuItem::slider_on_value_changed>(this));
  slider_->on_value_changed_ended.add(
      UIEvent::Handler::bind<UISnailsSliderMenuItem, &UISnailsSliderMenuItem::slider_on_value_changed_ended>(this));
  slider_->on_focus.add(UIEvent::Handler::bind<UISnailsSliderMenuItem, &UISnailsSliderMenuItem::slider_on_focus>(this));
  slider_->on_lost_focus.add(UIEvent::Handler::bind<UISnailsSliderMenuItem, &UISnailsSliderMenuItem::slider_on_lost_focus>(this));
  controls().add(slider_);
  plus_label_ = make_ref<UITextFontLabel>(owner, menu_owner->menu_items_font_unselected());
  plus_label_->set_text("+");
  plus_label_->set_parent_alignment(align::Right);
  plus_label_->margins.set_right(native_resolution_x(150));
  plus_label_->set_position(native_resolution(Vector2(0, 340)));
  slider_->controls().add(plus_label_);
  label()->set_parent_alignment(align::None);
  label()->set_position(native_resolution(Vector2(250, 340)));
  label()->bring_to_front();
  set_size(slider_->size());
  auto_hide_menu = false;
  background_image_ = Ref<UIImage>(slider_->image());
  reset();
}

void UISnailsSliderMenuItem::reset() {
  UISnailsMenuItem::reset();
  if (plus_label_) {
    plus_label_->set_font(snails_menu_owner()->menu_items_font_unselected());
    plus_label_->set_blend_color(colors::MenuItem);
    plus_label_->blend_scale_with_parent = false;
  }
}

void UISnailsSliderMenuItem::resize() {
  UISnailsMenuItem::resize();
  if (slider_) set_size(slider_->size());
}

void UISnailsSliderMenuItem::got_focus() {
  UISnailsMenuItem::got_focus();
  plus_label_->set_blend_color(colors::MenuItemSelected);
  plus_label_->blend_scale_with_parent = true;
  plus_label_->set_font(snails_menu_owner()->menu_items_font());
}

// --- UISnailsMenu ------------------------------------------------------------------------------------

UISnailsMenu::UISnailsMenu(UIScreen* owner) : UIControl(owner) {
  idx_last_item_selected = 0;
  default_item_index = -1;
  drop_shadow = false;
  item_size = MenuItemSize::Medium;
  on_screen_start.add(UIEvent::Handler::bind<UISnailsMenu, &UISnailsMenu::on_screen_start_handler>(this));
  on_initialize_from_content.add(UIEvent::Handler::bind<UISnailsMenu, &UISnailsMenu::on_initialize_from_content_handler>(this));
  menu_closed_sample_ = rm().sample(audio_tags::MENU_CLOSED, CACHE_STATIC);
  menu_shown_sound_ = rm().sample(audio_tags::MENU_SHOWN, CACHE_STATIC);
  set_parent_alignment(align::Horizontaly);
  idx_last_item_shown_ = -1;
  tmr_show_ = make_ref<UITimer>(owner, 10, true);
  tmr_show_->enabled = false;
  tmr_show_->on_timer.add(UIEvent::Handler::bind<UISnailsMenu, &UISnailsMenu::show_timer_on_timer>(this));
  controls().add(tmr_show_);
  hide_timer_ = make_ref<UITimer>(owner, 400, false);
  hide_timer_->enabled = false;
  hide_timer_->on_timer.add(UIEvent::Handler::bind<UISnailsMenu, &UISnailsMenu::hide_timer_on_timer>(this));
  controls().add(hide_timer_);
  items_font_ = rm().text_font("fonts/main-font-medium", CACHE_STATIC);
  items_font_unselected_ = rm().text_font("fonts/main-font-medium-2", CACHE_STATIC);
  title_ = make_ref<UISnailsMenuTitle>(owner);
  title_->set_accept_controller_input(true);
  controls().add(title_);
  btn_back_ = make_ref<UIBackButton>(owner);
  btn_back_->set_effect(make_ref<HooverEffect>(0.2f, 0.5f, -90.0f));
  btn_back_->set_position(Vector2(0, 150));
  btn_back_->on_accept.add(UIEvent::Handler::bind<UISnailsMenu, &UISnailsMenu::btn_back_on_accept>(this));
  btn_back_->set_accept_controller_input(true);
  btn_back_->on_accept_effect = make_ref<ColorEffect>(Color::white(), Color(128, 128, 128, 255), 0.4f, true, Color::white(), 130);
  btn_back_->set_controller_action_code((i32)InputBase::Back);
  title_->controls().add(btn_back_);
  menu_ = make_ref<UIMenu>(owner);
  menu_->show_disabled_items = false;
  menu_->set_parent_alignment(align::Horizontaly);
  menu_->drop_shadow = false;
  menu_->item_spacing = MENU_ITEMS_SPACING;
  controls().add(menu_);
  set_with_back_button(false);
}

void UISnailsMenu::btn_back_on_accept(UIControl*) {
  static_cast<SnailsScreen*>(screen_owner)->disable_input();
  back_pressed_ = true;
  hide();
}

void UISnailsMenu::initialize_from_content() {
  UIControl::initialize_from_content();
  UIControl::initialize_from_content("UISnailsMenu");
}

void UISnailsMenu::on_initialize_from_content_handler(UIControl*) {
  title_menu_spacing_ = content_float("titleMenuSpacing", title_menu_spacing_);
}

void UISnailsMenu::set_visible(bool v) {
  UIControl::set_visible(v);
  if (!visible()) {
    if (title_) title_->set_visible(v);
    if (menu_)
      for (const Ref<UIMenuItem>& it : menu_->items) it->set_visible(v);
  }
}

void UISnailsMenu::show_without_effects() {
  back_pressed_ = false;
  set_visible(true);
  title_->set_visible(true);
  item_selected_ = nullptr;
  idx_last_item_shown_ = -1;
  for (i32 i = 0; i < item_count(); ++i) {
    item(i)->initialize();
    if (item(i)->enabled) item(i)->set_visible(true);
  }
  menu_->refresh();
}

void UISnailsMenu::show() {
  back_pressed_ = false;
  if (visible()) return;
  on_menu_shown_begin(this);
  item_selected_ = nullptr;
  set_visible(true);
  tmr_show_->reset();
  idx_last_item_shown_ = -1;
  title_->show();
  tmr_show_->enabled = true;  // the items show one by one
  if (item_count() > 0) {
    UIEvent::Handler h = UIEvent::Handler::bind<UISnailsMenu, &UISnailsMenu::last_item_on_show>(this);
    UISnailsMenuItem* last = item(item_count() - 1);
    last->on_show.remove(h);
    last->on_show.add(h);
  }
  for (i32 i = 0; i < item_count(); ++i)
    if (item(i)->enabled) item(i)->initialize();
  menu_->refresh();
  if (menu_shown_sound_) menu_shown_sound_->play();
}

void UISnailsMenu::hide() {
  if (menu_closed_sample_) menu_closed_sample_->play();
  set_accept_controller_input(false);
  for (const Ref<UIMenuItem>& it : menu_->items) it->hide();
  title_->hide();
  hide_timer_->enabled = true;
  on_menu_hide_begin(this);
}

UISnailsMenuItem* UISnailsMenu::add_menu_item(StrView text_resource_id, UIEvent::Handler accept, u32 controller_action,
                                              bool autohide_menu, bool should_create) {
  if (!should_create) return nullptr;
  Ref<UISnailsMenuItem> item = make_ref<UISnailsMenuItem>(screen_owner, text_resource_id, items_font_, this, true);
  item->auto_hide_menu = autohide_menu;
  init_menu_item(item.get(), accept, controller_action, true);
  return item.get();
}

UISnailsSliderMenuItem* UISnailsMenu::add_slider_item(StrView text_resource) {
  Ref<UISnailsSliderMenuItem> item = make_ref<UISnailsSliderMenuItem>(screen_owner, this);
  init_menu_item(item.get(), UIEvent::Handler(), InputBase::None, false);
  item->set_text_resource_id(text_resource);
  return item.get();
}

void UISnailsMenu::init_menu_item(UISnailsMenuItem* item, UIEvent::Handler accept, u32 controller_action, bool with_accept) {
  Ref<UIMenuItem> keep(item);
  item->set_visible(visible());
  item->on_focus.add(UIEvent::Handler::bind<UISnailsMenu, &UISnailsMenu::item_on_focus>(this));
  item->on_lost_focus.add(UIEvent::Handler::bind<UISnailsMenu, &UISnailsMenu::item_on_lost_focus>(this));
  if (with_accept) {
    item->on_accept_begin.add(UIEvent::Handler::bind<UISnailsMenu, &UISnailsMenu::item_on_accept_begin>(this));
    item->on_accept_effect = make_ref<ColorEffect>(Color::white(), Color(128, 128, 128, 255), 0.4f, true, Color::white(), 100);
    item->on_accept.add(UIEvent::Handler::bind<UISnailsMenu, &UISnailsMenu::item_on_accept>(this));
  }
  if (accept) item->on_select.add(accept);
  item->controller_action_code = (i32)controller_action;
  if (columns() > 1) item->set_parent_alignment(align::None);
  menu_->items.add(keep);
  update_size();
}

void UISnailsMenu::update_size() {
  menu_->set_position(Vector2(0.0f, title_->position().y + title_menu_spacing_ + title_->size().height));
  menu_->adjust_size_to_fit_items();
  f32 w = title_->size().width > menu_->width() ? title_->size().width : menu_->width();
  set_size(Size(w, title_->size().height + title_menu_spacing_ + menu_->size().height));
}

void UISnailsMenu::set_focus(i32 idx) {
  if (screen_owner->cursor_mode == CursorMode::SnapToControl) item(idx)->focus();
}

void UISnailsMenu::set_focus(UISnailsMenuItem* it) {
  if (screen_owner->cursor_mode != CursorMode::SnapToControl) return;
  i32 i = item_index(it);
  if (i >= 0) set_focus(i);
}

void UISnailsMenu::set_focus_on_last_selected_item() {
  if (screen_owner->cursor_mode == CursorMode::SnapToControl && idx_last_item_selected >= 0 &&
      idx_last_item_selected < item_count())
    item(idx_last_item_selected)->focus();
}

void UISnailsMenu::show_timer_on_timer(UIControl*) {
  idx_last_item_shown_++;
  if (idx_last_item_shown_ < item_count() && item(idx_last_item_shown_)->enabled) item(idx_last_item_shown_)->show();
}

void UISnailsMenu::last_item_on_show(UIControl*) {
  tmr_show_->enabled = false;
  set_accept_controller_input(true);
  if (default_item_index >= 0 && default_item_index < item_count()) {
    focus();
    set_focus(default_item_index);
  }
  on_menu_shown(nullptr);
}

void UISnailsMenu::item_on_lost_focus(UIControl* sender) {
  UISnailsMenuItem* it = static_cast<UISnailsMenuItem*>(sender);
  if (item_selected_ != it) it->reset();
}

void UISnailsMenu::item_on_focus(UIControl* sender) {
  UISnailsMenuItem* it = static_cast<UISnailsMenuItem*>(sender);
  if (it->item_with_focus()) return;
  reset_all();
  it->got_focus();
}

void UISnailsMenu::reset_all() {
  for (i32 i = 0; i < item_count(); ++i) item(i)->reset();
}

void UISnailsMenu::item_on_accept(UIControl* sender) {
  UISnailsMenuItem* it = static_cast<UISnailsMenuItem*>(sender);
  if (it->auto_hide_menu) {
    hide();  // the hide timer raises the item's OnSelect
  } else {
    it->reset();
    invoke_item_selected();
    item_selected_ = nullptr;
  }
  idx_last_item_selected = item_index(it);
}

void UISnailsMenu::item_on_accept_begin(UIControl* sender) {
  static_cast<SnailsScreen*>(screen_owner)->disable_input();
  UISnailsMenuItem* it = static_cast<UISnailsMenuItem*>(sender);
  item_selected_ = it;
  if (!it->item_with_focus()) it->focus();
  on_item_selected_begin(it);
}

void UISnailsMenu::hide_timer_on_timer(UIControl*) {
  set_visible(false);
  if (back_pressed_) on_back_pressed(this);
  else invoke_item_selected();
}

i32 UISnailsMenu::item_index(const UISnailsMenuItem* it) const {
  for (i32 i = 0; i < item_count(); ++i)
    if (item(i) == it) return i;
  return -1;
}

}  // namespace snails
