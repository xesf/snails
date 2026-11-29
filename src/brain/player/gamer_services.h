#pragma once
// IGamerServicesProvider (SnailsSteam/BrainEngine/GamerServices): an optional platform service (Steam,
// later others) that receives achievements and stats. Without one the game keeps them in the profile only.

#include "core/str.h"

namespace brain {

class GamerServices {
 public:
  virtual ~GamerServices() = default;
  virtual bool active() const = 0;
  virtual void update() {}
  // True when the platform shows its own notification, so the game skips its award balloon.
  virtual bool shows_achievement_overlay() const { return false; }
  virtual void achievement_earned(i32 event_type) = 0;
  virtual void update_stat(StrView stat_id, i32 value) = 0;
  virtual i32 stat(StrView stat_id) const = 0;
  virtual void commit_stats() = 0;
};

}  // namespace brain
