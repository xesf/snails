#pragma once
// Port of SnailsEngine/Screens/GameplayScreen.cs and StageStartScreen.cs.
// StageStart loads the stage chosen in the global cache and starts it, showing a loading tip when
// SHOW_TIP_ON_LOADING is set. Not ported: the briefing board (every caller sets
// STAGE_START_SHOW_STAGE_INFO to false: "never shows stage briefing"), the Xbox controller help, the
// rate dialog (AllowRate is off) and the paid-version advert.

#include "screens/controls/loading_tip.h"
#include "screens/snails_screen.h"
#include "ui/screen.h"

namespace snails {

class GameplayInput;
class Levels;
class Stage;

class GameplayScreen : public Screen {
 public:
  explicit GameplayScreen(ScreenNavigator* owner);
  ~GameplayScreen() override;
  static GameplayScreen* instance() { return instance_; }
  GameplayInput* gameplay_input() const { return (GameplayInput*)input_; }
  Stage* current_stage() const;

  void initialize(ScreenNavigator* navigator) override;  // the GameplayInput replaces the screen's input
  void on_load() override;
  void on_start() override;
  void on_update(const BrainGameTime& t) override;
  void on_draw() override;
  void on_unload() override;
  void game_lost_focus() override;

 private:
  void on_open_transition_ended_handler(UIControl*);
  static GameplayScreen* instance_;
  Levels* levels_ = nullptr;
};

class StageStartScreen : public SnailsScreen {
 public:
  explicit StageStartScreen(ScreenNavigator* owner);
  void on_load() override;
  void on_start() override;
  void on_update(const BrainGameTime& t) override;

 private:
  bool tip_message_visible() const;
  void show_tip();
  bool load_stage();
  void start_game();
  bool load_started_ = false, loaded_ = false;
  bool frame_drawn_ = false;  // load after the leafs (and the tip) have been drawn once
  f64 load_start_ms_ = 0, minimum_time_ms_ = 0;  // _asyncLoad.MinimumTime: time to read the tip
  Ref<UILoadingTip> load_hint_message_;
};

}  // namespace snails
