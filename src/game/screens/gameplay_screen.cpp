#include "screens/gameplay_screen.h"

#include "configuration/game_settings.h"
#include "consts.h"
#include "core/log.h"
#include "resources/resource_manager.h"
#include "screens/transitions.h"
#include "snails_game.h"
#include "stages/gameplay_input.h"
#include "stages/levels.h"
#include "stages/stage.h"

namespace snails {

// --- GameplayScreen ----------------------------------------------------------------------------------

GameplayScreen* GameplayScreen::instance_ = nullptr;

GameplayScreen::GameplayScreen(ScreenNavigator* owner) : Screen(owner) {
  instance_ = this;
  on_open_transition_ended.add(Screen::ScreenEvent::Handler::bind<GameplayScreen, &GameplayScreen::on_open_transition_ended_handler>(this));
}

GameplayScreen::~GameplayScreen() {
  if (instance_ == this) instance_ = nullptr;
}

Stage* GameplayScreen::current_stage() const { return levels_ && Levels::current() ? levels_->stage() : nullptr; }

void GameplayScreen::initialize(ScreenNavigator* navigator) {
  Screen::initialize(navigator);
  InputBase::Config c;
  c.use_mouse = settings().use_mouse;
  c.use_keyboard = settings().use_keyboard;
  c.use_gamepad = settings().use_gamepad || settings().live_input_switching;  // devices for both modes
  c.use_mouse = settings().use_mouse || settings().live_input_switching;
  c.use_touch = settings().use_touch;
  delete input_;
  input_ = new GameplayInput(navigator->input_source());
  input_->initialize(c);
}

void GameplayScreen::on_open_transition_ended_handler(UIControl*) {
  if (Stage* s = current_stage()) s->on_open_transition_ended();
}

void GameplayScreen::on_load() { levels_ = Levels::load(); }

void GameplayScreen::on_start() {
  input_->reset();
  Stage* st = current_stage();
  if (!st) {
    BRAIN_LOG_ERROR("GameplayScreen: no stage loaded");
    return;
  }
  st->gameplay_input = gameplay_input();
  st->gameplay_recorder.attach(st->gameplay_input);
  st->time_multiplier = &time_multiplier;
  time_multiplier = Stage::NORMAL_TIME_MULTIPLIER;
  st->is_paused = false;
  st->start();
  if (Cursor* c = services().cursor) c->set_visible(settings().cursor_shown());
  if (settings().use_gamepad && !settings().use_mouse) center_cursor();
  if (services().samples) services().samples->use_audible_bounding_square = true;
}

void GameplayScreen::on_update(const BrainGameTime& t) {
  Stage* st = current_stage();
  if (!st) return;
  st->handle_events(t);
  st->update(t);
}

void GameplayScreen::on_draw() {
  if (Stage* st = current_stage()) st->draw();
}

void GameplayScreen::on_unload() {
  // Levels::current(), not levels_: at shutdown the game destroys Levels before the navigator unloads.
  if (Levels* l = Levels::current()) l->unload_content();
}

void GameplayScreen::game_lost_focus() {
  Screen::game_lost_focus();
  if (Stage* st = current_stage()) st->game_lost_focus();
}

// --- StageStartScreen --------------------------------------------------------------------------------

StageStartScreen::StageStartScreen(ScreenNavigator* owner) : SnailsScreen(owner, ScreenType::StageStart) {}

void StageStartScreen::on_load() {
  SnailsScreen::on_load();
  background_image = nullptr;
  name = "StageStart";
  set_background_type(ScreenBackgroundType::Leafs);
  load_hint_message_ = make_ref<UILoadingTip>(this);
  controls().add(load_hint_message_);
}

bool StageStartScreen::tip_message_visible() const {
  return navigator()->global_cache.get_bool(global_cache_keys::SHOW_TIP_ON_LOADING, false) &&
         UILoadingTip::available_for_current_locale();
}

void StageStartScreen::show_tip() {
  if (!tip_message_visible()) return;
  load_hint_message_->initialize_hint_text();
  load_hint_message_->set_visible(true);
  minimum_time_ms_ = load_hint_message_->message_size() * 60.0;
}

void StageStartScreen::on_start() {
  SnailsScreen::on_start();
  disable_input();
  load_started_ = loaded_ = false;
  frame_drawn_ = false;
  minimum_time_ms_ = 0;
  load_hint_message_->set_visible(false);
  if (!Levels::current_level_stage) {  // a direct start: the settings' startup stage
    Levels* levels = Levels::load();
    if (levels) Levels::current_level_stage = levels->get_level_stage(settings().startup_theme, settings().startup_stage_nr);
  }
  if (const LevelStage* ls = Levels::current_level_stage) {
    Levels::current_stage_nr = ls->stage_nr;
    Levels::current_theme = ls->theme_id;
  }
}

void StageStartScreen::on_update(const BrainGameTime& t) {
  SnailsScreen::on_update(t);
  if (loaded_) {
    // LoadStageSync slept until the tip had been up for MinimumTime; this waits without blocking.
    if (services().real_time_ms - load_start_ms_ >= minimum_time_ms_) {
      loaded_ = false;
      start_game();
    }
    return;
  }
  if (load_started_) return;
  if (!frame_drawn_) {  // one update so the leafs and the tip are on screen while the stage loads
    show_tip();
    frame_drawn_ = true;
    return;
  }
  load_started_ = true;
  load_start_ms_ = services().real_time_ms;
  loaded_ = load_stage();
}

bool StageStartScreen::load_stage() {
  if (Cursor* c = services().cursor) c->set_cursor(game_cursors::Busy);
  Levels* levels = Levels::load();
  const LevelStage* ls = Levels::current_level_stage;
  Stage* st = levels && ls ? levels->load_stage(ls->stage_id, true) : nullptr;
  if (Cursor* c = services().cursor) c->set_cursor(game_cursors::Default);
  if (!st) {
    BRAIN_LOG_ERROR("StageStart: the stage could not be loaded");
    navigate_to("MainMenu", screen_type_name(ScreenType::ThemeSelection), ScreenTransitions::leafs_closed,
                ScreenTransitions::leafs_opening);
    return false;
  }
  if (SnailsGame* g = SnailsGame::instance()) {
    if (PlayerProfile* p = g->profiles().current_profile()) {
      if (!ls->is_custom_stage) {  // the original stored these when the briefing board closed
        p->last_played_stage_nr = Levels::current_stage_nr;
        p->last_played_theme = Levels::current_theme;
        g->profiles().save();
      }
    }
  }
  return true;
}

void StageStartScreen::start_game() {
  navigate_to(screen_type_name(ScreenType::Gameplay), Ref<Transition>(), ScreenTransitions::leafs_opening);
}

}  // namespace snails
