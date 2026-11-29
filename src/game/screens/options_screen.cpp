#include "screens/options_screen.h"

#include "configuration/game_settings.h"
#include "screens/how_to_play_screen.h"
#include "screens/main_menu_screen.h"
#include "snails_game.h"

namespace snails {

typedef UIControl::UIEvent::Handler H;

static PlayerProfile* current_profile() {
  SnailsGame* g = SnailsGame::instance();
  return g ? g->profiles().current_profile() : nullptr;
}

// --- UISoundMenu -------------------------------------------------------------------------------------

UISoundMenu::UISoundMenu(UIScreen* owner) : UISnailsMenu(owner) {
  set_title_size(UISnailsMenuTitle::TitleSize::Big);
  item_size = MenuItemSize::Big;
  set_text_resource_id("MNU_SOUND_SETTINGS");
  fx_slider_ = add_slider_item("MNU_ITEM_SOUND_VOLUME");
  fx_slider_->on_value_changed.add(H::bind<UISoundMenu, &UISoundMenu::fx_on_value_changed>(this));
  music_slider_ = add_slider_item("MNU_ITEM_MUSIC_VOLUME");
  music_slider_->on_value_changed.add(H::bind<UISoundMenu, &UISoundMenu::music_on_value_changed>(this));
  music_slider_->on_value_changed_ended.add(H::bind<UISoundMenu, &UISoundMenu::music_on_value_changed_ended>(this));
  on_menu_shown_begin.add(H::bind<UISoundMenu, &UISoundMenu::on_shown_begin>(this));
  on_menu_shown.add(H::bind<UISoundMenu, &UISoundMenu::on_shown>(this));
  on_back_pressed.add(H::bind<UISoundMenu, &UISoundMenu::on_back>(this));
  on_resize();
  set_with_back_button(true);
}

void UISoundMenu::on_shown(UIControl*) {
  static_cast<SnailsScreen*>(screen_owner)->enable_input();
  fx_slider_->focus();
  screen_owner->cursor_snap_directions = snap::Up | snap::Down;
  control_ready_ = true;
}

void UISoundMenu::on_shown_begin(UIControl*) {
  control_ready_ = false;
  PlayerProfile* p = current_profile();
  fx_slider_->set_value(p ? (f32)p->sound_volume() : 100.0f);
  fx_slider_->set_play_changed_sound(true);
  music_slider_->set_value(p ? (f32)p->music_volume() : 100.0f);
  music_slider_->set_play_changed_sound(false);
}

void UISoundMenu::fx_on_value_changed(UIControl*) {
  if (PlayerProfile* p = current_profile()) p->set_sound_volume((i32)fx_slider_->value());
  if (services().samples) services().samples->set_master_volume(fx_slider_->value() / 100);
}

void UISoundMenu::music_on_value_changed(UIControl*) {
  MusicManager* mm = services().music;
  if (stop_play_music && control_ready_ && mm) {
    // The in-game options also restart the stage music (Levels.CurrentLevel.StageSound), with the stages.
    if (mm->is_music_paused()) mm->resume_music();
  }
  if (PlayerProfile* p = current_profile()) p->set_music_volume((i32)music_slider_->value());
  if (mm) mm->set_master_volume(music_slider_->value() / 100);
}

void UISoundMenu::music_on_value_changed_ended(UIControl*) {
  if (stop_play_music && control_ready_ && services().music) services().music->pause_music();
}

// --- UILanguageMenu ----------------------------------------------------------------------------------

UILanguageMenu::UILanguageMenu(UIScreen* owner) : UIControl(owner) {
  menu_ = make_ref<UISnailsMenu>(owner);
  menu_->set_size(Size(3000.0f, 3800.0f));
  menu_->set_visible(false);
  menu_->set_text_resource_id("MNU_LANGUAGE");
  menu_->default_item_index = 1;
  menu_->on_menu_shown.add(H::bind<UILanguageMenu, &UILanguageMenu::menu_on_shown>(this));
  menu_->set_with_back_button(true);
  menu_->on_back_pressed.add(H::bind<UILanguageMenu, &UILanguageMenu::on_back>(this));
  menu_->on_size_changed.add(H::bind<UILanguageMenu, &UILanguageMenu::menu_on_size_changed>(this));
  controls().add(menu_);
  u32 langs = settings().languages;
  if (langs & language_type::English) menu_->add_menu_item("MNU_ITEM_ENGLISH", H::bind<UILanguageMenu, &UILanguageMenu::on_english>(this), 0);
  if (langs & language_type::Portuguese)
    menu_->add_menu_item("MNU_ITEM_PORTUGUESE", H::bind<UILanguageMenu, &UILanguageMenu::on_portuguese>(this), 0);
  if (langs & language_type::French) menu_->add_menu_item("MNU_ITEM_FRENCH", H::bind<UILanguageMenu, &UILanguageMenu::on_french>(this), 0);
  if (langs & language_type::Spanish) menu_->add_menu_item("MNU_ITEM_SPANISH", H::bind<UILanguageMenu, &UILanguageMenu::on_spanish>(this), 0);
  if (langs & language_type::Italian) menu_->add_menu_item("MNU_ITEM_ITALIAN", H::bind<UILanguageMenu, &UILanguageMenu::on_italian>(this), 0);
  if (langs & language_type::German) menu_->add_menu_item("MNU_ITEM_GERMAN", H::bind<UILanguageMenu, &UILanguageMenu::on_german>(this), 0);
  set_size(menu_->size());
  set_position(Vector2(0.0f, 4500.0f));
  set_parent_alignment(align::Horizontaly);
  menu_->set_columns(settings().presentation() == GameSettings::PresentationType::LD ? 2 : 1);
}

void UILanguageMenu::set_language(LanguageCode c) {
  if (BrainGame* g = BrainGame::instance()) g->set_current_language(c);
  on_language_selected(this);
}

void UILanguageMenu::show() {
  set_visible(true);
  menu_->show();
}

void UILanguageMenu::close() {
  set_visible(false);
  invoke_on_hide();
}

// --- OptionsScreen -----------------------------------------------------------------------------------

void OptionsScreen::on_load() {
  SnailsScreen::on_load();
  name = "";
  background_image = nullptr;
  show_credits_option_ = true;
  show_how_to_play_option_ = !settings().show_how_play_in_main_menu;
  intro_picture_ = make_ref<UIIntroPicture>(this);
  intro_picture_->name = "_introPicture2";
  intro_picture_->set_parent_alignment(align::HorizontalyVertically);
  intro_picture_->hide_effect = make_ref<ColorEffect>(Color(255, 255, 255, 255), Color(0, 0, 0, 0), 0.05f, false);
  intro_picture_->show_effect = make_ref<ColorEffect>(Color(0, 0, 0, 0), Color(255, 255, 255, 255), 0.025f, false);
  controls().add(intro_picture_);
  pnl_body_ = make_ref<UIMainMenuBodyPanel>(this);
  controls().add(pnl_body_);

  mnu_options_ = make_ref<UISnailsMenu>(this);
  mnu_options_->name = "_mnuOptions";
  mnu_options_->set_parent_alignment(align::HorizontalyVertically);
  mnu_options_->set_size(Size(3000.0f, 3800.0f));
  mnu_options_->set_text_resource_id("MNU_ITEM_OPTIONS");
  mnu_options_->default_item_index = 0;
  mnu_options_->item_size = UISnailsMenu::MenuItemSize::Medium;
  mnu_options_->on_menu_shown.add(H::bind<OptionsScreen, &OptionsScreen::options_on_shown>(this));
  mnu_options_->on_item_selected_begin.add(H::bind<OptionsScreen, &OptionsScreen::options_on_item_selected_begin>(this));
  mnu_options_->on_back_pressed.add(H::bind<OptionsScreen, &OptionsScreen::options_on_back_pressed>(this));
  mnu_options_->set_with_back_button(true);
  pnl_body_->controls().add(mnu_options_);
  mnu_options_->add_menu_item("MNU_ITEM_SOUND_SETTINGS", H::bind<OptionsScreen, &OptionsScreen::on_sound_settings>(this), 0);
  itm_toggle_fullscreen_ = mnu_options_->add_menu_item(StrView(), H::bind<OptionsScreen, &OptionsScreen::on_toggle_fullscreen>(this), 0,
                                                       false, settings().allow_toggle_full_screen);
  mnu_options_->add_menu_item("MNU_ITEM_LANGUAGE", H::bind<OptionsScreen, &OptionsScreen::on_language>(this), 0);
  item_screen_size_ = mnu_options_->add_menu_item("MNU_ITEM_SCREEN_SIZE", H::bind<OptionsScreen, &OptionsScreen::on_screen_size>(this), 0,
                                                  false, settings().allow_overscan_adjustment);
  mnu_options_->add_menu_item("MNU_ITEM_HOW_TO_PLAY", H::bind<OptionsScreen, &OptionsScreen::on_how_to_play>(this), 0, false,
                              show_how_to_play_option_);
  mnu_options_->add_menu_item("MNU_ITEM_CREDITS", H::bind<OptionsScreen, &OptionsScreen::on_credits>(this), 0, false, show_credits_option_);

  mnu_language_ = make_ref<UILanguageMenu>(this);
  mnu_language_->on_hide.add(H::bind<OptionsScreen, &OptionsScreen::language_on_hide>(this));
  mnu_language_->on_show.add(H::bind<OptionsScreen, &OptionsScreen::language_on_show>(this));
  mnu_language_->set_parent_alignment(align::HorizontalyVertically);
  mnu_language_->on_language_selected.add(H::bind<OptionsScreen, &OptionsScreen::language_on_selected>(this));
  pnl_body_->controls().add(mnu_language_);
  mnu_sound_ = make_ref<UISoundMenu>(this);
  mnu_sound_->on_hide.add(H::bind<OptionsScreen, &OptionsScreen::sound_on_hide>(this));
  mnu_sound_->set_parent_alignment(align::HorizontalyVertically);
  mnu_sound_->on_show.add(H::bind<OptionsScreen, &OptionsScreen::sound_on_show>(this));
  pnl_body_->controls().add(mnu_sound_);
  tmr_generic_ = make_ref<UITimer>(this);
  controls().add(tmr_generic_);
  on_open_transition_ended.add(H::bind<OptionsScreen, &OptionsScreen::on_open_transition_ended_handler>(this));
  on_popup_closed.add(H::bind<OptionsScreen, &OptionsScreen::on_popup_closed_handler>(this));
  show_trial_tag = true;
  show_rate_tag = true;
}

void OptionsScreen::on_open_transition_ended_handler(UIControl*) {
  if (start_type_ == StartupType::MenuVisible) {
    enable_input();
    mnu_options_->set_focus(item_screen_size_);
  }
}

void OptionsScreen::on_start() {
  SnailsScreen::on_start();
  intro_picture_->initialize();
  intro_picture_->show_background_panel();
  intro_picture_->set_background_alpha();
  intro_picture_->set_save_state(
      static_cast<const UIIntroPicture::SaveState*>(navigator()->global_cache.get_object(global_cache_keys::INTRO_PICTURE_STATE)));
  state_ = ScreenState::None;
  footer_message->set_visible(true);
  mnu_options_->idx_last_item_selected = 0;
  set_toggle_screen_mode_menu_item_name();
  mnu_language_->set_visible(false);
  mnu_sound_->set_visible(false);
  disable_input();
  start_type_ = (StartupType)navigator()->global_cache.get_int(global_cache_keys::OPTIONS_STARTUP_MODE, (i64)StartupType::MenuHidden);
  if (start_type_ == StartupType::MenuHidden) {
    mnu_options_->set_visible(false);
    mnu_options_->show();
  } else {
    mnu_options_->show_without_effects();
  }
}

void OptionsScreen::options_on_shown(UIControl*) {
  enable_input();
  mnu_options_->set_focus_on_last_selected_item();
  state_ = ScreenState::MainMenu;
}

void OptionsScreen::on_sound_settings(UIControl*) {
  disable_input();
  state_ = ScreenState::MusicToggle;
  mnu_sound_->show();
}

void OptionsScreen::on_screen_size(UIControl*) {
  disable_input();
  navigator()->global_cache.set_object(global_cache_keys::OPTIONS_LAST_SELECTED_ITEM, Ref<RefCounted>(item_screen_size_));
  navigator()->global_cache.set_int(global_cache_keys::OVERSCAN_CALLER_SCREEN, (i64)ScreenType::Options);
  navigate_to(screen_type_name(ScreenType::Overscan), ScreenTransitions::leafs_closing, ScreenTransitions::leafs_opening);
}

void OptionsScreen::on_language(UIControl*) {
  disable_input();
  state_ = ScreenState::Language;
  mnu_language_->show();
}

void OptionsScreen::on_toggle_fullscreen(UIControl*) {
  SnailsGame* g = SnailsGame::instance();
  if (!g) return;
  g->toggle_full_screen();
  set_toggle_screen_mode_menu_item_name();
  if (PlayerProfile* p = current_profile()) p->fullscreen = g->is_full_screen();
  g->profiles().save();
  enable_input();
}

void OptionsScreen::on_how_to_play(UIControl*) {
  disable_input();
  if (Tutorial* t = Tutorial::instance()) HowToPlayScreen::pop_up(t->topics());
  else enable_input();
}

void OptionsScreen::on_credits(UIControl*) {
  navigator()->global_cache.set_int(global_cache_keys::CREDITS_SCREEN_CALLER, (i64)ScreenType::Options);
  navigate_to(screen_type_name(ScreenType::Credits), ScreenTransitions::leafs_closing, ScreenTransitions::leafs_opening);
}

void OptionsScreen::set_toggle_screen_mode_menu_item_name() {
  if (!itm_toggle_fullscreen_) return;
  SnailsGame* g = SnailsGame::instance();
  itm_toggle_fullscreen_->set_text_resource_id(g && g->is_full_screen() ? "MNU_ITEM_WINDOWED" : "MNU_ITEM_FULLSCREEN");
}

void OptionsScreen::navigate_to_main() {
  if (SnailsGame* g = SnailsGame::instance()) g->profiles().save();
  navigator()->global_cache.set_object(global_cache_keys::INTRO_PICTURE_STATE, intro_picture_->get_save_state());
  navigator()->global_cache.set_int(global_cache_keys::MAIN_SCREEN_STARTUP_MODE, (i64)MainMenuScreen::StartupType::TitleVisibleMenuHidden);
  navigate_to(screen_type_name(ScreenType::MainMenu), Ref<Transition>(), Ref<Transition>());
}

void OptionsScreen::language_on_show(UIControl*) {
  enable_input();
  mnu_language_->set_focus((i32)services().current_language);  // the item order differs; as in the original
}

}  // namespace snails
