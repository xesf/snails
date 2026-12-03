#pragma once
// Port of SnailsEngine/GameSettings.cs: the game half of game-settings (the Game and Debug sections).
// The debug settings file (snails_debug_settings.xml, XMLDATAFILE_SUPPORT builds) is not ported.

#include "consts.h"
#include "game_services.h"
#include "settings.h"

namespace snails {

class GameSettings : public BrainSettings {
 public:
  enum class GameEntryPoint : u8 { Beginning, MainMenu, StageBriefing, StageEditor, Awards };
  enum class PresentationType : u8 { HD, LD, LDW };

  bool show_board_frames = false, show_board_coordinates = false, show_paths = false, show_object_ids = false;
  bool show_quadtree = false, show_board_grid = false, show_tiles = false, show_the_instruction_bar = false;
  bool show_stage_stats = false, show_map_scroll_indicators = false, show_confirmation_menus = false;
  bool show_footer_message = false, pause_game_when_focus_lost = true, pause_in_tutorial = false;
  bool allow_toggle_full_screen = false;
  i32 startup_stage_nr = 1;
  ThemeType startup_theme = ThemeType::ThemeA;
  bool use_button_icons = false, show_continue_option = false, show_how_play_in_main_menu = false;
  GameEntryPoint entry_point = GameEntryPoint::Beginning;
  bool delete_player_profile = false, minimap_visible = false;
  String custom_stages_folder;
  bool allow_custom_stages = false, allow_debug_window = false, allow_custom_user_data_folder = false;
  bool allow_overscan_adjustment = false, with_app_store = false, back_quits_game_on_intro_picture = false;
  bool with_tool_selection_shortcut_keys = false;
  i32 max_tools = 0;
  f32 max_zoom_out = 0, leaf_transition_scale = 0;
  bool show_eula = false, show_game_settings_window = false, show_close_tutorial_message = false;
  bool show_close_tutorial_shortcut = false, show_back_button_in_theme_selection = false, show_cursor = false;
  // The pointer is drawn where the setting says (off on touch platforms), and always with the pad, where it marks the
  // selected control, as on the Xbox. Where the input mode switches (the Vita, the Deck) it is always drawn: the pad,
  // the rear trackpad and the mouse all use it.
  bool cursor_shown() const { return show_cursor || gamepad_mode() || live_input_switching; }
  bool back_quits_game = true;  // Back on the main menu quits (not on a console: the system's button does)
  bool show_auto_save_screen = false, show_game_title_in_pause = false, show_quit_options = false;
  bool async_profile_loading = false, use_water_effect = false;
  String gameplay_recording_path;
  bool all_stages_unlocked = false;
  u32 languages = 0;  // language_type flags
  f32 default_sound_volume = 1, default_music_volume = 1;
  bool supports_rating = false;
  bool show_debug_info = false, show_resource_manager_data = false;

  bool allow_rate() const { return with_app_store; }
  PresentationType presentation() const {  // PresentationMode: only "LD" is told apart
    return presentation_mode == StrView("LD") ? PresentationType::LD : PresentationType::HD;
  }

 protected:
  void initialize() override;
};

// SnailsGame.GameSettings: the loaded settings (set by SnailsGame::load_settings).
inline GameSettings& settings() { return *(GameSettings*)services().brain_settings; }

ThemeType parse_theme_type(StrView name, ThemeType def);
u32 parse_language_types(StrView names);  // "English,Portuguese,..." (Enum.Parse of a [Flags] enum)

}  // namespace snails
