#include "game_services.h"

namespace brain {

Services& services() {
  static Services s;
  return s;
}

}  // namespace brain
