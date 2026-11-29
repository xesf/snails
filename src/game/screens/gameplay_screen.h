#pragma once
// Port of SnailsEngine/Screens/GameplayScreen.cs and StageStartScreen.cs.
// StageStart loads the stage chosen in the global cache and starts it. The briefing board
// (STAGE_START_SHOW_STAGE_INFO), the loading tip and the rate dialog come with their controls.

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
  void load_stage();
  void start_game();
  bool load_started_ = false;
  bool frame_drawn_ = false;  // load after the leafs have been drawn once
};

}  // namespace snails
