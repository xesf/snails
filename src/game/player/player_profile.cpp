#include "player/player_profile.h"

#include <stdlib.h>

#include "brain_game.h"
#include "configuration/game_settings.h"
#include "localization/language_manager.h"
#include "stages/levels.h"

namespace snails {

static GameSettings* game_settings() { return (GameSettings*)services().brain_settings; }

LanguageCode parse_language_code(StrView s, LanguageCode def) {
  for (i32 i = 0; i <= (i32)LanguageCode::de; ++i) {
    StrView n(language_manager::code_name((LanguageCode)i));
    if (n.len != s.len) continue;
    bool eq = true;
    for (u32 k = 0; k < n.len && eq; ++k) eq = (s[k] | 0x20) == n[k];
    if (eq) return (LanguageCode)i;
  }
  return def;
}

PlayerProfile::PlayerProfile(StrView n) : name(n) {
  const GameSettings* gs = game_settings();
  sound_volume_ = (i32)((gs ? gs->default_sound_volume : 1.0f) * 100.0f);
  music_volume_ = (i32)((gs ? gs->default_music_volume : 1.0f) * 100.0f);
  player_stats.unlock_first_stage(ThemeType::ThemeA);
}

bool PlayerProfile::set_sound_volume(i32 v) {
  if (v < 0 || v > 100) return false;
  sound_volume_ = v;
  return true;
}

bool PlayerProfile::set_music_volume(i32 v) {
  if (v < 0 || v > 100) return false;
  music_volume_ = v;
  return true;
}

static bool contains(const Array<i32>& a, i32 v) {
  for (i32 x : a)
    if (x == v) return true;
  return false;
}

bool PlayerProfile::is_achievement_earned(i32 type) const { return contains(achievements_earned_, type); }
void PlayerProfile::mark_achievement_earned(i32 type) {
  if (!contains(achievements_earned_, type)) achievements_earned_.push(type);
}
void PlayerProfile::mark_achievement_not_earned(i32 type) {
  for (u32 i = 0; i < achievements_earned_.size(); ++i)
    if (achievements_earned_[i] == type) {
      achievements_earned_.remove_at(i);
      return;
    }
}
bool PlayerProfile::is_tutorial_topic_read(i32 id) const { return contains(tutorial_topics_read_, id); }
void PlayerProfile::mark_tutorial_topic_as_read(i32 id) {
  if (!contains(tutorial_topics_read_, id)) tutorial_topics_read_.push(id);
}

// "1;2;3;" lists (Convert.ToInt32 of each non-empty part).
static void parse_ids(StrView s, Array<i32>& out) {
  out.clear();
  u32 start = 0;
  for (u32 i = 0; i <= s.len; ++i) {
    if (i < s.len && s[i] != ';') continue;
    if (i > start) {
      String part(s.sub(start, i - start));
      out.push((i32)strtol(part.c_str(), nullptr, 10));
    }
    start = i + 1;
  }
}

static String join_ids(const Array<i32>& ids) {
  String s;
  for (i32 v : ids) s.append(String::format("%d;", v));
  return s;
}

// The original wrote null strings as Null fields.
static FieldValue nullable(const String& s) { return s.empty() ? FieldValue() : FieldValue::str(s); }

void PlayerProfile::init_from_record(const Record& r) {
  name = r.get_string("name");
  const Record* st = r.child("Settings");
  static const Record empty;
  if (!st) st = &empty;
  if (GameSettings* gs = game_settings())
    gs->custom_stages_folder = st->get_string("customStagesFolder", gs->custom_stages_folder);
  overscan_set = st->get_bool("overscanSet", overscan_set);
  viewport_set_ = st->get_bool("viewportSet", viewport_set_);
  if (viewport_set_) {
    viewport_.x = st->get_int("viewportX", viewport_.x);
    viewport_.y = st->get_int("viewportY", viewport_.y);
    viewport_.width = st->get_int("viewportWidth", viewport_.width);
    viewport_.height = st->get_int("viewportHeight", viewport_.height);
  }
  use_game_pad_vibration = st->get_bool("useGamePadVibration", use_game_pad_vibration);
  show_tutorial = st->get_bool("showTutorial", show_tutorial);
  last_hint_message_seen = st->get_int("lastHintMessageSeen", last_hint_message_seen);
  remote_services_username = st->get_string("remoteServicesUsername");
  remote_services_password = st->get_string("remoteServicesPassword");
  game_was_rated = st->get_bool("gameWasRated", game_was_rated);
  sound_volume_ = st->get_int("soundVolume", sound_volume_);
  music_volume_ = st->get_int("musicVolume", music_volume_);
  last_played_stage_nr = st->get_int("lastPlayedStageNr", last_played_stage_nr);
  screen_mode_selected = st->get_bool("screenModeSelected", screen_mode_selected);
  fullscreen = st->get_bool("fullscreen", fullscreen);
  eula_accepted_in_version = st->get_string("eulaAcceptedInVersion", eula_accepted_in_version);
  last_played_theme = parse_theme_type(st->get_string("lastPlayedTheme", theme_type_name(last_played_theme)), last_played_theme);
  LanguageCode lang = parse_language_code(st->get_string("language", language_manager::code_name(services().current_language)),
                                          services().current_language);
  if (BrainGame* g = BrainGame::instance()) g->set_current_language(lang);
  else services().current_language = lang;
  parse_ids(st->get_string("tutorialTopicsRead", ""), tutorial_topics_read_);
  parse_ids(st->get_string("achievementsEarned", ""), achievements_earned_);
  if (const Record* stats = r.child("Statistics")) player_stats.init_from_record(*stats);
}

void PlayerProfile::to_record(Record& out) const {
  out.name = "Profile";
  out.add("name", FieldValue::str(name));
  Record& st = out.add_child("Settings");
  const GameSettings* gs = game_settings();
  st.add("customStagesFolder", nullable(gs ? gs->custom_stages_folder : String()));
  st.add("overscanSet", FieldValue::boolean(overscan_set));
  st.add("viewportSet", FieldValue::boolean(viewport_set_));
  if (viewport_set_) {
    st.add("viewportX", FieldValue::int32(viewport_.x));
    st.add("viewportY", FieldValue::int32(viewport_.y));
    st.add("viewportWidth", FieldValue::int32(viewport_.width));
    st.add("viewportHeight", FieldValue::int32(viewport_.height));
  }
  st.add("useGamePadVibration", FieldValue::boolean(use_game_pad_vibration));
  st.add("showTutorial", FieldValue::boolean(show_tutorial));
  st.add("lastHintMessageSeen", FieldValue::int32(last_hint_message_seen));
  st.add("remoteServicesUsername", nullable(remote_services_username));
  st.add("remoteServicesPassword", nullable(remote_services_password));
  st.add("gameWasRated", FieldValue::boolean(game_was_rated));
  st.add("soundVolume", FieldValue::int32(sound_volume_));
  st.add("musicVolume", FieldValue::int32(music_volume_));
  st.add("lastPlayedStageNr", FieldValue::int32(last_played_stage_nr));
  st.add("lastPlayedTheme", FieldValue::str(theme_type_name(last_played_theme)));
  st.add("language", FieldValue::str(language_manager::code_name(services().current_language)));
  st.add("screenModeSelected", FieldValue::boolean(screen_mode_selected));
  st.add("fullscreen", FieldValue::boolean(fullscreen));
  st.add("eulaAcceptedInVersion", nullable(eula_accepted_in_version));
  st.add("tutorialTopicsRead", FieldValue::str(join_ids(tutorial_topics_read_)));
  st.add("achievementsEarned", FieldValue::str(join_ids(achievements_earned_)));
  player_stats.to_record(out.add_child("Statistics"));
}

}  // namespace snails
