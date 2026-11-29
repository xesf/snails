#include "screens/controls/common.h"

#include "configuration/game_settings.h"
#include "consts.h"
#include "resources/resource_manager.h"

namespace snails {

static ResourceManager& rm() { return *services().resources; }

// --- UICaption ---------------------------------------------------------------------------------------

UICaption::UICaption(UIScreen* owner, StrView text, Color color, CaptionStyle style) : UITextFontLabel(owner) {
  set_text(text);
  notebook_ = rm().text_font("fonts/notebook", CACHE_STATIC);
  notebook_medium_ = rm().text_font("fonts/notebook-medium", CACHE_STATIC);
  main_big_ = rm().text_font("fonts/main-font-big", CACHE_STATIC);
  main_medium_ = rm().text_font("fonts/main-font-medium", CACHE_STATIC);
  main_small_ = rm().text_font("fonts/main-font-small", CACHE_STATIC);
  main_medium_small_ = rm().text_font("fonts/main-font-medium-2", CACHE_STATIC);
  set_blend_color(color);
  set_style(style);
}

void UICaption::set_style(CaptionStyle s) {
  using CS = CaptionStyle;
  set_scale(Vector2(1, 1));
  style_ = s;
  drop_shadow = false;
  GameSettings::PresentationType pm = settings().presentation();
  bool ld = pm != GameSettings::PresentationType::HD;
  switch (s) {
    case CS::AwardCaption:
    case CS::PlayerStats: set_font(ld ? main_small_ : main_medium_); break;
    case CS::ControllerHelp:
    case CS::NormalTextSmall:
    case CS::GoldMedalInfo:
    case CS::StageId: set_font(main_small_); break;
    case CS::CreditsCategory:
    case CS::CreditsName: set_font(pm == GameSettings::PresentationType::LD ? main_small_ : main_medium_); break;
    case CS::IntroPressAnyKey:
    case CS::Heading1:
    case CS::StageSelectionStageNr: set_font(main_big_); break;
    case CS::ThemeUnlockInfo: set_font(main_medium_small_); break;
    case CS::Notebook:
    case CS::StageInfoDetail: set_font(notebook_); break;
    case CS::StageInfoHeader: set_font(notebook_medium_); break;
    default: set_font(main_medium_); break;  // every other style uses the medium font
  }
  calculate_size();
}

Vector2 UICaption::measure_string() const {
  if (!font()) return Vector2();
  return Vector2(font()->measure(text(), scale()), font()->measure_height(text()));
}

// --- UISnailsBoard -----------------------------------------------------------------------------------

UISnailsBoard::UISnailsBoard(UIScreen* owner, BoardType type) : UIControl(owner) {
  img_background_ = make_ref<UIImage>(owner);
  img_background_->set_parent_alignment(align::Horizontaly);
  controls().add(img_background_);
  show_effect = make_ref<SquashEffect>(0.85f, 4.0f, 0.03f, blend_color(), scale());
  hide_effect = make_ref<PopOutEffect>(Vector2(1.2f, 1.2f), 6.0f);
  on_hide_begin.add(UIEvent::Handler::bind<UISnailsBoard, &UISnailsBoard::on_hide_begin_handler>(this));
  on_show_begin.add(UIEvent::Handler::bind<UISnailsBoard, &UISnailsBoard::on_show_begin_handler>(this));
  on_initialize_from_content.add(UIEvent::Handler::bind<UISnailsBoard, &UISnailsBoard::on_initialize_from_content_handler>(this));
  set_type(type);
  hide_sample_ = rm().sample(audio_tags::BOARD_HIDDEN, CACHE_STATIC);
  show_sample_ = rm().sample(audio_tags::BUTTON_SHOWN, CACHE_STATIC);
}

void UISnailsBoard::set_type(BoardType t) {
  type_ = t;
  switch (t) {
    case BoardType::LightWoodMedium: img_background_->set_sprite(rm().sprite("spriteset/boards/LightWoodMedium", CACHE_STATIC)); break;
    case BoardType::LightWoodLongNarrow:
      img_background_->set_sprite(rm().sprite("spriteset/boards/LightWoodLongNarrow", CACHE_STATIC));
      break;
    case BoardType::LeafsMedium:
      img_background_->set_sprite(rm().sprite("spriteset/ingame-elements-1/LeafsMedium", CACHE_TEMPORARY));
      break;
    case BoardType::LightWoodMediumLong:
      img_background_->set_sprite(rm().sprite("spriteset/boards/LightWoodMediumLong", CACHE_STATIC));
      break;
  }
  set_size(img_background_->size());
}

void UISnailsBoard::on_initialize_from_content_handler(UIControl*) {
  img_background_->set_scale(content_vector2("imgBackgroundScale", img_background_->scale()));
}

// --- UISnailsButton ----------------------------------------------------------------------------------

UISnailsButton::UISnailsButton(UIScreen* owner, StrView text_resource_id, ButtonSizeType type, u32 action,
                               UIEvent::Handler press_callback, bool use_show_effects)
    : UIControl(owner), size_type_(type) {
  on_enter.add(UIEvent::Handler::bind<UISnailsButton, &UISnailsButton::on_enter_handler>(this));
  on_leave.add(UIEvent::Handler::bind<UISnailsButton, &UISnailsButton::on_leave_handler>(this));
  on_screen_start.add(UIEvent::Handler::bind<UISnailsButton, &UISnailsButton::on_screen_start_handler>(this));
  on_initialize_from_content.add(
      UIEvent::Handler::bind<UISnailsButton, &UISnailsButton::on_initialize_from_content_handler>(this));

  pnl_container_ = make_ref<UIPanel>(owner);
  pnl_container_->name = "_pnlContainer";
  pnl_container_->set_parent_alignment(align::HorizontalyVertically);
  if (use_show_effects) {
    pnl_container_->show_effect = make_ref<SquashEffect>(0.7f, 4.0f, 0.08f, blend_color(), DEFAULT_SCALE);
    pnl_container_->hide_effect = make_ref<PopOutEffect>(Vector2(1.3f, 1.3f), 6.0f);
  }
  pnl_container_->on_show.add(UIEvent::Handler::bind<UISnailsButton, &UISnailsButton::pnl_on_show>(this));
  pnl_container_->on_hide.add(UIEvent::Handler::bind<UISnailsButton, &UISnailsButton::pnl_on_hide>(this));
  controls().add(pnl_container_);

  btn_button_ = make_ref<UIButton>(owner);
  btn_button_->set_size_mode(ImageSizeMode::Center);
  btn_button_->press_effect = make_ref<ColorEffect>(Color::white(), Color(128, 128, 128, 255), 0.4f, true, Color::white(), 130);
  btn_button_->on_press.add(UIEvent::Handler::bind<UISnailsButton, &UISnailsButton::btn_on_press>(this));
  btn_button_->show_effect = make_ref<SquashEffect>(0.85f, 4.0f, 0.03f, blend_color(), scale());
  btn_button_->set_parent_alignment(align::HorizontalyVertically);
  btn_button_->on_show.add(UIEvent::Handler::bind<UISnailsButton, &UISnailsButton::btn_on_show>(this));
  btn_button_->on_show_begin.add(UIEvent::Handler::bind<UISnailsButton, &UISnailsButton::btn_on_show_begin>(this));
  btn_button_->on_accept.add(UIEvent::Handler::bind<UISnailsButton, &UISnailsButton::on_accept_handler>(this));
  btn_button_->press_sound = rm().sample(audio_tags::MENU_ITEM_SELECTED, CACHE_STATIC);
  pnl_container_->controls().add(btn_button_);
  btn_button_->set_image_resource(type == ButtonSizeType::Small ? "spriteset/boards/ButtonSmall" : "spriteset/boards/ButtonMedium");
  if (const Sprite* s = btn_button_->sprite()) {
    Vector2 sz = pixels_to_units(Vector2((f32)s->width, (f32)s->height));
    btn_button_->set_size(Size(sz.x, sz.y));
  }

  lbl_caption1_ = make_ref<UITextFontLabel>(owner);
  lbl_caption1_->set_parent_alignment(align::HorizontalyVertically);
  lbl_caption1_->set_visible(false);
  lbl_caption1_->set_blend_color(colors::ButtonsText);
  btn_button_->controls().add(lbl_caption1_);
  lbl_caption2_ = make_ref<UITextFontLabel>(owner);
  lbl_caption2_->set_parent_alignment(align::HorizontalyVertically);
  lbl_caption2_->set_visible(false);
  lbl_caption2_->set_blend_color(colors::ButtonsText);
  btn_button_->controls().add(lbl_caption2_);
  image_ = make_ref<UIImage>(owner);
  image_->set_parent_alignment(align::HorizontalyVertically);
  image_->set_visible(false);
  image_->set_blend_color(colors::ButtonsText);
  btn_button_->controls().add(image_);

  set_text_resource_id(text_resource_id);
  set_size(btn_button_->size());
  pnl_container_->set_size(size());
  pnl_container_->set_scale(DEFAULT_SCALE);
  set_controller_action_code((i32)action);
  if (press_callback) on_press.add(press_callback);
  focus_sound_ = rm().sample(audio_tags::BUTTON_FOCUS, CACHE_STATIC);
  shown_sound_ = rm().sample(audio_tags::BUTTON_SHOWN, CACHE_STATIC);
  on_accept.add(UIEvent::Handler::bind<UISnailsButton, &UISnailsButton::on_accept_handler>(this));
  update_labels();
  if (settings().use_button_icons) set_label_type(ButtonLabelType::Image);
}

void UISnailsButton::set_label_type(ButtonLabelType t) {
  label_type_ = t;
  if (t == ButtonLabelType::Text) {
    lbl_caption1_->set_visible(true);  // caption 1 twice and never caption 2, as in the original
    image_->set_visible(false);
    update_labels();
  } else {
    lbl_caption1_->set_visible(false);
    image_->set_visible(true);
  }
}

void UISnailsButton::set_button_action(ButtonActionType a) {
  const char* res = nullptr;
  image_->set_sprite(nullptr);
  button_action_ = a;
  switch (a) {
    case ButtonActionType::Back: res = "spriteset/button-icons/BackIcon"; break;
    case ButtonActionType::Next: res = "spriteset/button-icons/NextIcon"; break;
    case ButtonActionType::Start: res = "spriteset/button-icons/StartIcon"; break;
    case ButtonActionType::Previous: res = "spriteset/button-icons/PreviousIcon"; break;
    case ButtonActionType::MainMenu: res = "spriteset/button-icons/MainMenuIcon"; break;
    case ButtonActionType::StageSelection: res = "spriteset/button-icons/StageSelIcon"; break;
    case ButtonActionType::Retry: res = "spriteset/button-icons/RetryIcon"; break;
    default: break;
  }
  if (res) image_->set_sprite(rm().sprite(res, CACHE_STATIC));
}

void UISnailsButton::set_controller_action_code(i32 code) {
  controller_action_code = code;
  btn_button_->set_controller_action_code(code);
}

void UISnailsButton::set_text(StrView t) {
  UIControl::set_text(t);
  if (lbl_caption1_) update_labels();
}

void UISnailsButton::set_visible(bool v) {
  UIControl::set_visible(v);
  if (v && pnl_container_) pnl_container_->set_visible(true);
}

void UISnailsButton::initialize_from_content() {
  UIControl::initialize_from_content();
  UIControl::initialize_from_content("screens", "UISnailsButton");
}

void UISnailsButton::on_initialize_from_content_handler(UIControl*) {
  caption1_small_ = content_vector2("caption1PositionSmall", caption1_small_);
  caption2_small_ = content_vector2("caption2PositionSmall", caption2_small_);
  caption1_medium_ = content_vector2("caption1PositionMedium", caption1_medium_);
  caption2_medium_ = content_vector2("caption2PositionMedium", caption2_medium_);
  update_labels();
}

void UISnailsButton::on_enter_handler(UIControl*) {
  pnl_container_->set_effect(make_ref<ScaleEffect>(DEFAULT_SCALE, 4.0f, Vector2(1.0f, 1.0f), false));
  if (focus_sound_) focus_sound_->play();
  lbl_caption1_->set_blend_color(colors::ButtonsFocusText);
  lbl_caption2_->set_blend_color(colors::ButtonsFocusText);
  image_->set_blend_color(colors::ButtonsFocusText);
}

void UISnailsButton::reset_state() {
  pnl_container_->set_effect(Ref<TransformEffect>());
  pnl_container_->set_scale(DEFAULT_SCALE);
  lbl_caption1_->set_blend_color(colors::ButtonsText);
  lbl_caption2_->set_blend_color(colors::ButtonsText);
  image_->set_blend_color(colors::ButtonsText);
  if (!image_->sprite()) set_label_type(ButtonLabelType::Text);
}

void UISnailsButton::pnl_on_hide(UIControl*) {
  invoke_on_hide();
  set_visible(false);
}

void UISnailsButton::update_labels() {
  if (label_type_ != ButtonLabelType::Text) {
    lbl_caption1_->set_visible(false);
    lbl_caption2_->set_visible(false);
    return;
  }
  const TextFont* medium = rm().text_font("fonts/main-font-medium", CACHE_STATIC);
  // Split on '|': the first two parts, or the whole text.
  StrView t = text();
  i32 bar = -1;
  for (u32 i = 0; i < t.len; ++i)
    if (t[i] == '|') {
      bar = (i32)i;
      break;
    }
  if (bar >= 0) {
    StrView rest = t.sub((u32)bar + 1);
    for (u32 i = 0; i < rest.len; ++i)
      if (rest[i] == '|') {
        rest = rest.sub(0, i);
        break;
      }
    lbl_caption1_->set_visible(true);
    lbl_caption1_->set_text(t.sub(0, (u32)bar));
    lbl_caption1_->set_parent_alignment(align::Horizontaly);
    lbl_caption1_->set_position(Vector2(0, 150));
    lbl_caption1_->set_font(medium);
    lbl_caption2_->set_visible(true);
    lbl_caption2_->set_text(rest);
    lbl_caption2_->set_parent_alignment(align::Horizontaly);
    lbl_caption2_->set_position(Vector2(0, 550));
    lbl_caption2_->set_font(lbl_caption1_->font());
    bool small = size_type_ == ButtonSizeType::Small;
    lbl_caption1_->set_position(small ? caption1_small_ : caption1_medium_);
    lbl_caption2_->set_position(small ? caption2_small_ : caption2_medium_);
  } else {
    lbl_caption1_->set_visible(true);
    lbl_caption1_->set_text(t);
    lbl_caption1_->set_parent_alignment(align::HorizontalyVertically);
    lbl_caption2_->set_visible(false);
    lbl_caption1_->set_font(medium);
  }
}

void UISnailsButton::show() {
  pnl_container_->set_visible(true);
  UIControl::show();
}

}  // namespace snails
