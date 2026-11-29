#pragma once
// Port of SnailsEngine/Player/PlayerProfile.cs.

#include "game_services.h"
#include "player/player_stats.h"

namespace snails {

class PlayerProfile {
 public:
  static constexpr i32 DEFAULT_MUSIC_VOLUME = 80, DEFAULT_SFX_VOLUME = 100;  // unused by the original too

  String name;
  bool is_anonymous = false;
  bool overscan_set = false;
  bool use_game_pad_vibration = true;
  bool show_tutorial = true;
  PlayerStats player_stats;
  i32 last_played_stage_nr = 1;
  ThemeType last_played_theme = ThemeType::ThemeA;
  bool screen_mode_selected = false, fullscreen = false;
  String eula_accepted_in_version;
  i32 last_hint_message_seen = 0;
  String remote_services_username, remote_services_password;
  bool game_was_rated = false;

  explicit PlayerProfile(StrView name);

  bool viewport_set() const { return viewport_set_; }
  void set_viewport_set(bool v) { viewport_set_ = v; }
  const Rectangle& viewport() const { return viewport_; }
  void set_viewport(const Rectangle& v) { viewport_set_ = true; viewport_ = v; }
  i32 sound_volume() const { return sound_volume_; }  // percent
  bool set_sound_volume(i32 v);  // false (and unchanged) outside 0..100, where the original threw
  i32 music_volume() const { return music_volume_; }
  bool set_music_volume(i32 v);
  bool any_stage_played() const { return player_stats.total_playing_time.ticks != 0; }
  bool has_started_new_game() const { return any_stage_played(); }
  bool with_remote_services_user() const { return !remote_services_username.empty() && !remote_services_password.empty(); }

  const Array<i32>& achievements_earned() const { return achievements_earned_; }
  bool is_achievement_earned(i32 type) const;
  void mark_achievement_earned(i32 type);
  void mark_achievement_not_earned(i32 type);
  void clear_achievements() { achievements_earned_.clear(); }
  bool is_tutorial_topic_read(i32 id) const;
  void mark_tutorial_topic_as_read(i32 id);

  // Reading also sets the current language and GameSettings.CustomStagesFolder, as the original did.
  void init_from_record(const Record& r);
  void to_record(Record& out) const;  // "Profile"

 private:
  bool viewport_set_ = false;
  Rectangle viewport_;
  i32 sound_volume_ = 100, music_volume_ = 100;
  Array<i32> tutorial_topics_read_;
  Array<i32> achievements_earned_;
};

LanguageCode parse_language_code(StrView s, LanguageCode def);

}  // namespace snails
