#pragma once
// SnailsEngine/Player/Achievements.cs: AchievementsType, the ids of achievements.xdf events.

namespace snails {

namespace achievements_type {
enum : int {
  None, Unused1, Unused2, SafelyEscort100Snails, SafelyEscort300Snails,
  SafelyEscort600Snails, SafelyEscortAllSnailsInOneSpecificStage, Unused7, Save5SnailsKing, Save10SnailsKing,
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

// Achievements.Register(): connects each achievement to its check. Most checks read the current stage,
// so they arrive with the gameplay port; until then nothing is registered.
void register_achievements();

}  // namespace snails
