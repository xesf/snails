#include "screens/main_menu_screen.h"

#include "configuration/game_settings.h"
#include "player/achievements.h"
#include "player/achievements_type.h"
#include "resources/resource_manager.h"
#include "snails_game.h"
#include "stages/levels.h"

namespace snails {

static PlayerProfile* current_profile() {
  SnailsGame* g = SnailsGame::instance();
  return g ? g->profiles().current_profile() : nullptr;
}

static void notify_achievement(i32 type) {
  if (AchievementsManager* am = services().achievements) am->notify(type);
}

enum class OptionsStartupType : u8 { MenuHidden, MenuVisible };  // OptionsScreen.StartupType

bool MainMenuScreen::show_purchase_button() const { return is_trial() && settings().with_app_store; }

void MainMenuScreen::on_load() {
  SnailsScreen::on_load();
  ResourceManager& rm = *services().resources;
  if (SnailsGame* g = SnailsGame::instance()) g->theme_music = Music(rm.music(audio_tags::MAIN_MENU_THEME, CACHE_TEMPORARY));
  name = "MainMenu";
  show_credits_option = false;
  show_how_to_play_option = true;
  background_image_blend_color = colors::MainMenuScrBkColor;

  intro_picture_ = make_ref<UIIntroPicture>(this);
  intro_picture_->name = "_introPicture";
  intro_picture_->set_parent_alignment(align::HorizontalyVertically);
  intro_picture_->hide_effect = make_ref<ColorEffect>(Color(255, 255, 255, 255), Color(0, 0, 0, 0), 0.05f, false);
  intro_picture_->show_effect = make_ref<ColorEffect>(Color(0, 0, 0, 0), Color(255, 255, 255, 255), 0.025f, false);
  // The picture is drawn for the native 1280 wide screen: scale it to the canvas (not the window's nominal size,
  // which on the Vita is 960 while the canvas is the HD one), so it reaches the right edge on a wide canvas.
  f32 canvas_ratio = (f32)services().screen_width / (f32)settings().native_screen_width;
  intro_picture_->scale_childs(Vector2(canvas_ratio, canvas_ratio));
  controls().add(intro_picture_);

  cap_press_any_key_ = make_ref<UICaption>(this, "", Color::white(), UICaption::CaptionStyle::IntroPressAnyKey);
  cap_press_any_key_->name = "_capPressAnyKey";
  cap_press_any_key_->set_parent_alignment(align::Horizontaly);
  cap_press_any_key_->set_position(Vector2(0, 8000));
  cap_press_any_key_->set_text_resource_id("LBL_PRESS_ANY_BUTTON");
  controls().add(cap_press_any_key_);
  intro_picture_->send_to_back();
  blink_sound_ = rm.sample(audio_tags::TEXT_BLINK, CACHE_TEMPORARY);
  cap_press_any_key_->set_effect(
      make_ref<brain::BlinkEffect>(800, 300, cap_press_any_key_.get(), blink_sound_.get(), cap_press_any_key_->blend_color()));

  pnl_body_ = make_ref<UIMainMenuBodyPanel>(this);
  controls().add(pnl_body_);
  mnu_main_ = make_ref<UISnailsMenu>(this);
  mnu_main_->name = "_mnuMain";
  mnu_main_->set_size(Size(3000.0f, 3800.0f));
  mnu_main_->set_visible(false);
  mnu_main_->set_text_resource_id("MNU_MAIN_MENU");
  mnu_main_->default_item_index = 0;
  mnu_main_->on_menu_shown_begin.add(UIControl::UIEvent::Handler::bind<MainMenuScreen, &MainMenuScreen::menu_on_shown_begin>(this));
  mnu_main_->on_menu_shown.add(UIControl::UIEvent::Handler::bind<MainMenuScreen, &MainMenuScreen::menu_on_shown>(this));
  mnu_main_->on_menu_hide_begin.add(UIControl::UIEvent::Handler::bind<MainMenuScreen, &MainMenuScreen::menu_on_hide_begin>(this));
  mnu_main_->set_parent_alignment(align::HorizontalyVertically);
  pnl_body_->controls().add(mnu_main_);

  typedef UIControl::UIEvent::Handler H;
  itm_new_game_ = mnu_main_->add_menu_item("MNU_ITEM_PLAY", H::bind<MainMenuScreen, &MainMenuScreen::on_new_game>(this), 0, false);
  itm_stage_selection_ =
      mnu_main_->add_menu_item("MNU_ITEM_STAGE_SELECTION", H::bind<MainMenuScreen, &MainMenuScreen::on_stage_selection>(this), 0, false);
  mnu_main_->add_menu_item("MNU_ITEM_CREDITS", H::bind<MainMenuScreen, &MainMenuScreen::on_credits>(this), 0, false, show_credits_option);
  mnu_main_->add_menu_item("MNU_ITEM_AWARDS", H::bind<MainMenuScreen, &MainMenuScreen::on_achievements>(this), 0, false, true);
  mnu_main_->add_menu_item("MNU_ITEM_OPTIONS", H::bind<MainMenuScreen, &MainMenuScreen::on_options>(this), 0);
  if (settings().show_quit_options)
    mnu_main_->add_menu_item("MNU_ITEM_QUIT", H::bind<MainMenuScreen, &MainMenuScreen::on_quit>(this), InputBase::Back, true);
  else if (settings().back_quits_game)
    on_back.add(H::bind<MainMenuScreen, &MainMenuScreen::on_back_confirm>(this));

  btn_purchase_ = make_ref<UISnailsButton>(this, "BTN_PURCHASE", UISnailsButton::ButtonSizeType::Medium, InputBase::None,
                                           H::bind<MainMenuScreen, &MainMenuScreen::on_purchase>(this), true);
  btn_purchase_->name = "_btnPurchase";
  btn_purchase_->set_parent_alignment(align::Bottom | align::Left);
  controls().add(btn_purchase_);
  // The DEBUG-only player stats button is not ported.

  timer_show_menu_ = make_ref<UITimer>(this, 750, false);
  timer_show_menu_->on_timer.add(H::bind<MainMenuScreen, &MainMenuScreen::on_timer_show_menu>(this));
  controls().add(timer_show_menu_);
  on_open_transition_ended.add(H::bind<MainMenuScreen, &MainMenuScreen::on_open_transition_ended_handler>(this));
  on_popup_closed.add(H::bind<MainMenuScreen, &MainMenuScreen::on_popup_closed_handler>(this));
  on_gameplay_mode_changed.add(H::bind<MainMenuScreen, &MainMenuScreen::on_gameplay_mode_changed_handler>(this));
  show_trial_tag = true;
  show_rate_tag = true;
}

void MainMenuScreen::update_new_game_item() {
  PlayerProfile* p = current_profile();
  if (!p) return;
  itm_new_game_->set_text_resource_id(p->has_started_new_game() ? "MNU_ITEM_CONTINUE" : "MNU_ITEM_PLAY");
  itm_stage_selection_->set_enabled(p->has_started_new_game());
}

void MainMenuScreen::on_start() {
  SnailsScreen::on_start();
  SnailsGame* g = SnailsGame::instance();
  if (g && g->theme_music.song()) g->theme_music.play(true);
  start_type_ = (StartupType)navigator()->global_cache.get_int(global_cache_keys::MAIN_SCREEN_STARTUP_MODE,
                                                               (i64)StartupType::IntroPicture);
  switch (start_type_) {
    case StartupType::AllHidden:
      mnu_main_->set_visible(false);
      timer_show_menu_->reset();
      timer_show_menu_->enabled = true;
      intro_picture_->reset_background_alpha();
      cap_press_any_key_->set_visible(false);
      state_ = State::MainMenu;
      btn_purchase_->set_visible(false);
      break;
    case StartupType::TitleVisibleMenuHidden:
      btn_purchase_->set_visible(false);
      if (show_purchase_button()) btn_purchase_->show();
      mnu_main_->show();
      cap_press_any_key_->set_visible(false);
      state_ = State::MainMenu;
      break;
    case StartupType::TitleAndMenuVisible:
      mnu_main_->show_without_effects();
      intro_picture_->set_background_alpha();
      cap_press_any_key_->set_visible(false);
      state_ = State::MainMenu;
      btn_purchase_->set_visible(show_purchase_button());
      mnu_main_->set_accept_controller_input(true);
      break;
    case StartupType::IntroPicture:
      intro_picture_->reset_background_alpha();
      mnu_main_->set_visible(false);
      btn_purchase_->set_visible(false);
      state_ = State::PressAnyKey;
      timer_show_menu_->enabled = false;
      instruction_bar()->set_visible(false);
      break;
  }
  intro_picture_->initialize();
  intro_picture_->set_save_state(
      static_cast<const UIIntroPicture::SaveState*>(navigator()->global_cache.get_object(global_cache_keys::INTRO_PICTURE_STATE)));
  input()->reset_time_idle();
  update_new_game_item();
  enable_input();
}

void MainMenuScreen::on_update(const BrainGameTime& t) {
  SnailsScreen::on_update(t);
  InputBase& in = *input();
  if (settings().back_quits_game_on_intro_picture && in.has(InputBase::Back) && intro_picture_->visible()) {
    quit_game();
    return;
  }
  switch (state_) {
    case State::PressAnyKey:
      if (!is_trial()) notify_achievement(achievements_type::PurchaseTheGame);
      if (in.check_action_start_pressed()) state_ = State::AssyncronousLoad;
      break;
    case State::AssyncronousLoad:
      if (!settings().async_profile_loading) {
        state_ = State::ShowMainMenu;
      } else {
        // The desktop profile manager has always completed.
        update_new_game_item();
        PlayerProfile* p = current_profile();
        if (p && !p->overscan_set && settings().allow_overscan_adjustment) {
          navigator()->global_cache.set_int(global_cache_keys::OVERSCAN_CALLER_SCREEN, (i64)ScreenType::InGameOptions);
          navigate_to(screen_type_name(ScreenType::Overscan), ScreenTransitions::fade_out, ScreenTransitions::fade_in);
        } else {
          state_ = State::ShowMainMenu;
        }
      }
      break;
    case State::ShowMainMenu:
      intro_picture_->fade_in_background();
      cap_press_any_key_->set_visible(false);
      in.reset_time_idle();
      state_ = State::MainMenu;
      mnu_main_->show();
      break;
    case State::MainMenu:
      // On a console (no Quit item, Back does not quit) Back returns to the intro picture, as the idle timer does.
      if ((in.time_idle_ms() > TIME_IDLE_SHOW_INTRO_PIC) ||
          (!settings().back_quits_game && !settings().show_quit_options && accept_controller_input_ && mnu_main_->visible() &&
           in.has(InputBase::Back))) {
        intro_picture_->fade_out_background();
        mnu_main_->hide();
        in.reset_time_idle();
        state_ = State::IntroPicCursorIdle;
      }
      break;
    case State::IntroPicCursorIdle:
      if (in.time_idle_ms() > TIME_IDLE_SHOW_MENU || in.check_action_start_pressed()) state_ = State::ShowMainMenu;
      if (!cap_press_any_key_->visible()) cap_press_any_key_->show();
      break;
    case State::ContinueGame: continue_game(); break;
    default: break;
  }
}

void MainMenuScreen::on_gameplay_mode_changed_handler(UIControl*) {
  if (!is_trial()) {
    btn_purchase_->set_visible(false);
    notify_achievement(achievements_type::PurchaseTheGame);
  }
}

void MainMenuScreen::on_open_transition_ended_handler(UIControl*) {
  if (start_type_ == StartupType::TitleAndMenuVisible) {
    enable_input();
    mnu_main_->set_focus_on_last_selected_item();
  }
}

void MainMenuScreen::menu_on_shown_begin(UIControl*) {
  if (show_purchase_button()) btn_purchase_->show();
}

void MainMenuScreen::menu_on_shown(UIControl*) {
  enable_input();
  mnu_main_->set_focus_on_last_selected_item();
}

void MainMenuScreen::menu_on_hide_begin(UIControl*) { btn_purchase_->hide(); }

void MainMenuScreen::continue_game() {
  PlayerProfile* p = current_profile();
  if (p && p->has_started_new_game()) {
    SnailsGame* g = SnailsGame::instance();
    if (g && g->theme_music.song() && g->theme_music.is_playing() && services().music)
      services().music->fade_music(0, audio_tags::MUSIC_FADE_MSECONDS);
    ScreenGlobalCache& c = navigator()->global_cache;
    c.set_bool(global_cache_keys::SHOW_TIP_ON_LOADING, true);
    // SELECTED_STAGE_INFO holds the LevelStage; the stage screens read Levels::current_stage_info().
    c.set_bool(global_cache_keys::STAGE_START_SHOW_XBOX_HELP, false);
    c.set_int(global_cache_keys::STAGE_START_SCREEN_CALLER, (i64)ScreenType::MainMenu);
    navigate_to("InGame", screen_type_name(ScreenType::StageStart), ScreenTransitions::leafs_closing, Ref<Transition>());
  } else {
    navigator()->global_cache.set_bool(global_cache_keys::AUTO_SELECT_STAGE, false);
    navigate_to(screen_type_name(ScreenType::ThemeSelection), ScreenTransitions::leafs_closing, ScreenTransitions::leafs_opening);
  }
}

void MainMenuScreen::on_new_game(UIControl*) {
  if (settings().use_leaderboards) {
    PlayerProfile* p = current_profile();
    if (p && p->with_remote_services_user()) {  // the same test as the original (not inverted, unlike stage selection)
      show_login();
      return;
    }
  }
  continue_game();
}

void MainMenuScreen::on_stage_selection(UIControl*) {
  if (settings().use_leaderboards) {
    PlayerProfile* p = current_profile();
    if (p && !p->with_remote_services_user()) {
      show_login();
      return;
    }
  }
  navigator()->global_cache.set_bool(global_cache_keys::AUTO_SELECT_STAGE, false);
  navigate_to(screen_type_name(ScreenType::ThemeSelection), ScreenTransitions::leafs_closing, ScreenTransitions::leafs_opening);
}

void MainMenuScreen::on_options(UIControl*) {
  navigator()->global_cache.set_object(global_cache_keys::INTRO_PICTURE_STATE, intro_picture_->get_save_state());
  navigator()->global_cache.set_int(global_cache_keys::OPTIONS_STARTUP_MODE, (i64)OptionsStartupType::MenuHidden);
  navigate_to(screen_type_name(ScreenType::Options), Ref<Transition>(), Ref<Transition>());
}

void MainMenuScreen::on_credits(UIControl*) {
  navigator()->global_cache.set_int(global_cache_keys::CREDITS_SCREEN_CALLER, (i64)ScreenType::MainMenu);
  navigate_to(screen_type_name(ScreenType::Credits), ScreenTransitions::leafs_closing, ScreenTransitions::leafs_opening);
}

void MainMenuScreen::on_achievements(UIControl*) {
  navigate_to(screen_type_name(ScreenType::Awards), ScreenTransitions::leafs_closing, ScreenTransitions::leafs_opening);
}

void MainMenuScreen::quit_game() {
  navigate_to(screen_type_name(ScreenType::Quit), ScreenTransitions::fade_out, Ref<Transition>());
}

void MainMenuScreen::show_login() { navigator()->pop_up(screen_type_name(ScreenType::Login)); }

// --- QuitGameScreen ----------------------------------------------------------------------------------

void QuitGameScreen::on_update(const BrainGameTime&) {
  if (SnailsGame* g = SnailsGame::instance()) {
    g->profiles().save();
    g->quit();
  }
}

}  // namespace snails
