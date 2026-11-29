#include "snails_game.h"

#include "core/log.h"
#include "localization/language_manager.h"
#include "resources/resource_manager.h"
#include "screens/awards_screen.h"
#include "screens/credits_screen.h"
#include "screens/gameplay_screen.h"
#include "screens/how_to_play_screen.h"
#include "screens/in_game_screens.h"
#include "screens/intro_screens.h"
#include "screens/main_menu_screen.h"
#include "screens/options_screen.h"
#include "screens/theme_selection.h"
#include "screens/transitions.h"
#include "stages/levels.h"

namespace snails {

SnailsGame::SnailsGame(StrView save_dir, const Array<String>& legacy_dirs)
    : save_dir_(save_dir), legacy_dirs_(legacy_dirs) {}

SnailsGame::~SnailsGame() {
  if (services().cursor == &cursor_) services().cursor = nullptr;
  ScreenTransitions::destroy();
  delete profiles_;
  Levels::destroy();
}

void SnailsGame::load_settings() {
  const Record* r = resources().record(generic_consts::SETTINGS_RESOURCE_NAME, CACHE_STATIC);
  // The FNA build compiled the MacOSX branch of BrainSettings on every desktop.
  if (r && game_settings_.load(*r, settings_platform())) settings_ = &game_settings_;
  if (settings_platform() == StrView("PSMobile")) {
    // The Vita has everything at once: the front panel (also the pointer, with two-finger pinch), the rear
    // panel (right button), and the buttons and sticks; the last one used decides the mode.
    BrainSettings& b = game_settings_;
    b.use_touch = b.use_gamepad = b.use_mouse = true;
    b.with_rumble = false;
    game_settings_.back_quits_game = false;  // the PS button leaves the app; Circle only goes back
    b.live_input_switching = true;
    b.set_gamepad_mode(false);
  }
  String custom = String::format("%s/CustomStages", save_dir_.c_str());
  if (game_settings_.allow_custom_stages) game_settings_.custom_stages_folder = custom;
}

void SnailsGame::on_initialize() {
  // InitializeProfile: the desktop manager loads synchronously.
  profiles_ = new PlayersProfileManager(save_dir_);
  profiles_->legacy_dirs = legacy_dirs_;
  if (game_settings_.delete_player_profile) profiles_->delete_profile();
  profiles_->begin_load();
  // ShowEULA and the screen-mode query used Windows Forms (FORMS_SUPPORT), not in the desktop builds.

  services().cursor = &cursor_;
  cursor_.load_cursor(sprite_resources::PLAYER_CURSOR_DEFAULT, game_cursors::Default);
  cursor_.load_cursor(sprite_resources::PLAYER_CURSOR_BUSY, game_cursors::Busy);
  cursor_.load_cursor(sprite_resources::PLAYER_CURSOR_FORBIDDEN, game_cursors::Forbidden);
  cursor_.load_cursor(sprite_resources::PLAYER_CURSOR_SALT, game_cursors::Salt);
  cursor_.load_cursor(sprite_resources::PLAYER_CURSOR_SALT_FORBIDDEN, game_cursors::SaltForbidden);
  cursor_.load_cursor(sprite_resources::PLAYER_CURSOR_OUTOFSTOCK, game_cursors::OutOfStock);
  cursor_.load_cursor(sprite_resources::PLAYER_CURSOR_CAM_PAN, game_cursors::MapPanCursor);
  cursor_.set_visible(false);
  cursor_.set_cursor(game_cursors::Default);

  navigator().navigate_to(game_settings_.startup_screen_group, game_settings_.startup_screen);
  ScreenTransitions::initialize();
  // StageObjectFactory.Initialize and the tutorial come with the gameplay port. The user-defined
  // resource caches (STAGE_THUMBNAILS, ...) are created on first use by the resource manager.
  initialize_footer_messages();
  on_language_changed.add(Delegate<void()>::bind<SnailsGame, &SnailsGame::on_language_changed_handler>(this));
  services().clear_color = Color::white();
  achievement_retry_enabled = true;
}

void SnailsGame::initialize_footer_messages() {
  footer_messages_.clear();
  footer_messages_.push(language_manager::get_string("MSG_FOOTER_GET_WP_VERSION"));
}

Screen* SnailsGame::create_screen(ScreenNavigator* nav, StrView id) {
  switch (parse_screen_type(id)) {
    case ScreenType::Startup: return new StartupScreen(nav);
    case ScreenType::BrainsLogo: return new BrainsLogoScreen(nav);
    case ScreenType::MainMenu: return new MainMenuScreen(nav);
    case ScreenType::Quit: return new QuitGameScreen(nav);
    case ScreenType::Options: return new OptionsScreen(nav);
    case ScreenType::ThemeSelection: return new ThemeSelectionScreen(nav);  // HD (LD/LDW used ThemeSelectionLDScreen)
    case ScreenType::Credits: return new CreditsScreen(nav);
    case ScreenType::Awards: return new AwardsScreen(nav);
    case ScreenType::HowToPlay: return new HowToPlayScreen(nav);
    case ScreenType::ThemeUnlocked: return new ThemeUnlockedScreen(nav);
    case ScreenType::StageStart: return new StageStartScreen(nav);
    case ScreenType::Gameplay: return new GameplayScreen(nav);
    case ScreenType::InGameOptions: return new InGameOptionsScreen(nav);
    case ScreenType::StageCompleted: return new StageCompletedScreen(nav);
    case ScreenType::MissionFailed: return new MissionFailedScreen(nav);
    default: return nullptr;  // not ported yet (the navigator logs it)
  }
}

}  // namespace snails
