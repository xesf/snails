#pragma once
// Port of SnailsEngine/Stages/StageStats.cs and MedalScoreCriteria.cs.

#include "consts.h"
#include "core/game_time.h"
#include "data/record.h"

namespace snails {

using namespace brain;

class Stage;

class StageStats {
 public:
  String stage_id;
  TimeSpan timer, time_taken;
  i32 num_gold_coins = 0, num_silver_coins = 0, num_bronze_coins = 0;
  bool snail_king_delivered = false, snail_king_dead = false;
  i32 snails_delivered_points_won = 0, time_points_won = 0, coin_points_won = 0, total_score = 0;
  MedalType medal_won = MedalType::None;

  // The setters tell the stage (SnailsStageStatsChanged) when the value changes.
  i32 num_snails_to_release() const { return to_release_; }
  void set_num_snails_to_release(i32 v) { set(to_release_, v); }
  i32 num_snails_safe() const { return safe_; }
  void set_num_snails_safe(i32 v) { set(safe_, v); }
  i32 num_snails_released() const { return released_; }
  void set_num_snails_released(i32 v) { set(released_, v); }
  i32 num_snails_disposed() const { return disposed_; }
  void set_num_snails_disposed(i32 v) { set(disposed_, v); }
  i32 num_snails_dead() const { return disposed_ - safe_; }
  i32 num_snails_to_save() const { return to_save_; }
  void set_num_snails_to_save(i32 v) { set(to_save_, v); }
  i32 num_snails_active() const { return active_; }
  void set_num_snails_active(i32 v) { set(active_, v); }
  i32 total_snails() const { return active_ + to_release_; }

 private:
  void set(i32& field, i32 v);
  i32 to_release_ = 0, safe_ = 0, released_ = 0, disposed_ = 0, to_save_ = 0, active_ = 0;
};

class MedalScoreCriteria {
 public:
  i32 snails_needed = 0, gold_coins_needed = 0, silver_coins_needed = 0, bronze_coins_needed = 0;
  TimeSpan time_needed;

  explicit MedalScoreCriteria(Stage* owner = nullptr) : owner_(owner) {}
  i32 score() const;
  void init_from_record(const Record* r);

 private:
  Stage* owner_;
};

}  // namespace snails
