#include "screens/credits_screen.h"

#include "configuration/game_settings.h"
#include "resources/resource_manager.h"
#include "screens/main_menu_screen.h"
#include "screens/options_screen.h"

namespace snails {

typedef UIControl::UIEvent::Handler H;

// --- UICreditsPanel ----------------------------------------------------------------------------------

static constexpr Color CREDITS_HEADINGS_COLOR{255, 170, 20, 255}, CREDITS_NAMES_COLOR{255, 255, 50, 255};
static constexpr f32 HEADING_LINE_SPACING = 400, LINE_SPACING = 400, CATEGORY_SPACING = 400;

UICreditsPanel::UICreditsPanel(UIScreen* owner) : UIPanel(owner) { set_size(Size(0, 0)); }  // grows with the labels

void UICreditsPanel::set_visible(bool v) {
  UIPanel::set_visible(v);
  for (Ref<UIControl>& c : controls().snapshot()) c->set_visible(v);
}

void UICreditsPanel::grow_to(const UICaption& c) {
  if (c.size().width > size().width) set_size(Size(c.size().width, size().height));
  if (c.position().y + c.size().height > size().height) set_size(Size(size().width, c.position().y + c.size().height));
}

void UICreditsPanel::add_category(StrView text_resource_id) {
  if (controls().count() > 0) pos_y_ += CATEGORY_SPACING;
  Ref<UICaption> c = make_ref<UICaption>(screen_owner, StrView(), CREDITS_HEADINGS_COLOR, UICaption::CaptionStyle::CreditsCategory);
  c->set_text_resource_id(text_resource_id);
  c->set_position(Vector2(0, pos_y_));
  controls().add(c);
  pos_y_ += HEADING_LINE_SPACING;
  grow_to(*c);
}

void UICreditsPanel::add_name(StrView text) {
  Ref<UICaption> c = make_ref<UICaption>(screen_owner, text, CREDITS_NAMES_COLOR, UICaption::CaptionStyle::CreditsName);
  c->set_position(Vector2(0, pos_y_));
  controls().add(c);
  pos_y_ += LINE_SPACING;
  grow_to(*c);
}

// --- UIMiniSnailsTitle -------------------------------------------------------------------------------

UIMiniSnailsTitle::UIMiniSnailsTitle(UIScreen* owner) : UIControl(owner) {
  set_position(Vector2(0, 400));
  show_effect = make_ref<SquashEffect>(0.7f, 4.0f, 0.04f);
  img_title_ = make_ref<UIImage>(owner, StrView("spriteset/common-elements-1/SnailsLeafSmallTitle"), StrView(CACHE_STATIC));
  img_title_->set_parent_alignment(align::HorizontalyVertically);
  controls().add(img_title_);
  set_size(img_title_->size());
  set_accept_controller_input(false);
}

// --- CreditsScreen -----------------------------------------------------------------------------------

void CreditsScreen::on_load() {
  SnailsScreen::on_load();
  name = "Credits";
  background_image_blend_color = colors::CreditsScrBkColor;
  on_initialize_from_content.add(H::bind<CreditsScreen, &CreditsScreen::on_initialize_from_content_handler>(this));
  on_after_initialize_from_content.add(H::bind<CreditsScreen, &CreditsScreen::on_after_initialize_from_content_handler>(this));
  set_background_type(ScreenBackgroundType::Image);
  pnl_game_design_ = make_ref<UICreditsPanel>(this);
  pnl_game_design_->add_category("CREDITS_DESIGN");
  pnl_game_design_->add_name("Alexandre Fontoura");
  pnl_game_design_->add_name("Jorge Lima");
  controls().add(pnl_game_design_);
  pnl_art_ = make_ref<UICreditsPanel>(this);
  pnl_art_->add_category("CREDITS_ART");
  pnl_art_->add_name("Jorge Lima");
  controls().add(pnl_art_);
  pnl_music_ = make_ref<UICreditsPanel>(this);
  pnl_music_->add_category("CREDITS_MUSIC");
  pnl_music_->add_name("Rui Querido");
  controls().add(pnl_music_);
  pnl_add_level_design_ = make_ref<UICreditsPanel>(this);
  pnl_add_level_design_->add_category("CREDITS_ADDLEVEL");
  pnl_add_level_design_->add_name("Francisco Ferreira");
  controls().add(pnl_add_level_design_);
  pnl_special_thanks_ = make_ref<UICreditsPanel>(this);
  pnl_special_thanks_->name = "_pnlSpecialThanks";
  pnl_special_thanks_->add_category("CREDITS_THANKS");
  static const char* thanks[] = {"Adrien Grandemange", "Emilio Bologna", "Lennart B\xC3\xB6wering", "Miguel Lima", "Rodrigo A. Gusman",
                                 "Morrigan Stark", "phoenixyz", "V\xC3\xA9ronique Marchand", "Violet_0", "Julian Impelluso"};
  for (const char* n : thanks) pnl_special_thanks_->add_name(n);
  controls().add(pnl_special_thanks_);
  // The team panel was positioned but never added to the screen, so it never showed; kept that way.
  pnl_team_ = make_ref<UICreditsPanel>(this);
  pnl_team_->add_category("CREDITS_TEAM");
  pnl_team_->add_name("Alexandre Fontoura");
  pnl_team_->add_name("Jorge Lima");
  pnl_additional_sound_effects_ = make_ref<UICreditsPanel>(this);
  pnl_additional_sound_effects_->add_category("CREDITS_ADDITIONAL_SOUND_EFFECTS");
  pnl_additional_sound_effects_->add_name("http://www.freesfx.co.uk/");
  controls().add(pnl_additional_sound_effects_);
  title_ = make_ref<UIMiniSnailsTitle>(this);
  title_->name = "_title";
  title_->show_effect = make_ref<SquashEffect>(title_->scale().x * 0.9f, 2.0f, 0.01f, title_->blend_color(), title_->scale());
  controls().add(title_);
  img_brains_logo_ = make_ref<UIImage>(this, StrView("spriteset/common-elements-1/BrainsLogo"), StrView(CACHE_STATIC));
  img_brains_logo_->name = "_imgBrainsLogo";
  img_brains_logo_->show_effect =
      make_ref<SquashEffect>(0.9f, 2.0f, 0.01f, img_brains_logo_->blend_color(), img_brains_logo_->scale());
  controls().add(img_brains_logo_);
  tmr_show_panels_ = make_ref<UITimer>(this, 500.0, true);
  tmr_show_panels_->on_timer.add(H::bind<CreditsScreen, &CreditsScreen::tmr_show_panels_on_timer>(this));
  // The original never added the timer to the controls, so it never ran: every panel shows at once.
  show_sound_ = services().resources->sample(audio_tags::BUTTON_SHOWN, CACHE_STATIC);
  applause_sound_ = services().resources->sample(audio_tags::CREDIT_YEAH, CACHE_STATIC);
  version_and_contact_ = make_ref<UISpriteFontLabel>(this, StrView("fonts/contactInfo"), StrView());
  version_and_contact_->margins.set_left(150);
  version_and_contact_->set_parent_alignment(align::Left | align::Bottom);
  const BrainSettings* st = services().brain_settings;
  version_and_contact_->set_text(String::format(
      "Steam product version %s, support contact %s, (C) 2Brains Games 2015, all rights reserved",
      st ? st->game_version.c_str() : "", st ? st->support_contact.c_str() : ""));
  controls().add(version_and_contact_);
}

void CreditsScreen::on_start() {
  SnailsScreen::on_start();
  UICreditsPanel* panels[] = {pnl_game_design_.get(), pnl_art_.get(), pnl_music_.get(), pnl_add_level_design_.get(),
                              pnl_special_thanks_.get(), pnl_team_.get()};
  for (UICreditsPanel* p : panels) p->set_visible(true);
  tmr_show_panels_->enabled = true;
  img_brains_logo_->set_visible(true);
  title_->set_visible(true);
  timer_index_ = 0;
  tmr_show_panels_->time = 500;
  tmr_show_panels_->reset();
  state_ = ScreenState::Active;
}

void CreditsScreen::on_initialize_from_content_handler(UIControl*) {
  panel_spacing_ = content_float("panelSpacing", 0);
  column1_position_ = content_float("column1Position", 0);
  column2_position_ = content_float("column2Position", 0);
  y_position_ = content_float("yPosition", 0);
}

void CreditsScreen::on_after_initialize_from_content_handler(UIControl*) {
  pnl_game_design_->set_position(Vector2(column1_position_, y_position_));
  pnl_art_->set_position(Vector2(pnl_game_design_->left(), pnl_game_design_->bottom() + panel_spacing_));
  pnl_music_->set_position(Vector2(pnl_game_design_->left(), pnl_art_->bottom() + panel_spacing_));
  pnl_add_level_design_->set_position(Vector2(pnl_game_design_->left(), pnl_music_->bottom() + panel_spacing_));
  pnl_additional_sound_effects_->set_position(Vector2(pnl_add_level_design_->left(), pnl_add_level_design_->bottom() + panel_spacing_));
  pnl_team_->set_position(Vector2(pnl_special_thanks_->left(), pnl_add_level_design_->bottom() + panel_spacing_));
}

void CreditsScreen::on_update(const BrainGameTime& t) {
  SnailsScreen::on_update(t);
  if (state_ != ScreenState::Active) return;
  if (!input()->has(InputBase::Back) && !input()->has(InputBase::Accept)) return;
  ScreenGlobalCache& c = navigator()->global_cache;
  auto caller = (ScreenType)c.get_int(global_cache_keys::CREDITS_SCREEN_CALLER, (i64)ScreenType::MainMenu);
  if (caller == ScreenType::MainMenu) {
    c.set_int(global_cache_keys::MAIN_SCREEN_STARTUP_MODE, (i64)MainMenuScreen::StartupType::TitleAndMenuVisible);
    navigate_to(screen_type_name(ScreenType::MainMenu), ScreenTransitions::leafs_closing, ScreenTransitions::leafs_opening);
  } else if (caller == ScreenType::Options) {
    c.set_int(global_cache_keys::OPTIONS_STARTUP_MODE, (i64)OptionsScreen::StartupType::MenuVisible);
    navigate_to(screen_type_name(ScreenType::Options), ScreenTransitions::leafs_closing, ScreenTransitions::leafs_opening);
  }
}

void CreditsScreen::tmr_show_panels_on_timer(UIControl*) {
  i32 index = timer_index_;
  if (index <= 7 && show_sound_) show_sound_->play();
  switch (index) {
    case 0: title_->show(); tmr_show_panels_->time = 500; break;
    case 1: img_brains_logo_->show(); tmr_show_panels_->time = 500; break;
    case 2: pnl_game_design_->show(); break;
    case 3: pnl_art_->show(); break;
    case 4: pnl_music_->show(); break;
    case 5: pnl_add_level_design_->show(); break;
    case 6: pnl_special_thanks_->show(); break;
    case 7:
      pnl_team_->show();
      if (applause_sound_) applause_sound_->play();
      break;
    default:
      tmr_show_panels_->enabled = false;
      state_ = ScreenState::Active;
      break;
  }
  timer_index_ = index + 1;
}

}  // namespace snails
