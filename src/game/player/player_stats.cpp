#include "player/player_stats.h"

#include "game_services.h"
#include "player/achievements.h"
#include "player/achievements_type.h"
#include "stages/levels.h"

namespace snails {

static void notify(i32 type) {
  if (AchievementsManager* am = services().achievements) am->notify(type);
}

// --- PlayerStageStats --------------------------------------------------------------------------------

void PlayerStageStats::init_from_record(const Record& r) {
  stage_id = r.get_string("stageId");
  completion_time = TimeSpan{r.get_long("completionTime", 0)};
  num_snails_safe = r.get_int("numSnailsSafe", 0);
  num_gold_coins = r.get_int("numGoldCoins", 0);
  num_silver_coins = r.get_int("numSilverCoins", 0);
  num_bronze_coins = r.get_int("numBronzeCoins", 0);
  medal = (MedalType)r.get_int("medal", (i32)MedalType::None);
  highscore = r.get_int("highscore", 0);
  times_played = r.get_int("timesPlayed", 0);
}

void PlayerStageStats::to_record(Record& out) const {
  out.name = "Stage";
  out.add("stageId", FieldValue::str(stage_id));
  out.add("completionTime", FieldValue::int64(completion_time.ticks));
  out.add("numSnailsSafe", FieldValue::int32(num_snails_safe));
  out.add("numGoldCoins", FieldValue::int32(num_gold_coins));
  out.add("numSilverCoins", FieldValue::int32(num_silver_coins));
  out.add("numBronzeCoins", FieldValue::int32(num_bronze_coins));
  out.add("medal", FieldValue::int32((i32)medal));
  out.add("highscore", FieldValue::int32(highscore));
  out.add("timesPlayed", FieldValue::int32(times_played));
}

// --- PlayerStats -------------------------------------------------------------------------------------

using namespace achievements_type;

void PlayerStats::set_total_snails_safe(i32 v) {
  total_snails_safe_ = v;
  notify(SafelyEscort100Snails);
  notify(SafelyEscort300Snails);
  notify(SafelyEscort600Snails);
}

void PlayerStats::set_total_snails_king_safe(i32 v) {
  total_snails_king_safe_ = v;
  notify(Save5SnailsKing);
  notify(Save10SnailsKing);
}

void PlayerStats::set_snails_dead_by(Death d, i32 v) {
  dead_[d] = v;
  switch (d) {
    case Fire: notify(Burn20Snails); break;
    case Spikes: notify(Kill20SnailsInSpikes); break;
    case Dynamite: notify(Kill50SnailsWithDynamite); break;
    case Laser: notify(Kill20SnailsWithLazer); break;
    default: break;
  }
  notify(KillSnailsIn11DifferentWays);
}

i32 PlayerStats::total_snails_dead() const {
  i32 n = 0;
  for (i32 v : dead_) n += v;
  return n;
}

i32 PlayerStats::snails_dead_in_different_ways() const {
  i32 n = 0;
  for (i32 v : dead_)
    if (v > 0) n++;
  return n;
}

void PlayerStats::set_total_bronze_coins(i32 v) {
  bronze_ = v;
  notify(Get50BronzeCoins);
  notify(Get100BronzeCoins);
  notify(Get200BronzeCoins);
}

void PlayerStats::set_total_silver_coins(i32 v) {
  silver_ = v;
  notify(Get50SilverCoins);
  notify(Get100SilverCoins);
  notify(Get200SilverCoins);
}

void PlayerStats::set_total_gold_coins(i32 v) {
  gold_ = v;
  notify(Get50GoldCoins);
  notify(Get100GoldCoins);
  notify(Get200GoldCoins);
}

void PlayerStats::set_total_boosts(i32 v) {
  boosts_ = v;
  notify(Boost50Snails);
}

void PlayerStats::unlock_first_stage(ThemeType theme) {
  Levels* levels = Levels::load();
  const LevelStage* s = levels ? levels->first_level_stage_from_theme(theme) : nullptr;
  if (s) unlock_stage(s->stage_id);
}

void PlayerStats::unlock_stage(StrView stage_id) {
  if (is_stage_unlocked(stage_id)) return;
  PlayerStageStats s;
  s.stage_id = stage_id;
  stages_stat.push(s);
}

const LevelStage* PlayerStats::unlock_next_stage(const LevelStage* current, bool unlock) {
  Levels* levels = Levels::current();
  const LevelStage* next = levels ? levels->next_stage(current) : nullptr;
  if (!next) return nullptr;
  if (unlock) unlock_stage(next->stage_id);
  // The demo and beta skip to the theme's last stage only in !RETAIL builds.
  return next;
}

i32 PlayerStats::stages_needed_to_unlock_theme(ThemeType theme, ThemeType theme_to_query) const {
  i32 n = Levels::unlocked_stages_needed(theme, theme_to_query) - unlocked_stages_for_theme(theme_to_query);
  return n < 0 ? 0 : n;
}

bool PlayerStats::is_theme_unlocked(ThemeType theme) const {
  return stages_needed_to_unlock_theme(theme, ThemeType::ThemeA) <= 0 &&
         stages_needed_to_unlock_theme(theme, ThemeType::ThemeB) <= 0 &&
         stages_needed_to_unlock_theme(theme, ThemeType::ThemeC) <= 0;
}

PlayerStageStats* PlayerStats::get_stage_stats(StrView stage_id) {
  for (PlayerStageStats& s : stages_stat)
    if (s.stage_id == stage_id) return &s;
  return nullptr;
}

const PlayerStageStats* PlayerStats::get_stage_stats(StrView stage_id) const {
  for (const PlayerStageStats& s : stages_stat)
    if (s.stage_id == stage_id) return &s;
  return nullptr;
}

static const LevelStage* level_stage(StrView id) {
  Levels* l = Levels::current();
  return l ? l->get_level_stage(id) : nullptr;
}

i32 PlayerStats::total_medals_for_theme(MedalType medal, ThemeType theme) const {
  i32 n = 0;
  for (const PlayerStageStats& s : stages_stat) {
    const LevelStage* ls = level_stage(s.stage_id);
    if (ls && ls->theme_id == theme && s.medal == medal) n++;
  }
  return n;
}

i32 PlayerStats::unlocked_stages_for_theme(ThemeType theme) const {
  i32 n = 0;
  for (const PlayerStageStats& s : stages_stat) {
    const LevelStage* ls = level_stage(s.stage_id);
    if (ls && ls->theme_id == theme) n++;
  }
  return n;
}

i32 PlayerStats::clear_stages_for_theme(ThemeType theme) const {
  i32 n = 0;
  for (const PlayerStageStats& s : stages_stat) {
    if (!s.was_played()) continue;
    const LevelStage* ls = level_stage(s.stage_id);
    if (ls && ls->theme_id == theme) n++;
  }
  return n;
}

bool PlayerStats::is_all_medals_get(MedalType medal) const {
  i32 n = 0;
  for (const PlayerStageStats& s : stages_stat) {
    n++;
    if ((i32)s.medal < (i32)medal) return false;
  }
  return n == Levels::TOTAL_NUM_STAGES;
}

static const char* const DEATH_FIELDS[PlayerStats::DeathCount] = {
    "totalSnailsDeadByFire",  "totalSnailsDeadBySpikes",    "totalSnailsDeadByDynamite",      "totalSnailsDeadByCrate",
    "totalSnailsDeadByWater", "totalSnailsDeadByAcid",      "totalSnailsDeadByLaser",         "totalSnailsDeadBySacrifice",
    "totalSnailsDeadByCrateExplosion", "totalSnailsDeadByOutOfStage", "totalSnailsDeadByEvilSnail"};

void PlayerStats::init_from_record(const Record& r) {
  total_playing_time = TimeSpan{r.get_long("totalPlayingTime", 0)};
  total_running_time = TimeSpan{r.get_long("totalRunningTime", 0)};
  total_snails_safe_ = r.get_int("totalSnailsSafe", 0);
  total_snails_king_safe_ = r.get_int("totalSnailsKingSafe", 0);
  for (i32 d = 0; d < DeathCount; ++d) dead_[d] = r.get_int(DEATH_FIELDS[d], 0);
  gold_ = r.get_int("totalGoldCoins", 0);
  silver_ = r.get_int("totalSilverCoins", 0);
  bronze_ = r.get_int("totalBronzeCoins", 0);
  boosts_ = r.get_int("totalBoots", 0);
  if (const Record* stages = r.child("Stages")) {
    Array<const Record*> list;
    stages->select("Stage", list);
    stages_stat.clear();
    for (const Record* sr : list) {
      PlayerStageStats s;
      s.init_from_record(*sr);
      stages_stat.push(s);
    }
  }
}

void PlayerStats::to_record(Record& out) const {
  out.name = "Statistics";
  out.add("totalPlayingTime", FieldValue::int64(total_playing_time.ticks));
  out.add("totalRunningTime", FieldValue::int64(total_running_time.ticks));
  out.add("totalSnailsSafe", FieldValue::int32(total_snails_safe_));
  out.add("totalSnailsKingSafe", FieldValue::int32(total_snails_king_safe_));
  // The original's field order: Fire, Spikes, Dynamite, Crate, Water, Laser, Sacrifice, CrateExplosion,
  // Acid, OutOfStage, EvilSnail.
  static const Death order[] = {Fire, Spikes, Dynamite, Crate, Water, Laser, Sacrifice, CrateExplosion, Acid, OutOfStage, EvilSnail};
  for (Death d : order) out.add(DEATH_FIELDS[d], FieldValue::int32(dead_[d]));
  out.add("totalGoldCoins", FieldValue::int32(gold_));
  out.add("totalSilverCoins", FieldValue::int32(silver_));
  out.add("totalBronzeCoins", FieldValue::int32(bronze_));
  out.add("totalBoots", FieldValue::int32(boosts_));
  Record& stages = out.add_child("Stages");
  for (const PlayerStageStats& s : stages_stat) s.to_record(stages.add_child("Stage"));
}

}  // namespace snails
