#pragma once
// Port of SnailsEngine/Screens: StageCompletedScreen, MissionFailedScreen, InGameOptionsScreen and
// ThemeUnlockedScreen, with UIGoldMedalInfoPanel and UIStars. HowToPlay comes with the tutorial.

#include "screens/controls/common.h"
#include "screens/controls/intro_picture.h"
#include "screens/controls/snails_menu.h"
#include "screens/controls/stage_controls.h"
#include "screens/options_screen.h"
#include "screens/snails_screen.h"
#include "stages/levels.h"

namespace snails {

class UIGoldMedalInfoPanel : public UIControl {
 public:
  explicit UIGoldMedalInfoPanel(UIScreen* owner);

 private:
  void on_screen_start_handler(UIControl*);
  Ref<UIPanel> pnl_container_;
  Ref<UIImage> img_info_;
  Ref<UIValuedCaption> cap_level_, cap_gold_;
};

class UIStars : public UIControl {
 public:
  UIStars(UIScreen* owner, i32 num_stars, i32 duration, i32 stars_duration_min, i32 stars_duration_max);
  void initialize();
  void update(const BrainGameTime& t) override;
  void draw() override;

 private:
  struct Star {
    Vector2 position;
    f32 speed = 0, scale = 0, fade_speed = 0, color_alpha = 0;
    Color color;
    f64 release_time = 0, cur_release_time = 0, decay_time = 0, cur_decay_time = 0;
    bool visible = false;
  };
  void randomize(Star& s);
  const Sprite* sprite_ = nullptr;
  Array<Star> stars_;
  i32 star_count_, duration_, elapsed_duration_ = 0, duration_max_, duration_min_;
  bool duration_expired_ = false;
};

class ThemeUnlockedScreen : public SnailsScreen {
 public:
  explicit ThemeUnlockedScreen(ScreenNavigator* owner) : SnailsScreen(owner, ScreenType::ThemeUnlocked) {}
  void on_load() override;
  void on_start() override;

 private:
  void on_initialize_from_content_handler(UIControl*);
  void on_after_initialize_from_content_handler(UIControl*);
  void btn_proceed(UIControl*);
  void btn_stage_sel(UIControl*);
  void board_on_show(UIControl*);
  Ref<UISnailsBoard> board_;
  Ref<UISnailsMenuTitle> title_;
  Ref<UISnailsButton> btn_stage_sel_, btn_proceed_;
  Ref<UISnailsThemeIcon> img_theme_;
  Array<Ref<UICaption>> cap_help_;
  Ref<UIStars> stars_;
  Ref<Sample> unlock_sound_;
  ThemeType unlocked_theme_ = ThemeType::None;
  ScreenType next_screen_ = ScreenType::None;
  String next_group_;
  Ref<Transition> opening_transition_;
  Vector2 message_position_;
};

class StageCompletedScreen : public SnailsScreen {
 public:
  explicit StageCompletedScreen(ScreenNavigator* owner) : SnailsScreen(owner, ScreenType::StageCompleted) {}
  void on_load() override;
  void on_start() override;
  void on_update(const BrainGameTime& t) override;

 private:
  enum class ScreenState : u8 { Idle, ShowingBoard, ShowingLabels, ShowLabelsSkipped, Bluring };
  struct CaptionList {
    UIValuedCaption* items[6];
    UIValuedCaption* const* begin() const { return items; }
    UIValuedCaption* const* end() const { return items + 6; }
  };
  CaptionList all_captions() const;
  void on_initialize_from_content_handler(UIControl*);
  void on_after_initialize_from_content_handler(UIControl*);
  void on_blur_effect_ended_handler();
  void board_on_show(UIControl*);
  void captions_on_show(UIControl*);
  void medal_on_show(UIControl*) { show_labels_ended(); }
  void tmr_show_captions_on_timer(UIControl*);
  void btn_again(UIControl*);
  void btn_back(UIControl*);
  void btn_next(UIControl*);
  void fade_samples();
  void profile_stats_update();
  ThemeType check_if_theme_unlocked(bool b, bool c, bool d) const;
  void show_labels_ended();
  void show_medal();
  void set_unlocked_theme(ThemeType t);
  void show_theme_unlocked(StrView group, ScreenType next, Ref<Transition> opening);

  Ref<UISnailsMenuTitle> title_;
  Ref<UIValuedCaption> cap_snails_delivered_, cap_time_taken_, cap_snails_bonus_, cap_coins_bonus_, cap_time_bonus_,
      cap_total_points_;
  Ref<UISnailsBoard> leafs_board_, board_;
  Ref<UITimer> tmr_show_captions_;
  i32 caption_idx_ = 0;  // _tmrShowCaptions.Parameter
  Ref<UISnailsMedal> medal_;
  Ref<UIImage> img_highscore_;
  Ref<UISnailsButton> btn_next_, btn_quit_, btn_again_;
  ThemeType unlocked_theme_ = ThemeType::None;
  bool allow_next_stage_ = false, has_highscore_ = false;
  const LevelStage* next_stage_ = nullptr;
  ScreenState state_ = ScreenState::Idle;
  Ref<Sample> gold_medal_sound_, tictic_sound_;
  f32 top_margin_ = 0, line_spacing_ = 0, section_spacing_ = 0, caption_width_ = 0, caption_left_margin_ = 0;
};

class MissionFailedScreen : public SnailsScreen {
 public:
  static constexpr i32 REASON_LINES_COUNT = 3;
  explicit MissionFailedScreen(ScreenNavigator* owner) : SnailsScreen(owner, ScreenType::MissionFailed) {}
  void on_load() override;
  void on_start() override;

 private:
  void on_initialize_from_content_handler(UIControl*);
  void on_after_initialize_from_content_handler(UIControl*);
  void fail_stamp_on_show(UIControl*);
  void board_on_show(UIControl*) { fail_stamp_->show(); }
  void on_blur_effect_ended_handler() { leafs_board_->show(); }
  void btn_back(UIControl*);
  void btn_again(UIControl*);
  Ref<UISnailsBoard> leafs_board_, board_;
  Ref<UISnailsMenuTitle> title_;
  Ref<UICaption> cap_reason_lines_[REASON_LINES_COUNT];
  Ref<UISnailStamp> fail_stamp_;
  Ref<UISnailsButton> btn_quit_, btn_again_;
  Ref<Sample> failed_sample_;
  f32 line_spacing_ = 0;
  Vector2 message_position_;
};

class InGameOptionsScreen : public SnailsScreen {
 public:
  explicit InGameOptionsScreen(ScreenNavigator* owner) : SnailsScreen(owner, ScreenType::InGameOptions) {}
  void on_load() override;
  void on_start() override;
  void on_update(const BrainGameTime& t) override;

 private:
  enum class ScreenState : u8 {
    Idle, ReturnToGame, BackToMenu, Options, BackToStageSelConfirmation, RestartStageConfirmation, SoundToggle,
    BackMainMenuConfirmation
  };
  void on_popup_closed_handler(UIControl*) { enable_input(); }
  void on_blur_effect_fade_ended_handler();
  void on_blur_effect_ended_handler();
  void board_on_show(UIControl*);
  void board_on_hide(UIControl*) { fade_blur_out(); }
  void board_on_hide_begin(UIControl*) { gold_medal_panel_->hide(); }
  void main_on_shown(UIControl*);
  void disable_input_handler(UIControl*) { disable_input(); }
  void menu_on_return_to_game(UIControl*) { return_to_game(); }
  void menu_on_options(UIControl*);
  void menu_on_quit_stage(UIControl*);
  void options_on_shown(UIControl*);
  void options_on_sound_settings(UIControl*);
  void options_on_how_to_play(UIControl*) { enable_input(); }  // HowToPlay comes with the tutorial
  void options_on_back_to_main(UIControl*);
  void options_on_toggle_fullscreen(UIControl*);
  void set_toggle_screen_mode_menu_item_name();
  void confirm_on_shown(UIControl*);
  void confirm_on_yes(UIControl*);
  void confirm_on_no(UIControl*);
  void sound_on_hide(UIControl*) { mnu_options_->show(); }
  void sound_on_show(UIControl*) { enable_input(); }
  void quit_to_main_menu();
  void return_to_stage_selection();
  void restart_stage();
  void return_to_game();

  ScreenState state_ = ScreenState::Idle;
  Ref<UISnailsBoard> board_;
  Ref<UISnailsTitle> game_title_;
  Ref<UISnailsMenu> mnu_main_, mnu_confirm_, mnu_options_;
  Ref<UISoundMenu> mnu_sound_settings_;
  UISnailsMenuItem* itm_resume_game_ = nullptr;
  UISnailsMenuItem* itm_toggle_fullscreen_ = nullptr;
  Ref<UIGoldMedalInfoPanel> gold_medal_panel_;
  Ref<UIPanel> pnl_menu_;
  bool music_active_when_opened_ = false;
};

}  // namespace snails
