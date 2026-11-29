#include "player/achievements_type.h"

#include "configuration/game_settings.h"
#include "game_services.h"
#include "player/gamer_services.h"
#include "player/achievements.h"
#include "snails_game.h"

namespace snails {

namespace a = achievements_type;

static PlayerProfile* profile() {
  SnailsGame* g = SnailsGame::instance();
  return g ? g->profiles().current_profile() : nullptr;
}

static void achievement_earned(i32 type) {
  PlayerProfile* p = profile();
  if (!p) return;
  p->mark_achievement_earned(type);
  if (SnailsGame* g = SnailsGame::instance()) g->profiles().save();
  GamerServices* gs = services().gamer_services;
  if (gs) gs->achievement_earned(type);
  AchievementsManager* am = services().achievements;
  BrainAchievement* ach = am ? am->achievement(type) : nullptr;
  if (!ach || (!settings().with_app_store && ach->show_on_app_store)) return;
  if (!gs || !gs->shows_achievement_overlay()) am->queue_achievement(type);
}

// The checks with a target: the current value (for the awards screen's progress), earned at the quantity.
template <i32 Type>
static i32 counted(i32 value) {
  AchievementsManager* am = services().achievements;
  BrainAchievement* ach = am ? am->achievement(Type) : nullptr;
  if (ach && value >= ach->quantity) achievement_earned(Type);
  return value;
}
template <i32 Type>
static i32 once() {
  achievement_earned(Type);
  return -1;
}

static PlayerStats& stats() { return profile()->player_stats; }
static i32 snails_safe() { return stats().total_snails_safe(); }
static i32 kings_safe() { return stats().total_snails_king_safe(); }
static i32 bronze() { return stats().total_bronze_coins(); }
static i32 silver() { return stats().total_silver_coins(); }
static i32 gold() { return stats().total_gold_coins(); }

static i32 on_escort_100() { return counted<a::SafelyEscort100Snails>(snails_safe()); }
static i32 on_escort_300() { return counted<a::SafelyEscort300Snails>(snails_safe()); }
static i32 on_escort_600() { return counted<a::SafelyEscort600Snails>(snails_safe()); }
static i32 on_save_5_kings() { return counted<a::Save5SnailsKing>(kings_safe()); }
static i32 on_save_10_kings() { return counted<a::Save10SnailsKing>(kings_safe()); }
static i32 on_burn_20() { return counted<a::Burn20Snails>(stats().snails_dead_by(PlayerStats::Fire)); }
static i32 on_dynamite_50() { return counted<a::Kill50SnailsWithDynamite>(stats().snails_dead_by(PlayerStats::Dynamite)); }
static i32 on_spikes_20() { return counted<a::Kill20SnailsInSpikes>(stats().snails_dead_by(PlayerStats::Spikes)); }
static i32 on_laser_20() { return counted<a::Kill20SnailsWithLazer>(stats().snails_dead_by(PlayerStats::Laser)); }
static i32 on_boost_50() { return counted<a::Boost50Snails>(stats().total_boosts()); }
static i32 on_bronze_50() { return counted<a::Get50BronzeCoins>(bronze()); }
static i32 on_bronze_100() { return counted<a::Get100BronzeCoins>(bronze()); }
static i32 on_bronze_200() { return counted<a::Get200BronzeCoins>(bronze()); }
static i32 on_silver_50() { return counted<a::Get50SilverCoins>(silver()); }
static i32 on_silver_100() { return counted<a::Get100SilverCoins>(silver()); }
static i32 on_silver_200() { return counted<a::Get200SilverCoins>(silver()); }
static i32 on_gold_50() { return counted<a::Get50GoldCoins>(gold()); }
static i32 on_gold_100() { return counted<a::Get100GoldCoins>(gold()); }
static i32 on_gold_200() { return counted<a::Get200GoldCoins>(gold()); }
static i32 on_different_ways() { return counted<a::KillSnailsIn11DifferentWays>(stats().snails_dead_in_different_ways()); }

static void reg(i32 type, i32 (*fn)()) {
  PlayerProfile* p = profile();
  AchievementsManager* am = services().achievements;
  if (p && am && !p->is_achievement_earned(type)) am->register_callback(type, AchievementsManager::Callback::from(fn));
}

void register_achievements() {
  reg(a::SuccessfullyCompleteFirstLevel, &once<a::SuccessfullyCompleteFirstLevel>);
  reg(a::SafelyEscort100Snails, &on_escort_100);
  reg(a::SafelyEscort300Snails, &on_escort_300);
  reg(a::SafelyEscort600Snails, &on_escort_600);
  reg(a::Save5SnailsKing, &on_save_5_kings);
  reg(a::Save10SnailsKing, &on_save_10_kings);
  reg(a::Burn20Snails, &on_burn_20);
  reg(a::Kill20SnailsWithASingleBox, &once<a::Kill20SnailsWithASingleBox>);
  reg(a::Kill50SnailsWithDynamite, &on_dynamite_50);
  reg(a::Kill50WithASingleDynamite, &once<a::Kill50WithASingleDynamite>);
  reg(a::Kill20SnailsInSpikes, &on_spikes_20);
  reg(a::Kill20SnailsWithLazer, &on_laser_20);
  reg(a::EmpaleOneSnailWhileFalling, &once<a::EmpaleOneSnailWhileFalling>);
  reg(a::HibernateASnail, &once<a::HibernateASnail>);
  reg(a::Boost50Snails, &on_boost_50);
  reg(a::Get50BronzeCoins, &on_bronze_50);
  reg(a::Get100BronzeCoins, &on_bronze_100);
  reg(a::Get50SilverCoins, &on_silver_50);
  reg(a::Get100SilverCoins, &on_silver_100);
  reg(a::Get50GoldCoins, &on_gold_50);
  reg(a::Get100GoldCoins, &on_gold_100);
  reg(a::Get200BronzeCoins, &on_bronze_200);
  reg(a::Get200SilverCoins, &on_silver_200);
  reg(a::Get200GoldCoins, &on_gold_200);
  reg(a::ClearAllWildNatureStages, &once<a::ClearAllWildNatureStages>);
  reg(a::UnlockEgyptTheme, &once<a::UnlockEgyptTheme>);
  reg(a::ClearAllEgyptStages, &once<a::ClearAllEgyptStages>);
  reg(a::UnlockGraveyardTheme, &once<a::UnlockGraveyardTheme>);
  reg(a::ClearAllGraveyardStages, &once<a::ClearAllGraveyardStages>);
  reg(a::UnlockGoldminesTheme, &once<a::UnlockGoldminesTheme>);
  reg(a::ClearAllGoldminesStages, &once<a::ClearAllGoldminesStages>);
  reg(a::GetAllBronzeMedals, &once<a::GetAllBronzeMedals>);
  reg(a::GetAllSilverMedals, &once<a::GetAllSilverMedals>);
  reg(a::GetAllGoldMedals, &once<a::GetAllGoldMedals>);
  reg(a::KillSnailsIn11DifferentWays, &on_different_ways);
}

}  // namespace snails
