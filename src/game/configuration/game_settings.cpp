#include "configuration/game_settings.h"

#include "core/log.h"

namespace snails {

static bool ieq(StrView a, StrView b) {
  if (a.len != b.len) return false;
  for (u32 i = 0; i < a.len; ++i) {
    char x = a[i], y = b[i];
    if (x >= 'A' && x <= 'Z') x = (char)(x + 32);
    if (y >= 'A' && y <= 'Z') y = (char)(y + 32);
    if (x != y) return false;
  }
  return true;
}

static StrView trim(StrView s) {
  while (s.len && (s[0] == ' ' || s[0] == '\t')) s = s.sub(1);
  while (s.len && (s[s.len - 1] == ' ' || s[s.len - 1] == '\t')) s = s.sub(0, s.len - 1);
  return s;
}

ThemeType parse_theme_type(StrView name, ThemeType def) {
  static const struct { const char* n; ThemeType t; } k[] = {{"ThemeA", ThemeType::ThemeA}, {"ThemeB", ThemeType::ThemeB},
                                                             {"ThemeC", ThemeType::ThemeC}, {"ThemeD", ThemeType::ThemeD},
                                                             {"None", ThemeType::None},     {"All", ThemeType::All}};
  for (const auto& e : k)
    if (ieq(trim(name), e.n)) return e.t;
  BRAIN_LOG_ERROR("invalid ThemeType '%.*s'", (int)name.len, name.ptr);
  return def;
}

u32 parse_language_types(StrView names) {
  static const struct { const char* n; u32 f; } k[] = {
      {"English", language_type::English}, {"Portuguese", language_type::Portuguese}, {"German", language_type::German},
      {"French", language_type::French},   {"Spanish", language_type::Spanish},       {"Italian", language_type::Italian}};
  u32 flags = 0, start = 0;
  for (u32 i = 0; i <= names.len; ++i) {
    if (i < names.len && names[i] != ',') continue;
    StrView part = trim(names.sub(start, i - start));
    start = i + 1;
    bool found = false;
    for (const auto& e : k)
      if (ieq(part, e.n)) {
        flags |= e.f;
        found = true;
      }
    if (!found && part.len) BRAIN_LOG_ERROR("invalid LanguageType '%.*s'", (int)part.len, part.ptr);
  }
  return flags;
}

void GameSettings::initialize() {
  BrainSettings::initialize();
  const char* G = "Game";
  const char* D = "Debug";
  pause_in_tutorial = get_bool(G, "PauseInTutorial", false, true);
  use_button_icons = get_bool(G, "UseButtonIcons", false, true);
  show_continue_option = get_bool(G, "ShowContinueOption", false, true);
  show_confirmation_menus = get_bool(G, "ShowConfirmationMenus", false, true);
  minimap_visible = get_bool(G, "MinimapVisible", false, true);
  show_the_instruction_bar = get_bool(G, "ShowTheInstructionBar", false, true);
  use_water_effect = get_bool(G, "UseWaterEffect", false, true);
  allow_toggle_full_screen = get_bool(G, "AllowToggleFullScreen", false, true);
  show_back_button_in_theme_selection = get_bool(G, "ShowBackButtonInThemeSelection", false, true);
  show_eula = get_bool(G, "ShowEULA", false, true);
  allow_custom_user_data_folder = get_bool(G, "AllowCustomUserDataFolder", false, true);
  allow_overscan_adjustment = get_bool(G, "AllowOverscanAdjustment", false, true);
  with_app_store = get_bool(G, "WithAppStore", false, true);
  back_quits_game_on_intro_picture = get_bool(G, "BackQuitsGameOnIntroPicture", false, true);
  with_tool_selection_shortcut_keys = get_bool(G, "WithToolSelectionShortcutKeys", false, true);
  max_tools = get_int(G, "MaxTools", 0, true);
  max_zoom_out = get_float(G, "MaxZoomOut", 0, true);
  show_close_tutorial_message = get_bool(G, "ShowCloseTutorialMessage", false, true);
  show_close_tutorial_shortcut = get_bool(G, "ShowCloseTutorialShortcut", false, true);
  show_cursor = get_bool(G, "ShowCursor", false, true);
  show_auto_save_screen = get_bool(G, "ShowAutoSaveScreen", false, true);
  show_game_title_in_pause = get_bool(G, "ShowGameTitleInPause", false, true);
  show_quit_options = get_bool(G, "ShowQuitOptions", false, true);
  show_footer_message = get_bool(G, "ShowFooterMessage", false, true);
  async_profile_loading = get_bool(G, "AsyncProfileLoading", false, true);
  show_game_settings_window = get_bool(G, "ShowGameSettingsWindow", false, true);
  languages = parse_language_types(get_string(G, "Languages", StrView(), true));
  default_sound_volume = get_float(G, "DefaultSoundVolume", 0, true);
  default_music_volume = get_float(G, "DefaultMusicVolume", 0, true);
  supports_rating = get_bool(G, "SupportsRating", false, true);

  allow_debug_window = get_bool(D, "AllowDebugWindow", false, true);
  show_board_frames = get_bool(D, "ShowBoardFrames", false);
  show_board_coordinates = get_bool(D, "ShowBoardCoordinates", false);
  show_paths = get_bool(D, "ShowPaths", false);
  show_quadtree = get_bool(D, "ShowQuadtree", false);
  show_board_grid = get_bool(D, "ShowBoardGrid", false);
  show_tiles = get_bool(D, "ShowTiles", false);
  show_debug_info = get_bool(D, "ShowDebugInfo", false);
  show_resource_manager_data = get_bool(D, "ShowResourceManagerData", false);
  show_stage_stats = get_bool(D, "ShowStageStats", false);
  startup_stage_nr = get_int(D, "StartupStageNr", 1);
  startup_theme = parse_theme_type(get_string(D, "StartupTheme", "ThemeA"), ThemeType::ThemeA);
  delete_player_profile = get_bool(D, "DeletePlayerProfile", false);
  allow_custom_stages = get_bool(D, "AllowCustomStages", false);
  // CustomStagesFolder: the user folder's "CustomStages"; set by the game once the user folder is known.
  // Release build values (the port has no DEBUG build of the game logic).
  show_debug_info = false;
  pause_game_when_focus_lost = true;
}

}  // namespace snails
