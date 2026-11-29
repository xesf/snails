#pragma once
// SnailsEngine/Player/Achievements.cs: AchievementsType, the ids of achievements.xdf events.
// The Steam release's ids (docs/PLAN.md): 6 is SuccessfullyCompleteFirstLevel, which replaced
// SafelyEscortAllSnailsInOneSpecificStage, so the ids match the Steam app's achievements.

namespace snails {

namespace achievements_type {
enum : int {
  None, Unused1, Unused2, SafelyEscort100Snails, SafelyEscort300Snails,
  SafelyEscort600Snails, SuccessfullyCompleteFirstLevel, Unused7, Save5SnailsKing, Save10SnailsKing,
  Burn20Snails, Unused11, KillEverySnailInOneSpecificStage, Kill20SnailsWithASingleBox, Kill50SnailsWithDynamite,
  Kill50WithASingleDynamite, Unused16, Kill20SnailsInSpikes, Kill20SnailsWithLazer, EmpaleOneSnailWhileFalling,
  HibernateASnail, Unused21, Boost50Snails, Unused23, GetYourFirstBronzeMedal,
  Get50BronzeCoins, Get100BronzeCoins, Unused27, Unused28, Get50SilverCoins,
  Get100SilverCoins, Unused31, Get50GoldCoins, Get100GoldCoins, Get200BronzeCoins,
  Get200SilverCoins, Get200GoldCoins, ClearAllWildNatureStages, UnlockEgyptTheme, ClearAllEgyptStages,
  UnlockGraveyardTheme, ClearAllGraveyardStages, UnlockGoldminesTheme, ClearAllGoldminesStages, GetAllBronzeMedals,
  GetAllSilverMedals, GetAllGoldMedals, PurchaseTheGame, KillSnailsIn11DifferentWays,
};
}

// Achievements.Register(): connects each achievement not yet earned to its check. A check that passes
// marks the achievement earned in the profile, shows the in-game award (unless a platform service shows
// its own) and reports it to the platform service.
void register_achievements();
constexpr int KILL_50_WITH_A_SINGLE_DYNAMITE_QUANTITY = 70, KILL_50_WITH_A_SINGLE_BOX_QUANTITY = 20;

}  // namespace snails
