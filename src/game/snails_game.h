#pragma once
// Port of SnailsEngine/SnailsGame.cs: the game's BrainGame. Screens not ported yet are logged and
// skipped by the navigator.

#include "brain_game.h"
#include "configuration/game_settings.h"
#include "player/players_profile_manager.h"

namespace snails {

class SnailsGame : public BrainGame {
 public:
  // save_dir: where profile.sav lives; legacy_dirs: where to look for an old PlayerProfile.bdf.
  SnailsGame(StrView save_dir, const Array<String>& legacy_dirs);
  ~SnailsGame() override;

  static SnailsGame* instance() { return (SnailsGame*)BrainGame::instance(); }
  GameSettings& game_settings() { return game_settings_; }
  PlayersProfileManager& profiles() { return *profiles_; }
  const Array<String>& footer_messages() const { return footer_messages_; }
  Music theme_music;  // SnailsGame.ThemeMusic (song() is null when unset)
  bool achievement_retry_enabled = false;

 protected:
  Screen* create_screen(ScreenNavigator* owner, StrView screen_id) override;
  void load_settings() override;
  void on_initialize() override;

 private:
  void initialize_footer_messages();
  void on_language_changed_handler() { initialize_footer_messages(); }
  GameSettings game_settings_;
  PlayersProfileManager* profiles_ = nullptr;
  SoftwareCursor cursor_;
  Array<String> footer_messages_;
  String save_dir_;
  Array<String> legacy_dirs_;
};

}  // namespace snails
