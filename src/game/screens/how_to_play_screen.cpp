#include "core/log.h"
#include "screens/how_to_play_screen.h"

#include "core/log.h"
#include "configuration/game_settings.h"
#include "resources/resource_manager.h"
#include "snails_game.h"

namespace snails {

typedef UIControl::UIEvent::Handler H;

static PlayerProfile* current_profile() {
  SnailsGame* g = SnailsGame::instance();
  return g ? g->profiles().current_profile() : nullptr;
}

// --- UICloseButton -----------------------------------------------------------------------------------

UICloseButton::UICloseButton(UIScreen* owner) : UIButton(owner) {
  img_button_ = make_ref<UIImage>(owner, "spriteset/button-icons/CloseIcon");
  img_button_->set_parent_alignment(align::HorizontalyVertically);
  img_button_->set_effect(make_ref<ScaleEffect>(Vector2(1, 1), 0.2f, Vector2(0.94f, 0.94f), true));
  controls().add(img_button_);
  press_effect = make_ref<ColorEffect>(Color::white(), Color{128, 128, 128, 255}, 0.4f, true, Color::white(), 130);
  on_screen_start.add(H::bind<UICloseButton, &UICloseButton::on_screen_start_handler>(this));
  set_size(img_button_->size());
  press_sound = services().resources->sample(audio_tags::MENU_ITEM_SELECTED, CACHE_STATIC);
}

void UICloseButton::set_face_type(ButtonFaceType t) {
  const char* res = t == ButtonFaceType::Dark ? "spriteset/button-icons/CloseIcon" : "spriteset/button-icons/CloseIconLight";
  img_button_->set_sprite(services().resources->sprite(res, CACHE_STATIC));
}

// --- UISnailsWindow ----------------------------------------------------------------------------------

// As the board's "?" overhangs its top-left corner, the close icon overhangs the top-right one, measured on the
// board's picture (centred in the control, drawn at the content's scale). The original put it at 2600 native units,
// which only reached the corner on a screen smaller than the native one.
void UISnailsWindow::place_close_button() {
  UIImage* img = board_->board_image();
  if (!img) return;
  f32 w = img->width() * img->scale().x;
  f32 left = (board_->width() - w) / 2;
  btn_close_->set_position(Vector2(left + w - btn_close_->width() - pixels_to_units_x(4), -pixels_to_units_y(14)));
}

UISnailsWindow::UISnailsWindow(UIScreen* owner) : UIControl(owner) {
  board_ = make_ref<UISnailsBoard>(owner, UISnailsBoard::BoardType::LightWoodMediumLong);
  board_->set_parent_alignment(align::HorizontalyVertically);
  board_->on_hide.add(H::bind<UISnailsWindow, &UISnailsWindow::board_on_hide>(this));
  board_->on_show.add(H::bind<UISnailsWindow, &UISnailsWindow::board_on_show>(this));
  controls().add(board_);
  title_ = make_ref<UISnailsMenuTitle>(owner);
  title_->set_board_size(UISnailsMenuTitle::TitleSize::Big);
  title_->set_parent_alignment(align::Horizontaly);
  title_->set_visible(false);
  board_->controls().add(title_);
  btn_button1_ = make_ref<UISnailsButton>(owner, "BTN_DISMISS", UISnailsButton::ButtonSizeType::Medium, InputBase::Back,
                                          H::bind<UISnailsWindow, &UISnailsWindow::btn_continue_on_click>(this), false);
  btn_button1_->on_show.add(H::bind<UISnailsWindow, &UISnailsWindow::btn_button1_on_show>(this));
  btn_button1_->name = "Button 1";
  btn_button1_->set_button_action(UISnailsButton::ButtonActionType::Back);
  board_->controls().add(btn_button1_);
  btn_button2_ = make_ref<UISnailsButton>(owner, "BTN_DISMISS", UISnailsButton::ButtonSizeType::Medium, InputBase::None,
                                          H::bind<UISnailsWindow, &UISnailsWindow::btn_button2_on_click>(this), false);
  btn_button2_->name = "Button 2";
  board_->controls().add(btn_button2_);
  btn_close_ = make_ref<UICloseButton>(owner);
  place_close_button();
  btn_close_->on_press.add(H::bind<UISnailsWindow, &UISnailsWindow::btn_close_on_press>(this));
  board_->controls().add(btn_close_);
  set_button_caption_type(ButtonType::Dismiss);
  set_dismiss_button_visible(true);
  set_board_type(UISnailsBoard::BoardType::LightWoodMediumLong);
  on_after_initialize_from_content.add(H::bind<UISnailsWindow, &UISnailsWindow::on_after_initialize_from_content_handler>(this));
}

void UISnailsWindow::set_board_type(UISnailsBoard::BoardType t) {
  board_->set_type(t);
  board_->set_size(Size(board_->size().width, board_->size().height + native_resolution_y(1200)));
  set_size(board_->size());
}

void UISnailsWindow::set_button_caption_type(ButtonType t) {
  button_type_ = t;
  switch (t) {
    case ButtonType::Dismiss:
    case ButtonType::Start:
      btn_button1_->set_text_resource_id(t == ButtonType::Dismiss ? "BTN_DISMISS" : "BTN_START");
      btn_button1_->set_button_action(t == ButtonType::Dismiss ? UISnailsButton::ButtonActionType::Back
                                                               : UISnailsButton::ButtonActionType::Start);
      btn_button1_->set_parent_alignment(align::Bottom | align::Horizontaly);
      btn_button2_->set_visible(false);
      btn_button1_->set_controller_action_code(0);
      break;
    case ButtonType::YesNo:
      btn_button1_->set_text_resource_id("BTN_NO");
      btn_button1_->set_button_action(UISnailsButton::ButtonActionType::No);
      btn_button1_->set_parent_alignment(align::Bottom);
      btn_button1_->set_position(Vector2(center().x + native_resolution_x(200), 0));
      btn_button1_->set_controller_action_code((i32)InputBase::Back);
      btn_button2_->set_visible(true);
      btn_button2_->set_button_action(UISnailsButton::ButtonActionType::Yes);
      btn_button2_->set_text_resource_id("BTN_YES");
      btn_button2_->set_parent_alignment(align::Bottom);
      btn_button2_->set_position(Vector2(center().x - native_resolution_x(1200), 0));
      break;
  }
}

void UISnailsWindow::initialize_from_content() {
  UIControl::initialize_from_content();
  UIControl::initialize_from_content(StrView("UISnailsWindow"));
}

void UISnailsWindow::on_after_initialize_from_content_handler(UIControl*) {
  title_->set_position(content_vector2("titlePosition", title_->position()));
  title_->set_title_scale(content_vector2("titleScale", title_->scale()));
}

void UISnailsWindow::board_on_hide(UIControl*) {
  set_visible(false);
  on_dismiss(this);
}

void UISnailsWindow::show() {
  UIControl::show();
  title_->set_visible(with_title);
  board_->show();
}

void UISnailsWindow::update(const BrainGameTime& t) {
  UIControl::update(t);
  if (screen_owner->input()->has(InputBase::Back)) dismiss();  // the Steam release: Escape closes the window
}

void UISnailsWindow::btn_button2_on_click(UIControl*) {
  if (button_type_ == ButtonType::YesNo) on_yes(this);
}

void UISnailsWindow::btn_continue_on_click(UIControl*) {
  if (button_type_ == ButtonType::YesNo) {
    on_no(this);
  } else {
    on_dismiss_pressed(this);
    dismiss();
  }
}

void UISnailsWindow::dismiss() {
  on_dismiss_begin(this);
  static_cast<SnailsScreen*>(screen_owner)->disable_input();
  hide();
}

// --- UITutorialTopic ---------------------------------------------------------------------------------

static constexpr f32 TOPIC_FADE_SPEED = 0.1f;

UITutorialTopic::UITutorialTopic(UIScreen* owner) : UIControl(owner) {
  locker_ = make_ref<UILocker>(owner);
  locker_->set_position(native_resolution(Vector2(1600, 1600)));
  locker_->set_visible(false);
  controls().add(locker_);
  cap_topic_counter_ = make_ref<UICaption>(owner, StrView(), Color::black(), UICaption::CaptionStyle::Notebook);
  cap_topic_counter_->set_parent_alignment(align::Bottom | align::Right);
  cap_topic_counter_->margins.set_right(native_resolution_x(100));
  cap_topic_counter_->margins.set_bottom(native_resolution_y(150));
  cap_topic_counter_->blend_color_with_parent = false;
  controls().add(cap_topic_counter_);
  on_show.add(H::bind<UITutorialTopic, &UITutorialTopic::on_show_handler>(this));
  on_hide_begin.add(H::bind<UITutorialTopic, &UITutorialTopic::on_hide_begin_handler>(this));
}

void UITutorialTopic::set_topic(TutorialTopic* t) {
  topic_ = t;
  if (!t) return;
  t->load_content();
  t->set_position(center_in_pixels());
  t->update_positions();
  PlayerProfile* p = current_profile();
  locked_ = !(p && p->is_tutorial_topic_read(t->topic_id()));
  if (t->always_unlocked_in_help) locked_ = false;
  Color c = locked_ ? Color::black() : Color::white();
  show_effect = make_ref<ColorEffect>(Color{0, 0, 0, 0}, c, TOPIC_FADE_SPEED, false);
  hide_effect = make_ref<ColorEffect>(c, Color{0, 0, 0, 0}, TOPIC_FADE_SPEED, false);
  Vector2 sz = t->size();
  set_size(pixels_to_units(Size(sz.x, sz.y)));
}

void UITutorialTopic::begin_draw() {
  UIControl::begin_draw();
  if (!topic_) return;
  if (!locked_) topic_->draw_topic(sprite_batch(), blend_color());
  else topic_->draw_topic_ballon(sprite_batch(), blend_color());
}

void UITutorialTopic::on_show_handler(UIControl*) {
  locker_->set_visible(locked_);
  cap_topic_counter_->set_visible(true);
  cap_topic_counter_->set_blend_color(locked_ ? Color::white() : Color::black());
}

void UITutorialTopic::on_hide_begin_handler(UIControl*) {
  locker_->set_visible(false);
  cap_topic_counter_->set_visible(false);
}

void UITutorialTopic::set_counter(i32 num, i32 total) { cap_topic_counter_->set_text(String::format("%d/%d", num, total)); }

// --- UIHowToPlayWindow -------------------------------------------------------------------------------

UIHowToPlayWindow::UIHowToPlayWindow(UIScreen* owner) : UISnailsWindow(owner) {
  topic_container_ = make_ref<UIPanel>(owner);
  topic_container_->set_parent_alignment(align::Horizontaly);
  topic_container_->set_position(native_resolution(Vector2(0, 200)));
  topic_container_->set_size(native_resolution(Size(3500, 4000)));
  board()->controls().add(topic_container_);
  topic_control_ = make_ref<UITutorialTopic>(owner);
  topic_control_->set_parent_alignment(align::HorizontalyVertically);
  topic_control_->set_visible(false);
  topic_control_->on_hide.add(H::bind<UIHowToPlayWindow, &UIHowToPlayWindow::topic_on_hide>(this));
  topic_control_->on_show.add(H::bind<UIHowToPlayWindow, &UIHowToPlayWindow::topic_on_show>(this));
  topic_container_->controls().add(topic_control_);
  btn_next_ = make_ref<UISnailsButton>(owner, "BTN_NEXT", UISnailsButton::ButtonSizeType::Medium, InputBase::Next, H(), false);
  btn_next_->set_parent_alignment(align::Bottom);
  btn_next_->set_position(native_resolution(Vector2(2600, 0)));
  btn_next_->on_click_begin.add(H::bind<UIHowToPlayWindow, &UIHowToPlayWindow::btn_next_on_click_begin>(this));
  btn_next_->set_button_action(UISnailsButton::ButtonActionType::Next);
  board()->controls().add(btn_next_);
  btn_prev_ = make_ref<UISnailsButton>(owner, "BTN_PREV", UISnailsButton::ButtonSizeType::Medium, InputBase::Prev, H(), false);
  btn_prev_->set_parent_alignment(align::Bottom);
  btn_prev_->set_position(native_resolution(Vector2(0, 0)));
  btn_prev_->on_click_begin.add(H::bind<UIHowToPlayWindow, &UIHowToPlayWindow::btn_prev_on_click_begin>(this));
  btn_prev_->set_button_action(UISnailsButton::ButtonActionType::Previous);
  board()->controls().add(btn_prev_);
  info_sign_img_ = make_ref<UIImage>(owner);
  info_sign_img_->set_position(Vector2(400, 300));
  board()->controls().add(info_sign_img_);
  on_dismiss_begin.add(H::bind<UIHowToPlayWindow, &UIHowToPlayWindow::on_dismiss_begin_handler>(this));
  set_title_resource_id("TITLE_HOW_TO_PLAY");
  set_board_type(UISnailsBoard::BoardType::LightWoodMedium);
  on_show.add(H::bind<UIHowToPlayWindow, &UIHowToPlayWindow::on_show_handler>(this));
  on_show_begin.add(H::bind<UIHowToPlayWindow, &UIHowToPlayWindow::on_show_begin_handler>(this));
  continue_button()->set_visible(!settings().use_button_icons);
  on_screen_start.add(H::bind<UIHowToPlayWindow, &UIHowToPlayWindow::on_screen_start_handler>(this));
}

void UIHowToPlayWindow::set_topics(const Array<TutorialTopic*>& topics) {
  topics_.clear();
  PlayerProfile* p = current_profile();
  u32 last_unlocked = 0;
  for (TutorialTopic* t : topics) {  // the unlocked topics first, in order
    if ((p && p->is_tutorial_topic_read(t->topic_id())) || t->always_unlocked_in_help) topics_.insert(last_unlocked++, t);
    else topics_.push(t);
  }
}

void UIHowToPlayWindow::on_screen_start_handler(UIControl*) {
  info_sign_img_->set_sprite(services().resources->sprite("spriteset/tutorial_with_images/InfoSign", resource_manager_ids::TUTORIAL_RESOURCES));
}

void UIHowToPlayWindow::on_show_begin_handler(UIControl*) {
  current_idx_ = 0;
  enable_buttons();
  close_button()->set_visible(false);
  bool hd = settings().presentation() == GameSettings::PresentationType::HD;
  if (!dismiss_button_visible() && topics_.size() <= 1) set_position(Vector2(0, hd ? 3000.0f : 1800.0f));
  else set_position(Vector2(0, hd ? 2600.0f : 1200.0f));
}

void UIHowToPlayWindow::btn_next_on_click_begin(UIControl*) {
  static_cast<SnailsScreen*>(screen_owner)->disable_input();
  hide_topic();
  next_idx_ = current_idx_ + 1;
  if (next_idx_ + 1 > (i32)topics_.size()) next_idx_ = 0;
}

void UIHowToPlayWindow::btn_prev_on_click_begin(UIControl*) {
  static_cast<SnailsScreen*>(screen_owner)->disable_input();
  hide_topic();
  next_idx_ = current_idx_ - 1;
  if (next_idx_ < 0) next_idx_ = (i32)topics_.size() - 1;
}

void UIHowToPlayWindow::on_dismiss_begin_handler(UIControl*) {
  close_button()->set_visible(false);
  static_cast<SnailsScreen*>(screen_owner)->disable_input();
  close();
}

bool UIHowToPlayWindow::capture_mode = false;

void UIHowToPlayWindow::on_show_handler(UIControl*) {
  if (!topics_.empty()) show_topic(0);
  close_button()->set_visible(settings().use_button_icons && !capture_mode);
  info_sign_img_->set_visible(!capture_mode);
}

void UIHowToPlayWindow::show_topic(i32 idx) {
  topic_control_->set_topic(topics_[(u32)idx]);
  topic_control_->show();
  topic_control_->set_counter(idx + 1, (i32)topics_.size());
  current_idx_ = idx;
  enable_buttons();
}

void UIHowToPlayWindow::topic_on_show(UIControl*) { static_cast<SnailsScreen*>(screen_owner)->enable_input(); }

void UIHowToPlayWindow::topic_on_hide(UIControl*) {
  if (next_idx_ != -1) show_topic(next_idx_);
}

void UIHowToPlayWindow::close() {
  next_idx_ = -1;  // or the topic would show again the next time the window opens
  hide_topic();
}

void UIHowToPlayWindow::enable_buttons() {
  btn_next_->set_visible(current_idx_ < (i32)topics_.size() - 1);
  btn_prev_->set_visible(current_idx_ > 0);
}

// --- HowToPlayScreen ---------------------------------------------------------------------------------

Array<TutorialTopic*> HowToPlayScreen::pending_topics_;
bool HowToPlayScreen::pending_blur_ = false;

HowToPlayScreen::HowToPlayScreen(ScreenNavigator* owner) : SnailsScreen(owner, ScreenType::HowToPlay) {
  name = "HowToPlay";
  background_color = Color{0, 0, 0, 200};
  window_ = make_ref<UIHowToPlayWindow>(this);
  window_->name = "_howToPlayWindow";
  window_->set_parent_alignment(align::Horizontaly);
  window_->on_dismiss.add(H::bind<HowToPlayScreen, &HowToPlayScreen::window_on_dismiss>(this));
  window_->on_show.add(H::bind<HowToPlayScreen, &HowToPlayScreen::window_on_show>(this));
  window_->on_dismiss_pressed.add(H::bind<HowToPlayScreen, &HowToPlayScreen::window_on_dismiss_pressed>(this));
  window_->set_use_close_hot_key(true);
  controls().add(window_);
}

void HowToPlayScreen::on_load() {
  SnailsScreen::on_load();
  background_image = nullptr;
}

void HowToPlayScreen::on_start() {
  with_blur_effect = pending_blur_;
  SnailsScreen::on_start();
  window_->set_topics(pending_topics_);
  disable_input();
  window_->set_visible(false);
  window_->show();
}

void HowToPlayScreen::on_close() {
  SnailsScreen::on_close();
  if (services().resources) services().resources->unload(resource_manager_ids::TUTORIAL_RESOURCES);
}

void HowToPlayScreen::window_on_show(UIControl*) {
  enable_input();
  window_->focus();
}

void HowToPlayScreen::pop_up(const Array<TutorialTopic*>& topics, bool show_blur) {
  pending_blur_ = show_blur;
  pending_topics_ = topics;
  if (ScreenNavigator* nav = services().navigator) nav->pop_up(screen_type_name(ScreenType::HowToPlay));
}

}  // namespace snails
