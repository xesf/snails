#include "stages/stage_stats.h"

#include "stages/stage.h"

namespace snails {

void StageStats::set(i32& field, i32 v) {
  if (field == v) return;
  field = v;
  if (Stage* s = Stage::current()) s->snails_stage_stats_changed();
}

i32 MedalScoreCriteria::score() const {
  i32 snails = snails_needed * Stage::BONUS_SNAILS_DELIVERED;
  i32 medals = gold_coins_needed * Stage::BONUS_GOLD_COINS + silver_coins_needed * Stage::BONUS_SILVER_COINS +
               bronze_coins_needed * Stage::BONUS_BRONZE_COINS;
  TimeSpan target = owner_ ? owner_->level_stage.target_time : TimeSpan();
  i32 time = (i32)(TimeSpan{target.ticks - time_needed.ticks}.total_seconds() * Stage::BONUS_TIME_TAKEN);
  return snails + medals + time;
}

void MedalScoreCriteria::init_from_record(const Record* r) {
  if (!r) return;
  snails_needed = r->get_int("snailsNeeded", 0);
  gold_coins_needed = r->get_int("goldCoinsNeeded", 0);
  silver_coins_needed = r->get_int("silverCoinsNeeded", 0);
  bronze_coins_needed = r->get_int("bronzeCoinsNeeded", 0);
  time_needed = TimeSpan{r->get_time_ticks("timeNeeded", 0)};
}

}  // namespace snails
