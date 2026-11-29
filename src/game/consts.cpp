#include "consts.h"

namespace snails {

static const char* const SCREEN_TYPE_NAMES[] = {
    "None", "BrainsLogo", "Intro", "MainMenu", "Gameplay", "InGameOptions", "Transition", "Options", "Credits",
    "Overscan", "ThemeSelection", "StageSelection", "DebugOptions", "Congrats", "Recipe", "StageCompleted",
    "StageStart", "AutoSave", "Startup", "Quit", "NewGame", "MissionFailed", "ThemeUnlocked", "XBoxControllerHelp",
    "HowToPlay", "Purchase", "Awards", "PlayerStats", "Leaderboards", "Login", "MessageBox", "RemoteAPICall", "Rate"};
static_assert(sizeof(SCREEN_TYPE_NAMES) / sizeof(SCREEN_TYPE_NAMES[0]) == (u32)ScreenType::Count, "names");

const char* screen_type_name(ScreenType t) { return t < ScreenType::Count ? SCREEN_TYPE_NAMES[(u32)t] : "None"; }

ScreenType parse_screen_type(StrView name) {
  for (u32 i = 0; i < (u32)ScreenType::Count; ++i) {
    StrView n(SCREEN_TYPE_NAMES[i]);
    if (n.len != name.len) continue;
    bool eq = true;
    for (u32 k = 0; k < n.len && eq; ++k) {
      char a = n[k], b = name[k];
      if (a >= 'A' && a <= 'Z') a = (char)(a + 32);
      if (b >= 'A' && b <= 'Z') b = (char)(b + 32);
      eq = a == b;
    }
    if (eq) return (ScreenType)i;
  }
  return ScreenType::None;
}

}  // namespace snails
