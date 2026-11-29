#pragma once
// Port of SnailsEngine/Formater.cs.

#include "stages/levels.h"

namespace snails {

namespace formater {
String format_mode_name(GoalType goal);
String format_goal_description(const LevelStage& s, bool for_hud = false);
String format_goal_description(GoalType goal, i32 snails_to_deliver, TimeSpan target_time, bool for_hud);
String theme_name(ThemeType theme);
String format_level_time(TimeSpan ts);
String format_level_score(i32 score);
}  // namespace formater

}  // namespace snails
