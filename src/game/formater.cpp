#include "formater.h"

#include "localization/language_manager.h"

namespace snails {
namespace formater {

using language_manager::get_string;

String format_mode_name(GoalType goal) {
  switch (goal) {
    case GoalType::SnailDelivery: return get_string("GAME_MODE_ESCORT");
    case GoalType::SnailKiller: return get_string("GAME_MODE_KILLER");
    case GoalType::SnailKing: return get_string("GAME_MODE_KING");
    case GoalType::TimeAttack: return get_string("GAME_MODE_TIME");
  }
  return String();  // the original threw on an invalid goal
}

String format_goal_description(const LevelStage& s, bool for_hud) {
  return format_goal_description(s.goal, s.snails_to_save, s.target_time, for_hud);
}

String format_goal_description(GoalType goal, i32 n, TimeSpan t, bool for_hud) {
  switch (goal) {
    case GoalType::SnailDelivery:
      return n == 1 ? cs_format(get_string("GAME_MODE_ESCORT_GOAL_SINGLE")) : cs_format(get_string("GAME_MODE_ESCORT_GOAL"), n);
    case GoalType::TimeAttack: {
      const char* id = for_hud ? (n == 1 ? "GAME_MODE_TIME_GOAL_HUD_ONE" : "GAME_MODE_TIME_GOAL_HUD")
                               : (n == 1 ? "GAME_MODE_TIME_GOAL_ONE" : "GAME_MODE_TIME_GOAL");
      return cs_format(get_string(id), n, t.minutes(), t.seconds());
    }
    case GoalType::SnailKiller: return get_string("GAME_MODE_KILLER_GOAL");
    case GoalType::SnailKing: return get_string("GAME_MODE_KING_GOAL");
  }
  return String();
}

String theme_name(ThemeType theme) {
  switch (theme) {
    case ThemeType::ThemeA: return get_string("THEME_A_NAME");
    case ThemeType::ThemeB: return get_string("THEME_B_NAME");
    case ThemeType::ThemeC: return get_string("THEME_C_NAME");
    case ThemeType::ThemeD: return get_string("THEME_D_NAME");
    default: return String();
  }
}

String format_level_time(TimeSpan ts) { return cs_format("{0:00}:{1:00}", ts.hours() * 60 + ts.minutes(), ts.seconds()); }

String format_level_score(i32 score) { return cs_format("{0} pts", score); }

}  // namespace formater
}  // namespace snails
