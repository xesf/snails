#pragma once
// Port of SnailsEngine/Player/PlayerStageStats.cs and PlayerStats.cs.

#include "consts.h"
#include "core/game_time.h"
#include "data/record.h"

namespace snails {

struct LevelStage;

struct PlayerStageStats {
  String stage_id;
  TimeSpan completion_time;
  i32 num_snails_safe = 0, num_gold_coins = 0, num_silver_coins = 0, num_bronze_coins = 0;
  MedalType medal = MedalType::None;
  i32 highscore = 0;
  i32 times_played = 0;
  bool was_played() const { return times_played > 0; }

  void init_from_record(const Record& r);
  void to_record(Record& out) const;  // "Stage"
};

class PlayerStats {
 public:
  Array<PlayerStageStats> stages_stat;
  TimeSpan total_playing_time, total_running_time;
  i32 level = 0;

  // The setters notify the achievements that count them, as the C# properties did.
  i32 total_snails_safe() const { return total_snails_safe_; }
  void set_total_snails_safe(i32 v);
  i32 total_snails_king_safe() const { return total_snails_king_safe_; }
  void set_total_snails_king_safe(i32 v);
  enum Death : u8 { Fire, Spikes, Dynamite, Crate, Water, Acid, Laser, Sacrifice, CrateExplosion, OutOfStage, EvilSnail, DeathCount };
  i32 snails_dead_by(Death d) const { return dead_[d]; }
  void set_snails_dead_by(Death d, i32 v);
  i32 total_snails_dead() const;
  i32 snails_dead_in_different_ways() const;
  i32 total_bronze_coins() const { return bronze_; }
  void set_total_bronze_coins(i32 v);
  i32 total_silver_coins() const { return silver_; }
  void set_total_silver_coins(i32 v);
  i32 total_gold_coins() const { return gold_; }
  void set_total_gold_coins(i32 v);
  i32 total_boosts() const { return boosts_; }
  void set_total_boosts(i32 v);

  void unlock_first_stage(ThemeType theme);
  const LevelStage* unlock_next_stage(const LevelStage* current, bool unlock);
  i32 stages_needed_to_unlock_theme(ThemeType theme, ThemeType theme_to_query) const;
  bool is_theme_unlocked(ThemeType theme) const;
  bool is_stage_unlocked(StrView stage_id) const { return get_stage_stats(stage_id) != nullptr; }
  PlayerStageStats* get_stage_stats(StrView stage_id);
  const PlayerStageStats* get_stage_stats(StrView stage_id) const;
  i32 total_medals_for_theme(MedalType medal, ThemeType theme) const;
  i32 unlocked_stages_for_theme(ThemeType theme) const;
  i32 clear_stages_for_theme(ThemeType theme) const;
  bool is_all_medals_get(MedalType medal) const;

  void init_from_record(const Record& r);
  void to_record(Record& out) const;  // "Statistics"

 private:
  void unlock_stage(StrView stage_id);
  i32 total_snails_safe_ = 0, total_snails_king_safe_ = 0;
  i32 dead_[DeathCount] = {};
  i32 gold_ = 0, silver_ = 0, bronze_ = 0, boosts_ = 0;
};

}  // namespace snails
