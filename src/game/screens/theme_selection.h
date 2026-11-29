#pragma once
// Port of SnailsEngine/Screens/ThemeSelection (the HD screens): UITheme, UIThemesPanel, UIStage,
// UIStagesPanel, UIStageInfo and ThemeSelectionScreen.

#include "screens/controls/snails_menu.h"
#include "screens/controls/stage_controls.h"
#include "screens/snails_screen.h"
#include "stages/levels.h"

namespace snails {

class UITheme : public UIControl {
 public:
  static constexpr Vector2 DEFAULT_SCALE{0.85f, 0.85f};
  UIEvent on_move_to_ended, on_unselect_ended;
  bool focus_effect_enabled = false;
  bool locked_in_demo = false;

  UITheme(UIScreen* owner, ThemeType theme);
  ThemeType theme_id() const { return theme_id_; }
  bool locked() const { return locked_; }
  BoundingSquare bounding_box() const override;
  void set_visible(bool v) override;
  void initialize_from_content() override;
  void initialize() { refresh(); }
  void update_unlock_goal();
  void show() override;
  void select(Vector2 position) { if (!locked_) move_to(position); }
  void select_without_animations(Vector2 position);
  void unselect();
  void clear_focus_effect();
  void refresh();

 private:
  String format_stages_needed_text(ThemeType theme, i32 stages_needed) const;
  void move_to(Vector2 position);
  Ref<PathFollowEffect> create_move_effect(Vector2 destination) const;
  void on_enter_handler(UIControl*);
  void on_leave_handler(UIControl*);
  void on_initialize_from_content_handler(UIControl*);
  void pnl_on_show(UIControl*) { invoke_on_show(); }
  void pnl_on_accept(UIControl*) { if (!locked_) invoke_on_accept(); }
  void move_to_effect_on_end(void*);
  void unselect_move_to_effect_on_end(void*);

  ThemeType theme_id_;
  bool locked_ = false;
  bool with_theme_selection_animations_ = false;
  Vector2 original_position_;
  AlignModes save_alignment_ = align::None;
  Ref<UIImage> img_board_, img_small_locker_, img_medal_;
  Ref<UILocker> locker_image_;
  Ref<UISnailsThemeIcon> img_theme_;
  Ref<UIPanel> pnl_container_;
  Ref<UICaption> lbl_to_unlock_, lbl_locked_in_trial_, lbl_garden_needed_, lbl_egypt_needed_, lbl_factory_needed_,
      lbl_stages_unlocked_, lbl_gold_medals_earned_;
  Ref<Sample> focus_sound_;
};

class UIThemesPanel : public UIControl {
 public:
  static constexpr i32 THEME_COUNT = 4;
  UIEvent on_theme_selected_started, on_theme_selected, on_cancel_ended;

  explicit UIThemesPanel(UIScreen* owner);
  UITheme* theme(ThemeType t) const { return themes_[(i32)t].get(); }
  UITheme* selected_theme() const { return selected_theme_; }
  void set_visible(bool v) override;
  void initialize_from_content() override;
  void initialize();
  void show() override;
  void focus() override;
  void cancel_selection() { if (selected_theme_) selected_theme_->unselect(); }
  void select_theme_without_animations(ThemeType t);
  void refresh();

 private:
  Ref<UITheme> create_theme_control(ThemeType id, Vector2 position);
  void on_initialize_from_content_handler(UIControl*);
  void on_show_begin_handler(UIControl*) { if (shown_sample_) shown_sample_->play(); }
  void garden_on_show(UIControl*) { invoke_on_show(); }
  void show_themes_timer(UIControl*);
  void theme_on_accept(UIControl* sender);
  void theme_selected_timer(UIControl* sender);
  void theme_on_unselect_ended(UIControl*);
  void show_hide_unselected_themes(bool show);
  Ref<UITheme> themes_[THEME_COUNT];
  UITheme* selected_theme_ = nullptr;
  UITheme* last_selected_theme_ = nullptr;
  Ref<UITimer> tmr_show_themes_, tmr_theme_selected_;
  Ref<Sample> selected_sample_, shown_sample_;
  bool focus_effect_enabled_ = false;
};

class UIStage : public UIControl {
 public:
  static constexpr Vector2 DEFAULT_SCALE{0.8f, 0.8f};
  UIEvent on_press, on_double_press;
  bool accept_on_enter_events = true;
  bool do_on_leave_effect = true;

  UIStage(UIScreen* owner, i32 stage_nr);
  i32 stage_nr() const { return stage_nr_; }
  const LevelStage* level_stage_info() const { return level_stage_info_; }
  void set_level_stage_info(const LevelStage* s) { level_stage_info_ = s; refresh(); }
  BoundingSquare bounding_box() const override;
  bool locked() const;
  void set_locked(bool v) { locked_ = v; refresh(); }
  void set_theme_id(ThemeType t);
  MedalType medal() const { return medal_->face(); }
  void set_medal(MedalType m);
  bool selected() const { return selected_; }
  void set_selected(bool v);
  void initialize_from_content() override;
  void reset();

 private:
  void refresh();
  void on_initialize_from_content_handler(UIControl*);
  void on_after_initialize_from_content_handler(UIControl*);
  void btn_on_before_press(UIControl*);
  void btn_on_double_press(UIControl*) { on_double_press(this); }
  void pnl_on_hide(UIControl*) { invoke_on_hide(); }
  void pnl_on_show(UIControl*) { invoke_on_show(); }
  void on_enter_handler(UIControl*);
  void on_leave_handler(UIControl*);

  i32 stage_nr_;
  bool locked_ = true;
  ThemeType theme_id_ = ThemeType::ThemeA;
  Ref<UIButton> btn_stage_;
  Ref<UIImage> img_background_, img_locker_, img_locker_demo_;
  Ref<UISnailsStageGoalIcon> goal_icon_;
  Ref<UICaption> cap_stage_nr_;
  Ref<UIPanel> pnl_container_;
  Ref<UISnailsMedal> medal_;
  Ref<Sample> focus_sample_, selected_sample_;
  const LevelStage* level_stage_info_ = nullptr;
  bool selected_ = false;
  Ref<ColorEffect> selected_effect_;
  Vector2 locker_position_, locker_demo_position_, enter_effect_scale_;
};

class UIStagesPanel : public UIControl {
 public:
  UIEvent on_stage_selected, on_stage_enter, on_stage_leave;
  bool raise_stage_leave_event = true;

  explicit UIStagesPanel(UIScreen* owner);
  void set_visible(bool v) override;
  void set_theme(const Levels& levels, ThemeType theme);
  using UIControl::show;
  void show(const Levels& levels, ThemeType theme);
  void hide() override;
  void reset();
  UIStage* focus_stage(i32 stage_nr);  // Focus(int stageNr)
  void focus_on_last_unlocked();
  void cancel();
  i32 last_unlocked_stage() const;

 private:
  void create_stage_controls();
  void hide_stage_timer(UIControl*);
  void stage_on_accept(UIControl* sender) { on_stage_selected(sender); }
  void first_on_hide(UIControl*);
  void first_on_show(UIControl*) { invoke_on_show(); }
  void stage_on_enter(UIControl* sender) { on_stage_enter(sender); }
  void stage_on_leave(UIControl* sender) { if (raise_stage_leave_event) on_stage_leave(sender); }
  Array<Ref<UIStage>> stages_;
  Ref<UITimer> timer_;
  i32 timer_parameter_ = 0;
  Ref<Sample> shown_sample_, hidden_sample_;
};

class UIStageInfo : public UIControl {
 public:
  UIEvent on_info_filled, on_info_cleared;
  explicit UIStageInfo(UIScreen* owner);
  const LevelStage* stage_info() const { return stage_info_; }
  void initialize_from_content() override;
  void initialize(const LevelStage* s);
  void show_hide_tap_message(bool enable);
  void show() override;

 private:
  void container_on_hide(UIControl*) { set_visible(false); }
  void on_initialize_from_content_handler(UIControl*);
  void on_after_initialize_from_content_handler(UIControl*);
  void on_language_changed_handler(UIControl*) { update_caption_values(); }
  void set_labels_positions();
  void update_caption_values();
  const LevelStage* stage_info_ = nullptr;
  Ref<UICaption> cap_mode_name_, cap_tap_, cap_gold_medal_, cap_gold_medal_time_, cap_gold_medal_score_, cap_your_best_,
      cap_your_best_time_, cap_your_best_score_;
  Ref<UIValuedCaption> cap_goal_, cap_snails_released_;
  Ref<UIImage> img_background_, img_level_thumbnail_;
  Ref<UISnailsStageGoalIcon> goal_icon_;
  Ref<UISnailsMedal> medal_;
  Ref<UIPanel> container_;
  f32 line_spacing_ = 0;
  bool with_show_hide_effects_ = false;
};

class ThemeSelectionScreen : public SnailsScreen {
 public:
  explicit ThemeSelectionScreen(ScreenNavigator* owner) : SnailsScreen(owner, ScreenType::ThemeSelection) {}
  void on_load() override;
  void on_unload() override;
  void on_close() override;
  void on_start() override;

 private:
  enum class ScreenState : u8 { None, ThemeSelection, StageSelection };
  bool stage_autoselected() const;
  void show_title_timer(UIControl*);
  void on_open_transition_ended_handler(UIControl*) { if (stage_autoselected()) enable_input(); }
  void btn_back_on_press(UIControl*);
  void themes_on_show(UIControl*);
  void themes_on_cancel_ended(UIControl*);
  void themes_on_selected_started(UIControl*);
  void themes_on_selected(UIControl*);
  void stages_on_hide(UIControl*);
  void stages_on_show(UIControl*);
  void stages_on_stage_selected(UIControl* sender);
  void stages_on_stage_enter(UIControl* sender);
  void stages_on_stage_leave(UIControl* sender);

  Levels* levels_ = nullptr;
  Ref<UIStagesPanel> stages_panel_;
  Ref<UIThemesPanel> themes_panel_;
  Ref<UIStageInfo> stage_info_;
  ScreenState state_ = ScreenState::None;
  Ref<UITimer> tmr_show_title_;
  Ref<UIBackButton> btn_back_;
  Ref<UISnailsMenuTitle> title_;
};

}  // namespace snails
