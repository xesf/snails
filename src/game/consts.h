#pragma once
// Port of SnailsEngine/Consts.cs, Enums.cs and Screens/ScreenTypes.cs.

#include "core/math.h"
#include "core/str.h"

namespace snails {

using namespace brain;

enum class ThemeType : u8 { ThemeA = 0, ThemeB = 1, ThemeC = 2, ThemeD = 3, None = 5, All = 6 };
enum class MedalType : u8 { None, Bronze, Silver, Gold };
enum class GoalType : u8 { SnailDelivery, SnailKiller, SnailKing, TimeAttack };
namespace language_type {  // [Flags] LanguageType
enum : u32 { English = 0x01, Portuguese = 0x02, German = 0x04, French = 0x08, Spanish = 0x10, Italian = 0x20 };
}

enum class ScreenGroupType : u8 { Intro, MainMenu, InGame, GameCompletion };
enum class ScreenType : u8 {
  None, BrainsLogo, Intro, MainMenu, Gameplay, InGameOptions, Transition, Options, Credits, Overscan,
  ThemeSelection, StageSelection, DebugOptions, Congrats, Recipe, StageCompleted, StageStart, AutoSave, Startup,
  Quit, NewGame, MissionFailed, ThemeUnlocked, XBoxControllerHelp, HowToPlay, Purchase, Awards, PlayerStats,
  Leaderboards, Login, MessageBox, RemoteAPICall, Rate, Count
};
const char* screen_type_name(ScreenType t);
ScreenType parse_screen_type(StrView name);  // Enum.Parse(.., ignoreCase: true); None when unknown

namespace game_cursors {
enum : i32 { Default = 0, Busy = 1, Forbidden = 2, Salt = 3, SaltForbidden = 4, Select = 0, OutOfStock = 5, MapPanCursor = 6 };
}

namespace generic_consts {
constexpr const char* SETTINGS_RESOURCE_NAME = "game-settings";
constexpr i32 VERSION_HI = 0, VERSION_LO = 1;
constexpr Vector2 TILES_SHADOW_DEPTH{12, 8};
constexpr Vector2 BACKGROUND_OBJECT_SHADOW_DEPTH{3, 2};
constexpr Vector2 FOREGROUND_OBJECT_SHADOW_DEPTH{10, 7};
constexpr Vector2 SNAILS_SHADOW_DEPTH{8, 5};
constexpr Vector2 SHADOW_DEPTH{12, 8};
}  // namespace generic_consts

namespace colors {
constexpr Color HudItem_MsgStatusCompleted{50, 240, 30, 255};
constexpr Color HudItem_MsgStatusFailed{255, 80, 0, 255};
constexpr Color HudItem_GoalDescription{50, 240, 30, 255};
constexpr Color ButtonsText{255, 190, 70, 255};
constexpr Color ButtonsFocusText{255, 255, 0, 255};
constexpr Color ThemeSelectionNeeded{103, 153, 255, 255};
constexpr Color ThemeSelectionNeededFromThemes{52, 245, 32, 255};
constexpr Color ThemeStageStats{255, 255, 255, 255};
constexpr Color StageSelectionNumber{255, 162, 0, 255};
constexpr Color StageSelectionNotebookText{255, 80, 0, 255};
constexpr Color StageSelectionNotebookHighScoreText{0, 80, 255, 255};
constexpr Color StageSelectionNotebookStageMode{0, 0, 0, 255};
constexpr Color MenuItem{220, 175, 255, 255};
constexpr Color MenuItemSelected{78, 255, 85, 255};
constexpr Color AutoSaveWarningText{255, 155, 30, 255};
constexpr Color OverscanMessageText{255, 155, 30, 255};
constexpr Color StageCompletedText{255, 255, 0, 255};
constexpr Color StageCompletedCaptions{150, 180, 250, 255};
constexpr Color StageCompletedBonusCaptions{240, 160, 255, 255};
constexpr Color MissionFailedCaptions{255, 150, 0, 255};
constexpr Color InstructionBarBackground{0, 0, 0, 150};
constexpr Color TutorialTopicBackground{0, 50, 0, 255};
constexpr Color TutorialTextColor{0, 0, 0, 255};
constexpr Color TutorialEnphasizeTextColor{255, 0, 0, 255};
constexpr Color IncomingMessageInfo{50, 240, 30, 255};
constexpr Color IncomingMessageError{255, 80, 0, 255};
constexpr Color StageHUDInfoColor{230, 250, 30, 255};
constexpr Color StageHUDTimerLowColor{255, 0, 0, 255};
constexpr Color IngameShadows{0, 0, 0, 180};
constexpr Color MainMenuScrBkColor{60, 185, 230, 255};
constexpr Color OptionsScrBkColor{60, 185, 230, 255};
constexpr Color AutoSaveScrBkColor{110, 230, 42, 255};
constexpr Color OverscanScrBkColor1 = MainMenuScrBkColor;
constexpr Color OverscanScrBkColor2{110, 230, 42, 255};
constexpr Color ThemeSelectionScrBkColor{195, 110, 250, 255};
constexpr Color CreditsScrBkColor{240, 160, 120, 255};
constexpr Color AwardsScrBkColor{60, 185, 230, 255};
constexpr Color BBBrainsLogoScreen{255, 255, 255, 255};
constexpr Color BBOverscanScreen{200, 0, 0, 255};
constexpr Color BBDefaultColor{0, 0, 0, 255};
constexpr Color ControllerHelp{200, 255, 112, 255};
constexpr Color ScrollablePanel{0, 0, 0, 50};
constexpr Color ThemeCaptions[4] = {{160, 235, 80, 255}, {235, 222, 80, 255}, {240, 40, 50, 255}, {160, 160, 160, 255}};
constexpr Color ThemeValues[4] = {{234, 234, 234, 255}, {234, 234, 234, 255}, {234, 234, 234, 255}, {234, 234, 234, 255}};
}  // namespace colors

namespace resource_manager_ids {
constexpr const char* STAGE_THUMBNAILS = "STAGE_THUMBNAILS";
constexpr const char* STAGE_THEME_RESOURCES = "STAGE_THEME_RESOURCES";
constexpr const char* TUTORIAL_RESOURCES = "TUTORIAL";
constexpr const char* PAID_SNAILS_AD = "PAID_SNAILS_AD";
}  // namespace resource_manager_ids

namespace global_cache_keys {
constexpr const char* OVERSCAN_CALLER_SCREEN = "OVERSCAN_CALLER_SCREEN";
constexpr const char* MAIN_SCREEN_STARTUP_MODE = "MAIN_SCREEN_STARTUP_MODE";
constexpr const char* SELECTED_STAGE_INFO = "SELECTED_STAGE_INFO";
constexpr const char* AUTO_SELECT_STAGE = "AUTO_SELECT_STAGE";
constexpr const char* STAGE_START_SHOW_STAGE_INFO = "STAGE_START_SHOW_STAGE_INFO";
constexpr const char* STAGE_START_SHOW_XBOX_HELP = "STAGE_START_SHOW_XBOX_HELP";
constexpr const char* MISSION_FAILED_REASON = "MISSION_FAILED_REASON";
constexpr const char* STAGE_CHANGED_BY_THE_EDITOR = "STAGE_CHANGED_BY_THE_EDITOR";
constexpr const char* NEW_GAME_BACK_SCREEN = "NEW_GAME_BACK_SCREEN";
constexpr const char* THEME_UNLOCK_NEXT_SCREEN = "THEME_UNLOCK_NEXT_SCREEN";
constexpr const char* THEME_UNLOCK_NEXT_SCREEN_GROUP = "THEME_UNLOCK_NEXT_SCREEN_GROUP";
constexpr const char* THEME_UNLOCK_OPEN_TRANSITION = "THEME_UNLOCK_OPEN_TRANSITION";
constexpr const char* THEME_UNLOCK_UNLOCKED_THEME = "THEME_UNLOCK_UNLOCKED_THEME";
constexpr const char* NEXT_STAGE_AVAILABLE = "NEXT_STAGE_AVAILABLE";
constexpr const char* FOOTER_MESSAGE_POSITION = "FOOTER_MESSAGE_POSITION";
constexpr const char* OPTIONS_STARTUP_MODE = "OPTIONS_STARTUP_MODE";
constexpr const char* OPTIONS_LAST_SELECTED_ITEM = "OPTIONS_LAST_SELECTED_ITEM";
constexpr const char* CREDITS_SCREEN_CALLER = "CREDITS_SCREEN_CALLER";
constexpr const char* GAMEPLAY_RECORDER_LOAD_SOLUTION = "GAMEPLAY_RECORDER_LOAD_SOLUTION";
constexpr const char* GAMEPLAY_RECORDER_SAVE_SOLUTION = "GAMEPLAY_RECORDER_SAVE_SOLUTION";
constexpr const char* INTRO_PICTURE_STATE = "INTRO_PICTURE_STATE";
constexpr const char* TUTORIAL_TOPIC = "TUTORIAL_TOPIC";
constexpr const char* TUTORIAL_TOPIC_LIST = "TUTORIAL_TOPIC_LIST";
constexpr const char* CURRENT_SCREEN = "CURRENT_SCREEN";
constexpr const char* SHOW_TIP_ON_LOADING = "SHOW_TIP_ON_LOADING";
constexpr const char* MESSAGE_BOX_MESSAGE = "MESSAGE_BOX_MESSAGE";
constexpr const char* STAGE_START_SCREEN_CALLER = "STAGE_START_SCREEN_CALLER";
constexpr const char* RPC_PARAM = "RPC_PARAM";
constexpr const char* RPC_METHOD = "RPC_METHOD";
constexpr const char* SNAILS_PAID_AD_SEEN_ON_LOADING = "SNAILS_PAID_AD_SEEN_ON_LOADING";
}  // namespace global_cache_keys

namespace audio_tags {
constexpr const char* THEME_UNLOCKED = "sfx/theme-unlocked";
constexpr i32 MUSIC_FADE_MSECONDS = 500;
constexpr const char* MENU_CLOSED = "sfx/menu-closed";
constexpr const char* MENU_SHOWN = "sfx/menu-shown";
constexpr const char* MENU_ITEM_SELECTED = "sfx/menu-item-selected";
constexpr const char* MENU_ITEM_FOCUS = "sfx/menu-item-focus";
constexpr const char* BUTTON_SELECTED = "sfx/menu-item-selected";
constexpr const char* BUTTON_FOCUS = "sfx/menu-item-focus";
constexpr const char* BUTTON_SHOWN = "sfx/menu-item-shown";
constexpr const char* CREDIT_YEAH = "sfx/gold-medal";
constexpr const char* SLIDER_VALUE_CHANGED = "sfx/slider-move";
constexpr const char* STAGE_PANEL_HIDDEN = "sfx/menu-closed";
constexpr const char* BOARD_HIDDEN = "sfx/menu-closed";
constexpr const char* BOARD_SHOWN = "sfx/menu-item-shown";
constexpr const char* BOX_DROP = "sfx/objects/box-drop";
constexpr const char* SALT_DROP = "sfx/objects/salt";
constexpr const char* SALT_DISSOLVING = "sfx/objects/salt-dissolving";
constexpr const char* POINT_INCREMENT = "sfx/point-increment";
constexpr const char* CAPTION_SHOW = "sfx/caption-show";
constexpr const char* TIME_UP = "sfx/time-up";
constexpr const char* TIMER_TICK = "sfx/timer-tick";
constexpr const char* CRATE_TIMER_TICK = "sfx/objects/crate-timer-tick";
constexpr const char* FUSE = "sfx/objects/fuse";
constexpr const char* DYNAMITE_BEEP = "sfx/objects/dynamite-beep";
constexpr const char* TEXT_BLINK = "sfx/text-blink";
constexpr const char* TOGGLE_ALL_STAGES_UNLOCKED = "sfx/dynamite_beep";
constexpr const char* TOOL_INVALID = "sfx/tool_invalid";
constexpr const char* LEAFS_OPEN_TRANSITION = "sfx/leafs-open";
constexpr const char* LEAFS_CLOSE_TRANSITION = "sfx/leafs-close";
constexpr const char* FIRE = "sfx/objects/fire";
constexpr const char* MEDAL = "sfx/medal-hitting-board";
constexpr const char* FAIL_STAMP = "sfx/fail-stamp";
constexpr const char* OBJECT_KILLED_FIRE = "sfx/objects/object_burn";
constexpr const char* SNAIL_KILLED_FIRE = "sfx/objects/snail_burn";
constexpr const char* SNAIL_DEATH_1 = "sfx/objects/snail_death_1";
constexpr const char* SNAIL_DEATH_2 = "sfx/objects/snail_death_2";
constexpr const char* SNAIL_DEATH_3 = "sfx/objects/snail_death_3";
constexpr const char* SNAIL_DEATH_4 = "sfx/objects/snail_death_4";
constexpr const char* SNAIL_DRAG = "sfx/objects/snail-drag";
constexpr const char* SNAIL_ENTERING_EXIT = "sfx/objects/snail_entering";
constexpr const char* EYE_BLINK_SAMPLE = "sfx/objects/snails_eye_blink_echo";
constexpr const char* SNAIL_BREATH_UNDERWATER = "sfx/objects/snail-breath-underwater";
constexpr const char* SNAIL_ENTERING_STAGE = "sfx/objects/snail-entering-stage";
constexpr const char* TRAMPOLINE_JUMP = "sfx/objects/trampoline";
constexpr const char* SPIKES = "sfx/objects/spikes";
constexpr const char* SPIKES_HIT_SNAIL = "sfx/objects/spikes-hit-snail";
constexpr const char* SPIKES_CLOSING = "sfx/objects/spikes-closing";
constexpr const char* ROCKET = "sfx/objects/rocket";
constexpr const char* ROCKET_UNDERWATER = "sfx/objects/rocket-underwater";
constexpr const char* APPLE_BITE = "sfx/objects/apple_bite";
constexpr const char* C4_BEEP = "sfx/objects/C4-beep";
constexpr const char* SWITCH_LEVER_MOVING = "sfx/objects/switch-lever-moving";
constexpr const char* SWITCH_LEVER_ACTIVATING = "sfx/objects/switch-lever-activating";
constexpr const char* TOOL_FOUND = "sfx/objects/tool_found";
constexpr const char* COIN_FOUND = "sfx/objects/coin_found";
constexpr const char* TOOL_SELECTION = "sfx/tool_selection";
constexpr const char* GOLD_MEDAL = "sfx/gold-medal";
constexpr const char* STAGE_COMPLETE_TICTIC = "sfx/stage-completed-tic-tic";
constexpr const char* INCOMMING_START = "sfx/incomming_start";
constexpr const char* INCOMMING_END = "sfx/incomming_end";
constexpr const char* MISSION_FAILED = "sfx/mission_failed";
constexpr const char* MISSION_FAILED_TIME_ATTACK = "sfx/mission_failed";
constexpr const char* MAIN_MENU_THEME = "musics/snail-menu-theme";
constexpr const char* FADE_BOX_IN = "sfx/objects/fade-box-in";
constexpr const char* FADE_BOX_OUT = "sfx/objects/fade-box-out";
constexpr const char* LASER = "sfx/objects/laser-beam";
constexpr const char* LASER_POWER_UP = "sfx/objects/laser-beam-power-up";
constexpr const char* ROTAION_CONTROLLER_TICK = "sfx/objects/rotation-controller-tick";
constexpr const char* ELECTRICITY = "sfx/objects/laser-switch-electricity";
constexpr const char* SWITCH = "sfx/objects/switch";
constexpr const char* SNAILS_SWITCH_SOUP = "sfx/objects/snail-switch-soup";
constexpr const char* SNAILS_SWITCH_PROCESSING = "sfx/objects/snail-switch-processing";
constexpr const char* SNAILS_SWITCH_SUCK = "sfx/objects/snail-switch-suck";
constexpr const char* SNAIL_THROW = "sfx/objects/snail-throw";
constexpr const char* BUBBLE_POP = "sfx/objects/bubble-pop";
constexpr const char* BUBBLE_POP_2 = "sfx/objects/bubble-pop-2";
constexpr const char* BUBBLE_POP_3 = "sfx/objects/bubble-pop-3";
constexpr const char* WATER_SPLASH = "sfx/objects/water-splash";
constexpr const char* UNDERWATER_BUBBLES = "sfx/objects/underwater-bubbles";
constexpr const char* EXPLOSION_1 = "sfx/objects/explosion-1";
constexpr const char* EXPLOSION_2 = "sfx/objects/explosion-2";
constexpr const char* EXPLOSION_3 = "sfx/objects/explosion-3";
constexpr const char* EXPLOSION_UNDERWATER = "sfx/objects/explosion_underwater";
constexpr const char* WATER_PUMP_ENGINE = "sfx/objects/water-pump";
constexpr const char* WATER_TAP = "sfx/objects/water-tap";
constexpr const char* WATER = "sfx/objects/water";
constexpr const char* STAGE_COMPLETED = "sfx/stage-completed";
constexpr const char* TILE_IMPACT_UNDERWATER = "sfx/objects/underwater-inpact";
// SNAIL_ENTRANCE, TILE_IMPACT, BREAKBLE_TILE_IMPACT: "sfx/<theme>/..." of the current stage (with the stages).
}  // namespace audio_tags

namespace tutorial_tags {
constexpr i32 SNAIL_DELIVERY_MODE = 101;
constexpr i32 EXTERMINATOR_MODE = 107;
constexpr i32 TIME_ATACK_MODE = 106;
constexpr i32 SNAIL_KING_MODE = 108;
constexpr i32 THE_CRATE_OBJECT = 102;
constexpr i32 CRATE_INVALID = 116;
constexpr i32 MISSION_COMPLETED_MORE_POINTS = 103;
constexpr i32 THE_COPPER_OBJECT = 109;
constexpr i32 ABOUT_COINS = 110;
constexpr i32 SALT_TOOL = 111;
constexpr i32 TIME_WARP = 112;
}  // namespace tutorial_tags

namespace font_resources {
constexpr const char* MAIN_FONT_SMALL = "fonts/main-font-small";
constexpr const char* MAIN_FONT_MEDIUM = "fonts/main-font-medium";
constexpr const char* MAIN_FONT_BIG = "fonts/main-font-big";
constexpr const char* TUTORIAL = "fonts/notebook";
}  // namespace font_resources

namespace sprite_resources {
constexpr const char* END_MISSION_BUTTON = "spriteset/StageHUD/ToolIcon";
constexpr const char* END_MISSION_SELECTED_BUTTON = "spriteset/StageHUD/ToolIcon";
constexpr const char* RESTART_BUTTON = "spriteset/StageHUD/ToolIcon";
constexpr const char* RESTART_SELECTED_BUTTON = "spriteset/StageHUD/ToolIcon";
constexpr const char* TOOLS_SHORTCUT_KEYS = "spriteset/StageHUD/ShortcutKeys";
constexpr const char* TOOL_INVALID_FEEDBACK = "spriteset/StageHUD/ToolInvalid";
constexpr const char* PLAYER_CURSOR_DEFAULT = "spriteset/player-cursor/DefaultCursor";
constexpr const char* PLAYER_CURSOR_BUSY = "spriteset/player-cursor/BusyCursor";
constexpr const char* PLAYER_CURSOR_FORBIDDEN = "spriteset/player-cursor/ForbiddenCursor";
constexpr const char* PLAYER_CURSOR_SALT = "spriteset/player-cursor/SaltCursor";
constexpr const char* PLAYER_CURSOR_SALT_FORBIDDEN = "spriteset/player-cursor/SaltCursorForbidden";
constexpr const char* PLAYER_CURSOR_OUTOFSTOCK = "spriteset/player-cursor/OutOfStockCursor";
constexpr const char* PLAYER_CURSOR_CAM_PAN = "spriteset/player-cursor/PanCursor";
constexpr const char* PLAYER_CURSOR_DROP = "spriteset/player-cursor/DropCursor";
constexpr const char* PLAYER_CURSOR_END_MISSION = "spriteset/player-cursor/EndMissionCursor";
constexpr const char* PLAYER_CURSOR_RESTART_MISSION = "spriteset/player-cursor/RestartCursor";
constexpr const char* FIRE_DEATH_ANIMATION = "spriteset/stage-objects/FireDeath";
}  // namespace sprite_resources

}  // namespace snails
