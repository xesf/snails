#include "screens/theme_selection.h"

#include "configuration/game_settings.h"
#include "effects/game_effects.h"
#include "formater.h"
#include "localization/language_manager.h"
#include "resources/resource_manager.h"
#include "screens/main_menu_screen.h"
#include "snails_game.h"

namespace snails {

typedef UIControl::UIEvent::Handler H;
static ResourceManager& rm() { return *services().resources; }
static PlayerProfile* current_profile() {
  SnailsGame* g = SnailsGame::instance();
  return g ? g->profiles().current_profile() : nullptr;
}
static constexpr Color LIGHT_GRAY{211, 211, 211, 255};  // Color.LightGray
static constexpr Color ORANGE_RED{255, 69, 0, 255};     // Color.OrangeRed

// --- UITheme -----------------------------------------------------------------------------------------

UITheme::UITheme(UIScreen* owner, ThemeType theme) : UIControl(owner), theme_id_(theme) {
  name = String::format("theme_%s", theme_type_name(theme));
  on_enter.add(H::bind<UITheme, &UITheme::on_enter_handler>(this));
  on_leave.add(H::bind<UITheme, &UITheme::on_leave_handler>(this));
  on_initialize_from_content.add(H::bind<UITheme, &UITheme::on_initialize_from_content_handler>(this));

  pnl_container_ = make_ref<UIPanel>(owner);
  pnl_container_->set_scale(DEFAULT_SCALE);
  pnl_container_->set_parent_alignment(align::HorizontalyVertically);
  pnl_container_->show_effect = make_ref<SquashEffect>(0.7f, 3.2f, 0.08f, blend_color(), pnl_container_->scale());
  pnl_container_->hide_effect = make_ref<PopOutEffect>(Vector2(1.2f, 1.2f), 6.0f);
  pnl_container_->on_accept.add(H::bind<UITheme, &UITheme::pnl_on_accept>(this));
  pnl_container_->on_show.add(H::bind<UITheme, &UITheme::pnl_on_show>(this));
  controls().add(pnl_container_);

  img_board_ = make_ref<UIImage>(owner, StrView("spriteset/boards/DarkWoodMedium"), StrView(CACHE_STATIC));
  img_board_->name = String::format("icon_%s", theme_type_name(theme));
  img_board_->set_parent_alignment(align::HorizontalyVertically);
  pnl_container_->controls().add(img_board_);
  img_theme_ = make_ref<UISnailsThemeIcon>(owner);
  img_theme_->name = String::format("title_%s", theme_type_name(theme));
  img_theme_->set_position(Vector2(300, 450));
  pnl_container_->controls().add(img_theme_);
  img_small_locker_ = make_ref<UIImage>(owner, StrView("spriteset/common-elements-1/LockerSmallOpen"), StrView(CACHE_STATIC));
  img_small_locker_->set_position(Vector2(2600, 600));
  pnl_container_->controls().add(img_small_locker_);
  lbl_stages_unlocked_ = make_ref<UICaption>(owner, "", colors::ThemeStageStats, UICaption::CaptionStyle::ThemeStats);
  lbl_stages_unlocked_->set_position(img_small_locker_->position() + Vector2(600, 300));
  pnl_container_->controls().add(lbl_stages_unlocked_);
  img_medal_ = make_ref<UIImage>(owner, StrView("spriteset/menu-elements-1/GoldMedal"), StrView(CACHE_TEMPORARY));
  img_medal_->set_position(Vector2(2650, 1750));
  pnl_container_->controls().add(img_medal_);
  lbl_gold_medals_earned_ = make_ref<UICaption>(owner, "", colors::ThemeStageStats, UICaption::CaptionStyle::ThemeStats);
  lbl_gold_medals_earned_->set_position(img_medal_->position() + Vector2(550, 300));
  pnl_container_->controls().add(lbl_gold_medals_earned_);
  locker_image_ = make_ref<UILocker>(owner);
  locker_image_->set_position(Vector2(1950, 780));
  pnl_container_->controls().add(locker_image_);

  auto caption = [&](Color c, UICaption::CaptionStyle s) {
    Ref<UICaption> cap = make_ref<UICaption>(owner, "", c, s);
    cap->set_parent_alignment(align::Horizontaly);
    cap->blend_color_with_parent = false;
    return cap;
  };
  lbl_to_unlock_ = caption(colors::ThemeSelectionNeeded, UICaption::CaptionStyle::ThemeUnlockInfoTitle);
  lbl_to_unlock_->set_text_resource_id("LBL_NEEDED_UNLOCK");
  lbl_to_unlock_->set_position(Vector2(0, 1630));
  pnl_container_->controls().add(lbl_to_unlock_);
  lbl_locked_in_trial_ = caption(colors::ThemeSelectionNeeded, UICaption::CaptionStyle::ThemeUnlockInfoTitle);
  lbl_locked_in_trial_->set_text_resource_id("LBL_LOCKED_IN_TRIAL");
  lbl_locked_in_trial_->set_position(native_resolution(Vector2(0, 1000)));
  pnl_container_->controls().add(lbl_locked_in_trial_);
  lbl_garden_needed_ = caption(colors::ThemeSelectionNeededFromThemes, UICaption::CaptionStyle::ThemeUnlockInfo);
  lbl_garden_needed_->set_position(lbl_to_unlock_->position() + Vector2(0, 420));
  pnl_container_->controls().add(lbl_garden_needed_);
  lbl_egypt_needed_ = caption(colors::ThemeSelectionNeededFromThemes, UICaption::CaptionStyle::ThemeUnlockInfo);
  lbl_egypt_needed_->set_position(lbl_garden_needed_->position() + Vector2(0, 350));
  pnl_container_->controls().add(lbl_egypt_needed_);
  lbl_factory_needed_ = caption(colors::ThemeSelectionNeededFromThemes, UICaption::CaptionStyle::ThemeUnlockInfo);
  lbl_factory_needed_->set_position(lbl_egypt_needed_->position() + Vector2(0, 350));
  pnl_container_->controls().add(lbl_factory_needed_);

  img_theme_->set_theme(theme);
  pnl_container_->set_size(img_board_->size());
  set_size(img_board_->size());
  focus_sound_ = rm().sample(audio_tags::BUTTON_FOCUS, CACHE_STATIC);
  set_accept_controller_input(true);
}

BoundingSquare UITheme::bounding_box() const {
  const Sprite* s = img_board_->sprite();
  if (!s || s->bounding_boxes.empty()) return UIControl::bounding_box();
  const BoundingSquare& bb = s->bounding_boxes[0];
  Vector2 pos = pnl_container_->absolute_position_in_pixels() + Vector2(bb.left(), bb.top());
  return BoundingSquare(pos, bb.width() * pnl_container_->scale().x, bb.height() * pnl_container_->scale().y);
}

void UITheme::set_visible(bool v) {
  UIControl::set_visible(v);
  if (pnl_container_) {
    pnl_container_->set_visible(v);
    pnl_container_->set_scale(DEFAULT_SCALE);
  }
}

void UITheme::initialize_from_content() {
  UIControl::initialize_from_content();
  UIControl::initialize_from_content("UITheme");
}

void UITheme::on_initialize_from_content_handler(UIControl*) {
  focus_effect_enabled = content_bool("withFocusEffect", focus_effect_enabled);
  with_theme_selection_animations_ = content_bool("withThemeSelectionAnimations", focus_effect_enabled);
}

String UITheme::format_stages_needed_text(ThemeType theme, i32 n) const {
  PlayerProfile* p = current_profile();
  String fmt = language_manager::get_string("LBL_STAGES_NEEDED_UNLOCK_THEME");
  if (p && p->player_stats.is_theme_unlocked(theme)) return cs_format(fmt, formater::theme_name(theme), n);
  return cs_format(fmt, language_manager::get_string("LBL_LOCKED_THEME"), n);
}

void UITheme::update_unlock_goal() {
  PlayerProfile* p = current_profile();
  if (!p) return;
  struct Row { Ref<UICaption>* label; ThemeType theme; } rows[] = {
      {&lbl_garden_needed_, ThemeType::ThemeA}, {&lbl_egypt_needed_, ThemeType::ThemeB}, {&lbl_factory_needed_, ThemeType::ThemeC}};
  for (const Row& r : rows) {
    i32 n = p->player_stats.stages_needed_to_unlock_theme(theme_id_, r.theme);
    (*r.label)->set_text(format_stages_needed_text(r.theme, n));
    (*r.label)->set_visible(n > 0 && !locked_in_demo);
  }
}

void UITheme::show() {
  pnl_container_->set_visible(true);
  UIControl::show();
}

void UITheme::select_without_animations(Vector2 position) {
  pnl_container_->set_scale(Vector2(1, 1));
  original_position_ = position_in_pixels();
  set_position(position);  // a pixel position stored as units, as in the original
  save_alignment_ = parent_alignment();
  set_parent_alignment(align::None);
  focus_effect_enabled = false;
}

Ref<PathFollowEffect> UITheme::create_move_effect(Vector2 destination) const {
  f32 speed = (position_in_pixels() - destination).length() / 20.0f;
  return make_ref<PathFollowEffect>(position_in_pixels(), destination, speed, false);
}

void UITheme::move_to(Vector2 position) {
  focus_effect_enabled = false;
  save_alignment_ = parent_alignment();
  set_parent_alignment(align::None);
  original_position_ = position_in_pixels();
  Ref<PathFollowEffect> e = create_move_effect(position);
  e->on_end = Delegate<void(void*)>::bind<UITheme, &UITheme::move_to_effect_on_end>(this);
  effects_blender.add(e, 1);
}

void UITheme::unselect() {
  if (with_theme_selection_animations_) {
    Ref<PathFollowEffect> e = create_move_effect(original_position_);
    e->on_end = Delegate<void(void*)>::bind<UITheme, &UITheme::unselect_move_to_effect_on_end>(this);
    effects_blender.add(e, 1);
  } else {
    unselect_move_to_effect_on_end(nullptr);
  }
}

void UITheme::on_enter_handler(UIControl*) {
  if (focus_effect_enabled && !locked_ && (pnl_container_->scale().x != 1.0f || pnl_container_->scale().y != 1.0f)) {
    if (focus_sound_) focus_sound_->play();
    pnl_container_->set_effect(make_ref<ScaleEffect>(DEFAULT_SCALE, 2.0f, Vector2(1, 1), false));
  }
}

void UITheme::on_leave_handler(UIControl*) { clear_focus_effect(); }

void UITheme::clear_focus_effect() {
  if (focus_effect_enabled) {
    pnl_container_->set_effect(Ref<TransformEffect>());
    pnl_container_->set_scale(DEFAULT_SCALE);
  }
}

void UITheme::move_to_effect_on_end(void*) {
  effects_blender.clear();
  on_move_to_ended(this);
}

void UITheme::unselect_move_to_effect_on_end(void*) {
  effects_blender.clear();
  enabled = true;
  set_parent_alignment(save_alignment_);
  on_unselect_ended(this);
}

void UITheme::refresh() {
  PlayerProfile* p = current_profile();
  Levels* levels = Levels::current();
  if (!p || !levels) return;
  locked_ = !p->player_stats.is_theme_unlocked(theme_id_);
  locked_in_demo = levels->is_locked_in_demo(theme_id_) && is_trial();
  lbl_stages_unlocked_->set_text(
      cs_format("{0}/{1}", p->player_stats.unlocked_stages_for_theme(theme_id_), Levels::MAX_NUMBER_STAGES_PER_THEME));
  lbl_gold_medals_earned_->set_text(
      cs_format("{0}/{1}", p->player_stats.total_medals_for_theme(MedalType::Gold, theme_id_), Levels::MAX_NUMBER_STAGES_PER_THEME));
  lbl_to_unlock_->set_visible(locked_ && !locked_in_demo);
  lbl_locked_in_trial_->set_visible(locked_ && locked_in_demo);
  update_unlock_goal();
  set_blend_color(locked_ ? Color::black() : Color::white());
  locker_image_->set_visible(locked_);
  enabled = !locked_;
  if (locked_) {
    locker_image_->set_locker_type(locked_in_demo ? UILocker::LockerImageType::Demo : UILocker::LockerImageType::Normal);
    locker_image_->set_position(native_resolution(Vector2(1950, 780)));
    if (locked_in_demo) {
      lbl_factory_needed_->set_visible(false);
      lbl_egypt_needed_->set_visible(false);
      lbl_garden_needed_->set_visible(false);
      locker_image_->set_position(native_resolution(Vector2(1950, 2000)));
    }
  }
}

// --- UIThemesPanel -----------------------------------------------------------------------------------

UIThemesPanel::UIThemesPanel(UIScreen* owner) : UIControl(owner) {
  on_initialize_from_content.add(H::bind<UIThemesPanel, &UIThemesPanel::on_initialize_from_content_handler>(this));
  themes_[0] = create_theme_control(ThemeType::ThemeA, Vector2(0, 0));
  themes_[0]->set_parent_alignment(align::Left | align::Top);
  themes_[0]->on_show.add(H::bind<UIThemesPanel, &UIThemesPanel::garden_on_show>(this));
  themes_[0]->on_show_begin.add(H::bind<UIThemesPanel, &UIThemesPanel::on_show_begin_handler>(this));
  themes_[1] = create_theme_control(ThemeType::ThemeB, Vector2(3700, 0));
  themes_[1]->set_parent_alignment(align::Right | align::Top);
  themes_[2] = create_theme_control(ThemeType::ThemeC, Vector2(0, 4600));
  themes_[2]->set_parent_alignment(align::Left | align::Bottom);
  themes_[3] = create_theme_control(ThemeType::ThemeD, Vector2(3700, 4600));
  themes_[3]->set_parent_alignment(align::Right | align::Bottom);
  set_size(Size(7900, 7500));
  selected_theme_ = nullptr;
  tmr_show_themes_ = make_ref<UITimer>(owner, 150, true);
  tmr_show_themes_->on_timer.add(H::bind<UIThemesPanel, &UIThemesPanel::show_themes_timer>(this));
  controls().add(tmr_show_themes_);
  tmr_theme_selected_ = make_ref<UITimer>(owner, 350, false);
  tmr_theme_selected_->on_timer.add(H::bind<UIThemesPanel, &UIThemesPanel::theme_selected_timer>(this));
  controls().add(tmr_theme_selected_);
  selected_sample_ = rm().sample(audio_tags::BUTTON_SELECTED, CACHE_STATIC);
  shown_sample_ = rm().sample(audio_tags::BUTTON_SHOWN, CACHE_STATIC);
}

void UIThemesPanel::set_visible(bool v) {
  UIControl::set_visible(v);
  if (!v)
    for (const Ref<UITheme>& t : themes_)
      if (t) t->set_visible(v);
}

void UIThemesPanel::initialize_from_content() {
  UIControl::initialize_from_content();
  UIControl::initialize_from_content("UIThemesPanel");
}

void UIThemesPanel::on_initialize_from_content_handler(UIControl*) {
  focus_effect_enabled_ = content_bool("withFocusEffect", focus_effect_enabled_);
}

void UIThemesPanel::initialize() {
  for (const Ref<UITheme>& t : themes_) {
    t->initialize();
    t->focus_effect_enabled = focus_effect_enabled_;
  }
}

void UIThemesPanel::show_themes_timer(UIControl*) {
  for (const Ref<UITheme>& t : themes_) t->show();
  tmr_show_themes_->enabled = false;
}

void UIThemesPanel::show() {
  tmr_show_themes_->enabled = true;
  set_visible(true);
}

void UIThemesPanel::focus() {
  UIControl::focus();
  if (!selected_theme_) selected_theme_ = themes_[0].get();
  selected_theme_->focus();
}

Ref<UITheme> UIThemesPanel::create_theme_control(ThemeType id, Vector2 position) {
  Ref<UITheme> t = make_ref<UITheme>(screen_owner, id);
  t->set_position(position);
  t->on_accept.add(H::bind<UIThemesPanel, &UIThemesPanel::theme_on_accept>(this));
  t->on_unselect_ended.add(H::bind<UIThemesPanel, &UIThemesPanel::theme_on_unselect_ended>(this));
  controls().add(t);
  return t;
}

void UIThemesPanel::select_theme_without_animations(ThemeType theme) {
  selected_theme_ = themes_[(i32)theme].get();
  for (const Ref<UITheme>& t : themes_) t->set_visible(t->theme_id() == theme);
  selected_theme_->select_without_animations(themes_[0]->position_in_pixels());
}

void UIThemesPanel::theme_on_accept(UIControl* sender) {
  set_accept_controller_input(false);
  UITheme* t = static_cast<UITheme*>(sender);
  selected_theme_ = t;
  last_selected_theme_ = t;
  show_hide_unselected_themes(false);
  selected_theme_->select(themes_[0]->position_in_pixels());
  tmr_theme_selected_->reset();
  tmr_theme_selected_->enabled = true;
  if (selected_sample_) selected_sample_->play();
  on_theme_selected_started(sender);
}

void UIThemesPanel::theme_selected_timer(UIControl* sender) {
  tmr_theme_selected_->enabled = false;
  on_theme_selected(sender);
}

void UIThemesPanel::theme_on_unselect_ended(UIControl*) {
  selected_theme_->focus_effect_enabled = focus_effect_enabled_;
  selected_theme_->show();  // resets the focus on the selected theme
  show_hide_unselected_themes(true);
  selected_theme_ = nullptr;
  on_cancel_ended(this);
}

void UIThemesPanel::show_hide_unselected_themes(bool show) {
  for (const Ref<UITheme>& t : themes_) {
    if (t.get() == selected_theme_) continue;
    if (show) t->show();
    else t->hide();
  }
}

void UIThemesPanel::refresh() {
  for (const Ref<UITheme>& t : themes_) t->refresh();
}

// --- UIStage -----------------------------------------------------------------------------------------

UIStage::UIStage(UIScreen* owner, i32 stage_nr) : UIControl(owner), stage_nr_(stage_nr) {
  name = String::format("Stage_%d", stage_nr);
  on_enter.add(H::bind<UIStage, &UIStage::on_enter_handler>(this));
  on_leave.add(H::bind<UIStage, &UIStage::on_leave_handler>(this));
  on_initialize_from_content.add(H::bind<UIStage, &UIStage::on_initialize_from_content_handler>(this));
  on_after_initialize_from_content.add(H::bind<UIStage, &UIStage::on_after_initialize_from_content_handler>(this));

  pnl_container_ = make_ref<UIPanel>(owner);
  pnl_container_->name = "_pnlContainer";
  pnl_container_->set_parent_alignment(align::HorizontalyVertically);
  pnl_container_->show_effect = make_ref<SquashEffect>(0.5f, 4.0f, 0.08f, blend_color(), DEFAULT_SCALE);
  pnl_container_->hide_effect = make_ref<PopOutEffect>(Vector2(1.3f, 1.3f), 6.0f);
  pnl_container_->on_show.add(H::bind<UIStage, &UIStage::pnl_on_show>(this));
  pnl_container_->on_hide.add(H::bind<UIStage, &UIStage::pnl_on_hide>(this));
  controls().add(pnl_container_);
  img_background_ = make_ref<UIImage>(owner, StrView("spriteset/boards/LightWoodTiny"), StrView(CACHE_STATIC));
  img_background_->set_parent_alignment(align::HorizontalyVertically);
  pnl_container_->controls().add(img_background_);
  btn_stage_ = make_ref<UIButton>(owner);
  btn_stage_->on_double_press.add(H::bind<UIStage, &UIStage::btn_on_double_press>(this));
  btn_stage_->on_before_press.add(H::bind<UIStage, &UIStage::btn_on_before_press>(this));
  btn_stage_->set_size(Size(img_background_->size().width - 140, img_background_->size().height - 240));
  btn_stage_->set_size_mode(ImageSizeMode::Center);
  btn_stage_->set_animate_image(false);
  pnl_container_->controls().add(btn_stage_);
  cap_stage_nr_ = make_ref<UICaption>(owner, "", colors::StageSelectionNumber, UICaption::CaptionStyle::StageSelectionStageNr);
  cap_stage_nr_->set_text(String::format("%d", stage_nr));
  cap_stage_nr_->set_parent_alignment(align::Right | align::Bottom);
  cap_stage_nr_->margins.set_right(cap_stage_nr_->measure_string().x + 50);
  cap_stage_nr_->margins.set_bottom(cap_stage_nr_->measure_string().y + 20);
  pnl_container_->controls().add(cap_stage_nr_);
  goal_icon_ = make_ref<UISnailsStageGoalIcon>(owner);
  goal_icon_->set_icon_size(UISnailsStageGoalIcon::GoalIconSize::Small);
  pnl_container_->controls().add(goal_icon_);
  medal_ = make_ref<UISnailsMedal>(owner, MedalType::None);
  medal_->set_medal_size(UISnailsMedal::MedalSizeType::Tiny);
  medal_->ignore_show_effect = true;
  pnl_container_->controls().add(medal_);
  img_locker_ = make_ref<UIImage>(owner, StrView("spriteset/common-elements-1/LockerSmall"), StrView(CACHE_STATIC));
  img_locker_->blend_color_with_parent = false;
  img_locker_->set_effect(make_ref<ScaleEffect>(Vector2(1, 1), 0.2f, Vector2(0.95f, 0.95f), true));
  pnl_container_->controls().add(img_locker_);
  img_locker_demo_ = make_ref<UIImage>(owner, StrView("spriteset/menu-elements-1/LockedInDemo"), StrView(CACHE_TEMPORARY));
  img_locker_demo_->blend_color_with_parent = false;
  img_locker_demo_->set_scale(Vector2(0.5f, 0.5f));
  img_locker_demo_->set_effect(make_ref<ScaleEffect>(Vector2(0.45f, 0.45f), 0.05f, Vector2(0.42f, 0.42f), true));
  pnl_container_->controls().add(img_locker_demo_);
  pnl_container_->set_scale(DEFAULT_SCALE);
  focus_sample_ = rm().sample(audio_tags::BUTTON_FOCUS, CACHE_STATIC);
  selected_sample_ = rm().sample(audio_tags::BUTTON_SELECTED, CACHE_STATIC);
  set_size(img_background_->size());
  pnl_container_->set_size(size());
  set_locked(true);
  selected_effect_ = make_ref<ColorEffect>(Color::white(), LIGHT_GRAY, 0.04f, true);
}

void UIStage::on_initialize_from_content_handler(UIControl*) {
  goal_icon_->set_position(content_vector2("goalIconPosition", goal_icon_->position()));
  medal_->set_position(content_vector2("medalPosition", medal_->position()));
  locker_position_ = content_vector2("lockerPosition", locker_position_);
  locker_demo_position_ = content_vector2("lockerDemoPosition", locker_demo_position_);
  enter_effect_scale_ = content_vector2("enterEffectScale", enter_effect_scale_);
}

void UIStage::on_after_initialize_from_content_handler(UIControl*) {
  img_locker_->set_position(locker_position_);
  img_locker_demo_->set_position(locker_demo_position_);
}

void UIStage::initialize_from_content() {
  UIControl::initialize_from_content();
  UIControl::initialize_from_content("UIStage");
}

BoundingSquare UIStage::bounding_box() const {
  const Sprite* s = img_background_->sprite();
  if (!s || s->bounding_boxes.empty()) return UIControl::bounding_box();
  const BoundingSquare& bb = s->bounding_boxes[0];
  Vector2 pos = pnl_container_->absolute_position_in_pixels() + Vector2(bb.left(), bb.top());
  return BoundingSquare(pos, bb.width() * pnl_container_->scale().x, bb.height() * pnl_container_->scale().y);
}

bool UIStage::locked() const {
  if (is_trial() && level_stage_info_ && !level_stage_info_->available_in_demo && !settings().all_stages_unlocked) return true;
  return locked_;
}

void UIStage::set_theme_id(ThemeType t) {
  theme_id_ = t;
  btn_stage_->set_sprite(rm().sprite(String::format("spriteset/menu-elements-1/%sStageIcon", theme_type_name(t)), CACHE_TEMPORARY));
}

void UIStage::set_medal(MedalType m) {
  medal_->set_face(m);
  medal_->set_visible(m != MedalType::None);
}

void UIStage::set_selected(bool v) {
  selected_ = v;
  if (v) {
    set_effect(selected_effect_);
    selected_effect_->reset();
    pnl_container_->set_scale(Vector2(0.9f, 0.9f));
  } else {
    set_effect(Ref<TransformEffect>());
    pnl_container_->set_scale(DEFAULT_SCALE);
    set_blend_color(Color::white());
  }
}

void UIStage::btn_on_before_press(UIControl*) {
  if (selected_sample_) selected_sample_->play();
  on_press(this);
}

void UIStage::refresh() {
  bool l = locked();
  set_accept_controller_input(!l);
  img_locker_->set_visible(l);
  img_locker_demo_->set_visible(false);
  enabled = !l;
  if (l && settings().gameplay_mode != GameplayMode::Retail) {  // the !RETAIL block, compiled in the shipped builds
    img_locker_->set_visible(true);
    img_locker_demo_->set_visible(false);
    if (level_stage_info_ && !level_stage_info_->available_in_demo && is_trial()) {
      img_locker_->set_visible(false);
      img_locker_demo_->set_visible(true);
      set_accept_controller_input(true);
      enabled = true;
    }
  }
  cap_stage_nr_->set_visible(!l);
  btn_stage_->set_enabled(enabled);
  set_blend_color(l ? Color::black() : Color::white());
  set_medal(MedalType::None);
  if (level_stage_info_) {
    goal_icon_->set_goal(level_stage_info_->goal);
    goal_icon_->set_visible(goal_icon_->goal() != GoalType::SnailDelivery);
    if (PlayerProfile* p = current_profile())
      if (const PlayerStageStats* st = p->player_stats.get_stage_stats(level_stage_info_->stage_id)) set_medal(st->medal);
  }
}

void UIStage::reset() {
  do_on_leave_effect = true;
  pnl_container_->set_scale(DEFAULT_SCALE);
  pnl_container_->set_visible(true);
}

void UIStage::on_enter_handler(UIControl*) {
  if (locked() || !accept_on_enter_events) return;
  if (focus_sample_) focus_sample_->play();
  pnl_container_->set_effect(make_ref<ScaleEffect>(DEFAULT_SCALE, 2.0f, enter_effect_scale_, false));
}

void UIStage::on_leave_handler(UIControl*) {
  if (!do_on_leave_effect) return;
  pnl_container_->set_effect(Ref<TransformEffect>());
  if (!selected_) pnl_container_->set_scale(DEFAULT_SCALE);
}

// --- UIStagesPanel -----------------------------------------------------------------------------------

UIStagesPanel::UIStagesPanel(UIScreen* owner) : UIControl(owner) {
  create_stage_controls();
  timer_ = make_ref<UITimer>(owner, 500, true);
  timer_->enabled = false;
  controls().add(timer_);
  shown_sample_ = rm().sample(audio_tags::BUTTON_SHOWN, CACHE_STATIC);
  hidden_sample_ = rm().sample(audio_tags::STAGE_PANEL_HIDDEN, CACHE_STATIC);
}

void UIStagesPanel::create_stage_controls() {
  set_position(native_resolution(Vector2(0, 4700)));
  f32 x = 0, y = 0, maxx = 0, maxy = 0;
  for (i32 i = 0; i < Levels::MAX_NUMBER_STAGES_PER_THEME; ++i) {
    Ref<UIStage> s = make_ref<UIStage>(screen_owner, i + 1);
    s->set_position(Vector2(x, y));
    x += s->width();
    if (i == 6 || i == 13) {  // line break
      x = 0;
      y += s->height();
    }
    if (x > maxx) maxx = x;
    if (y > maxy) maxy = y;
    s->on_enter.add(H::bind<UIStagesPanel, &UIStagesPanel::stage_on_enter>(this));
    s->on_leave.add(H::bind<UIStagesPanel, &UIStagesPanel::stage_on_leave>(this));
    s->on_press.add(H::bind<UIStagesPanel, &UIStagesPanel::stage_on_accept>(this));
    controls().add(s);
    stages_.push(s);
  }
  stages_[0]->on_show.add(H::bind<UIStagesPanel, &UIStagesPanel::first_on_show>(this));
  stages_[0]->on_hide.add(H::bind<UIStagesPanel, &UIStagesPanel::first_on_hide>(this));
  set_size(Size((f32)(i32)maxx, (f32)(i32)maxy + stages_[0]->size().height));
}

void UIStagesPanel::set_visible(bool v) {
  UIControl::set_visible(v);
  for (const Ref<UIStage>& s : stages_) s->set_visible(v);
}

void UIStagesPanel::set_theme(const Levels& levels, ThemeType theme) {
  PlayerProfile* p = current_profile();
  for (i32 i = 0; i < levels.stages_count_for_theme(theme) && i < (i32)stages_.size(); ++i) {
    UIStage* s = stages_[(u32)i].get();
    s->set_level_stage_info(levels.find_stage_info(theme, i + 1));
    s->set_theme_id(theme);
    if (p && s->level_stage_info()) {
      s->set_locked(!p->player_stats.is_stage_unlocked(s->level_stage_info()->stage_id));
      const PlayerStageStats* st = p->player_stats.get_stage_stats(s->level_stage_info()->stage_id);
      s->set_medal(st ? st->medal : MedalType::None);
    }
  }
}

void UIStagesPanel::show(const Levels& levels, ThemeType theme) {
  if (shown_sample_) shown_sample_->play();
  set_visible(true);
  reset();
  set_theme(levels, theme);
  for (const Ref<UIStage>& s : stages_) {
    s->set_selected(false);
    s->show();
  }
}

void UIStagesPanel::hide() {
  if (hidden_sample_) hidden_sample_->play();
  for (const Ref<UIStage>& s : stages_) s->hide();
  UIControl::hide();
}

void UIStagesPanel::reset() {
  raise_stage_leave_event = true;
  for (const Ref<UIStage>& s : stages_) s->reset();
}

UIStage* UIStagesPanel::focus_stage(i32 nr) {
  if (nr <= 0 || nr > (i32)stages_.size()) nr = 1;
  stages_[(u32)nr - 1]->focus();
  return stages_[(u32)nr - 1].get();
}

void UIStagesPanel::focus_on_last_unlocked() {
  i32 last = last_unlocked_stage();
  if (last > 0) focus_stage(last);
}

void UIStagesPanel::cancel() {
  screen_owner->ignore_control_focus = true;
  timer_->on_timer.add(H::bind<UIStagesPanel, &UIStagesPanel::hide_stage_timer>(this));
  timer_->enabled = true;
  timer_parameter_ = (i32)stages_.size() - 1;
}

void UIStagesPanel::hide_stage_timer(UIControl*) {
  i32 i = timer_parameter_;
  stages_[(u32)timer_parameter_]->set_visible(false);
  timer_parameter_ = --i;
  if (i <= 0) {
    timer_->enabled = false;
    set_visible(false);
  }
}

i32 UIStagesPanel::last_unlocked_stage() const {
  for (i32 i = (i32)stages_.size() - 1; i >= 0; --i)
    if (!stages_[(u32)i]->locked()) return i + 1;
  return 0;
}

void UIStagesPanel::first_on_hide(UIControl*) {
  set_visible(false);
  invoke_on_hide();
}

// --- UIStageInfo -------------------------------------------------------------------------------------

UIStageInfo::UIStageInfo(UIScreen* owner) : UIControl(owner) {
  container_ = make_ref<UIPanel>(owner);
  container_->on_hide.add(H::bind<UIStageInfo, &UIStageInfo::container_on_hide>(this));
  controls().add(container_);
  img_background_ = make_ref<UIImage>(owner, StrView("spriteset/menu-elements-1/Notebook"), StrView(CACHE_TEMPORARY));
  set_size(img_background_->size());
  container_->set_size(size());
  container_->controls().add(img_background_);
  goal_icon_ = make_ref<UISnailsStageGoalIcon>(owner);
  goal_icon_->set_position(Vector2(-100, -100));
  container_->controls().add(goal_icon_);
  cap_mode_name_ = make_ref<UICaption>(owner, "", colors::StageSelectionNotebookStageMode, UICaption::CaptionStyle::StageInfoHeader);
  container_->controls().add(cap_mode_name_);
  cap_goal_ = make_ref<UIValuedCaption>(owner, "LBL_STAGE_INFO_GOAL", StrView(""), Color::black(), colors::StageSelectionNotebookText,
                                        UICaption::CaptionStyle::StageInfoDetail, size().width - native_resolution_x(500.0f), false);
  cap_goal_->animate_value = false;
  container_->controls().add(cap_goal_);
  cap_snails_released_ = make_ref<UIValuedCaption>(owner, "LBL_STAGE_INFO_SNAIL_COUNT", 0, Color::black(),
                                                   colors::StageSelectionNotebookText, UICaption::CaptionStyle::StageInfoDetail,
                                                   cap_goal_->size().width, false);
  cap_snails_released_->animate_value = false;
  container_->controls().add(cap_snails_released_);
  medal_ = make_ref<UISnailsMedal>(owner, MedalType::None);
  medal_->set_position(Vector2(size().width - 150.0f, 300.0f));
  medal_->set_medal_size(UISnailsMedal::MedalSizeType::Small);
  medal_->ignore_show_effect = true;
  container_->controls().add(medal_);
  cap_tap_ = make_ref<UICaption>(owner, "", ORANGE_RED, UICaption::CaptionStyle::StageInfoDetail);
  cap_tap_->set_text_resource_id("LBL_STAGE_INFO_TAP");
  cap_tap_->set_horizontal_alignment(HorizontalTextAlignment::Center);
  cap_tap_->set_parent_alignment(align::Horizontaly | align::Top);
  cap_tap_->margins.set_top(2500);
  if (settings().use_touch) container_->controls().add(cap_tap_);
  auto detail = [&](Color c, const char* text_id) {
    Ref<UICaption> cap = make_ref<UICaption>(owner, "", c, UICaption::CaptionStyle::StageInfoDetail);
    if (text_id) cap->set_text_resource_id(text_id);
    container_->controls().add(cap);
    return cap;
  };
  cap_gold_medal_ = detail(Color::black(), "LBL_STAGE_INFO_GOLD_MEDAL");
  cap_gold_medal_score_ = detail(colors::StageSelectionNotebookHighScoreText, nullptr);
  cap_gold_medal_time_ = detail(colors::StageSelectionNotebookHighScoreText, nullptr);
  cap_your_best_ = detail(Color::black(), "LBL_STAGE_INFO_YOUR_BEST");
  cap_your_best_score_ = detail(colors::StageSelectionNotebookHighScoreText, nullptr);
  cap_your_best_time_ = detail(colors::StageSelectionNotebookHighScoreText, nullptr);
  img_level_thumbnail_ = make_ref<UIImage>(owner);
  img_level_thumbnail_->set_position(native_resolution(Vector2(1500, 1650)));
  img_level_thumbnail_->animate = false;
  container_->controls().add(img_level_thumbnail_);
  on_initialize_from_content.add(H::bind<UIStageInfo, &UIStageInfo::on_initialize_from_content_handler>(this));
  on_after_initialize_from_content.add(H::bind<UIStageInfo, &UIStageInfo::on_after_initialize_from_content_handler>(this));
  on_language_changed.add(H::bind<UIStageInfo, &UIStageInfo::on_language_changed_handler>(this));
}

void UIStageInfo::on_initialize_from_content_handler(UIControl*) {
  cap_goal_->set_position(content_vector2("goalPosition", cap_goal_->position()));
  line_spacing_ = content_float("lineSpacing", line_spacing_);
  with_show_hide_effects_ = content_bool("withShowHideEffects", with_show_hide_effects_);
  cap_mode_name_->set_position(content_vector2("modeNamePosition", cap_mode_name_->position()));
}

void UIStageInfo::on_after_initialize_from_content_handler(UIControl*) {
  cap_snails_released_->set_position(cap_goal_->position() + Vector2(0.0f, line_spacing_));
  if (with_show_hide_effects_) {
    container_->set_parent_alignment(align::HorizontalyVertically);
    container_->show_effect = make_ref<SquashEffect>(0.85f, 4.0f, 0.03f, blend_color(), scale());
    container_->hide_effect = make_ref<PopOutEffect>(Vector2(1.2f, 1.2f), 6.0f);
  }
  set_labels_positions();
}

void UIStageInfo::set_labels_positions() {
  // The fixed layout replaces the content values (as in the original), then scales to the native size.
  cap_mode_name_->set_position(Vector2(600, 300));
  line_spacing_ = 300;
  cap_goal_->set_position(Vector2(250, 850));
  cap_snails_released_->set_position(cap_goal_->position() + Vector2(0, line_spacing_));
  cap_gold_medal_->set_position(cap_snails_released_->position() + Vector2(0, line_spacing_ + 150));
  cap_gold_medal_score_->set_position(cap_gold_medal_->position() + Vector2(150, line_spacing_));
  cap_gold_medal_time_->set_position(cap_gold_medal_score_->position() + Vector2(0, line_spacing_));
  cap_your_best_->set_position(cap_gold_medal_time_->position() + Vector2(-150, line_spacing_));
  cap_your_best_score_->set_position(cap_your_best_->position() + Vector2(150, line_spacing_));
  cap_your_best_time_->set_position(cap_your_best_score_->position() + Vector2(0, line_spacing_));
  UIControl* all[] = {cap_mode_name_.get(),        cap_goal_.get(),      cap_snails_released_.get(),
                      cap_gold_medal_.get(),       cap_gold_medal_score_.get(), cap_gold_medal_time_.get(),
                      cap_your_best_.get(),        cap_your_best_score_.get(),  cap_your_best_time_.get()};
  for (UIControl* c : all) c->set_position(native_resolution(c->position()));
}

void UIStageInfo::initialize_from_content() {
  UIControl::initialize_from_content();
  UIControl::initialize_from_content("UIStageInfo");
}

void UIStageInfo::initialize(const LevelStage* s) {
  show_hide_tap_message(false);
  stage_info_ = s;
  update_caption_values();
  on_info_filled(this);
}

void UIStageInfo::update_caption_values() {
  if (!stage_info_) return;
  const LevelStage& s = *stage_info_;
  goal_icon_->set_goal(s.goal);
  cap_mode_name_->set_text(cs_format("{0} - {1}", s.stage_nr, formater::format_mode_name(s.goal)));
  cap_goal_->set_value(StrView(formater::format_goal_description(s)));
  cap_snails_released_->set_value(s.snails_to_release);
  cap_gold_medal_score_->set_text(formater::format_level_score(s.gold_medal_score));
  cap_gold_medal_time_->set_text(formater::format_level_time(s.gold_medal_time));
  cap_your_best_score_->set_text("-");
  cap_your_best_time_->set_text("-");
  medal_->set_visible(false);
  if (PlayerProfile* p = current_profile()) {
    const PlayerStageStats* st = p->player_stats.get_stage_stats(s.stage_id);
    if (st && st->was_played()) {
      cap_your_best_score_->set_text(formater::format_level_score(st->highscore));
      cap_your_best_time_->set_text(formater::format_level_time(st->completion_time));
      if (st->medal != MedalType::None) {
        medal_->set_visible(true);
        medal_->set_face(st->medal);
      }
    }
  }
  String thumb = String::format("spriteset/%s/thumbnails/%s", s.theme(), s.stage_key.c_str());
  img_level_thumbnail_->set_sprite(rm().sprite(thumb, resource_manager_ids::STAGE_THUMBNAILS));
  img_level_thumbnail_->set_visible(img_level_thumbnail_->frame_count() > 0);
}

void UIStageInfo::show_hide_tap_message(bool enable) {
  if (!settings().use_touch) return;
  cap_tap_->set_visible(enable);
  UIControl* details[] = {goal_icon_.get(),       cap_mode_name_.get(),       cap_goal_.get(),          cap_snails_released_.get(),
                          medal_.get(),           cap_gold_medal_.get(),      cap_gold_medal_score_.get(), cap_gold_medal_time_.get(),
                          cap_your_best_.get(),   cap_your_best_score_.get(), cap_your_best_time_.get(),   img_level_thumbnail_.get()};
  for (UIControl* c : details) c->set_visible(!enable);
  on_info_cleared(this);
}

void UIStageInfo::show() {
  set_visible(true);
  container_->set_visible(true);
  UIControl::show();
  show_hide_tap_message(true);
}

// --- ThemeSelectionScreen ----------------------------------------------------------------------------

bool ThemeSelectionScreen::stage_autoselected() const {
  return navigator()->global_cache.get_bool(global_cache_keys::AUTO_SELECT_STAGE, false);
}

void ThemeSelectionScreen::on_load() {
  SnailsScreen::on_load();
  // The DEBUG-only unlock-all locker is not ported.
  background_image_blend_color = colors::ThemeSelectionScrBkColor;
  levels_ = Levels::load();
  title_ = make_ref<UISnailsMenuTitle>(this);
  title_->set_text_resource_id("TITLE_STAGE_SELECTION");
  title_->set_parent_alignment(align::Horizontaly);
  title_->set_board_size(UISnailsMenuTitle::TitleSize::Big);
  title_->set_position(Vector2(0, 500));
  title_->show_effect = make_ref<SquashEffect>(0.85f, 4.0f, 0.04f, blend_color(), Vector2(1, 1));
  controls().add(title_);

  themes_panel_ = make_ref<UIThemesPanel>(this);
  themes_panel_->name = "_themesPanel";
  themes_panel_->on_theme_selected_started.add(H::bind<ThemeSelectionScreen, &ThemeSelectionScreen::themes_on_selected_started>(this));
  themes_panel_->on_theme_selected.add(H::bind<ThemeSelectionScreen, &ThemeSelectionScreen::themes_on_selected>(this));
  themes_panel_->on_show.add(H::bind<ThemeSelectionScreen, &ThemeSelectionScreen::themes_on_show>(this));
  themes_panel_->on_cancel_ended.add(H::bind<ThemeSelectionScreen, &ThemeSelectionScreen::themes_on_cancel_ended>(this));
  themes_panel_->set_parent_alignment(align::Horizontaly | align::Top);
  themes_panel_->margins.set_top(1800);
  controls().add(themes_panel_);

  stages_panel_ = make_ref<UIStagesPanel>(this);
  stages_panel_->name = "_stagesPanel";
  stages_panel_->set_visible(false);
  stages_panel_->on_show.add(H::bind<ThemeSelectionScreen, &ThemeSelectionScreen::stages_on_show>(this));
  stages_panel_->on_hide.add(H::bind<ThemeSelectionScreen, &ThemeSelectionScreen::stages_on_hide>(this));
  stages_panel_->on_stage_selected.add(H::bind<ThemeSelectionScreen, &ThemeSelectionScreen::stages_on_stage_selected>(this));
  stages_panel_->on_stage_enter.add(H::bind<ThemeSelectionScreen, &ThemeSelectionScreen::stages_on_stage_enter>(this));
  stages_panel_->on_stage_leave.add(H::bind<ThemeSelectionScreen, &ThemeSelectionScreen::stages_on_stage_leave>(this));
  stages_panel_->set_parent_alignment(align::Horizontaly);
  stages_panel_->set_position(Vector2(0.0f, 5800.0f));
  controls().add(stages_panel_);

  stage_info_ = make_ref<UIStageInfo>(this);
  stage_info_->set_position(Vector2(5700, 1700));
  stage_info_->set_visible(false);
  stage_info_->set_accept_controller_input(false);
  controls().add(stage_info_);

  tmr_show_title_ = make_ref<UITimer>(this, 150, false);
  tmr_show_title_->enabled = false;
  tmr_show_title_->on_timer.add(H::bind<ThemeSelectionScreen, &ThemeSelectionScreen::show_title_timer>(this));
  controls().add(tmr_show_title_);
  if (settings().show_back_button_in_theme_selection) {
    btn_back_ = make_ref<UIBackButton>(this);
    btn_back_->set_screen_alignment(UIBackButton::ButtonScreenAlignment::BottomLeft);
    btn_back_->on_accept.add(H::bind<ThemeSelectionScreen, &ThemeSelectionScreen::btn_back_on_press>(this));
    controls().add(btn_back_);
  } else {
    on_back.add(H::bind<ThemeSelectionScreen, &ThemeSelectionScreen::btn_back_on_press>(this));
  }
  on_open_transition_ended.add(H::bind<ThemeSelectionScreen, &ThemeSelectionScreen::on_open_transition_ended_handler>(this));
  state_ = ScreenState::None;
  set_background_type(ScreenBackgroundType::Image);
}

void ThemeSelectionScreen::on_unload() {
  SnailsScreen::on_unload();
  services().resources->unload(resource_manager_ids::STAGE_THUMBNAILS);
}

void ThemeSelectionScreen::on_close() {
  SnailsScreen::on_close();
  services().resources->unload(resource_manager_ids::STAGE_THUMBNAILS);
}

void ThemeSelectionScreen::on_start() {
  SnailsScreen::on_start();
  disable_input();
  themes_panel_->initialize();
  stages_panel_->reset();
  themes_panel_->set_visible(false);
  stages_panel_->set_visible(false);
  title_->set_visible(false);
  tmr_show_title_->enabled = false;
  if (btn_back_) btn_back_->set_visible(false);
  static const ThemeType locked_themes[] = {ThemeType::ThemeB, ThemeType::ThemeC, ThemeType::ThemeD};
  for (ThemeType t : locked_themes)
    if (themes_panel_->theme(t)->locked()) themes_panel_->theme(t)->update_unlock_goal();
  if (stage_autoselected()) {
    enable_input();  // or Focus() does nothing
    i32 stage_nr = Levels::current_stage_nr;
    ThemeType theme = Levels::current_theme;
    themes_panel_->set_visible(true);
    title_->set_visible(true);
    if (btn_back_) btn_back_->set_visible(true);
    themes_panel_->set_accept_controller_input(false);
    themes_panel_->select_theme_without_animations(theme);
    if (levels_) stages_panel_->set_theme(*levels_, theme);
    stages_panel_->set_visible(true);
    stages_panel_->focus_stage(stage_nr);
    state_ = ScreenState::StageSelection;
    disable_input();
  } else {
    themes_panel_->show();
    tmr_show_title_->enabled = true;
  }
  SnailsGame* g = SnailsGame::instance();
  if (services().music && !services().music->is_music_active() && g && g->theme_music.song()) g->theme_music.play(true);
}

void ThemeSelectionScreen::show_title_timer(UIControl*) {
  title_->show();
  if (btn_back_) btn_back_->show();
}

void ThemeSelectionScreen::btn_back_on_press(UIControl*) {
  if (state_ == ScreenState::ThemeSelection) {
    disable_input();
    navigator()->global_cache.set_int(global_cache_keys::MAIN_SCREEN_STARTUP_MODE,
                                      (i64)MainMenuScreen::StartupType::TitleAndMenuVisible);
    navigate_to("MainMenu", ScreenTransitions::leafs_closing, ScreenTransitions::leafs_opening);
  } else if (state_ == ScreenState::StageSelection) {
    disable_input();
    stage_info_->set_visible(false);
    stages_panel_->hide();
    state_ = ScreenState::ThemeSelection;
  }
}

void ThemeSelectionScreen::themes_on_show(UIControl*) {
  enable_input();
  themes_panel_->set_accept_controller_input(true);
  themes_panel_->focus();
  state_ = ScreenState::ThemeSelection;
}

void ThemeSelectionScreen::themes_on_cancel_ended(UIControl*) {
  enable_input();
  themes_panel_->focus();
}

void ThemeSelectionScreen::themes_on_selected_started(UIControl*) {
  disable_input();
  instruction_bar()->hide_all_labels();
}

void ThemeSelectionScreen::themes_on_selected(UIControl*) {
  Levels::current_theme = themes_panel_->selected_theme()->theme_id();
  themes_panel_->enabled = false;
  if (levels_) stages_panel_->show(*levels_, themes_panel_->selected_theme()->theme_id());
}

void ThemeSelectionScreen::stages_on_hide(UIControl*) {
  themes_panel_->cancel_selection();
  themes_panel_->enabled = true;
  services().resources->unload(resource_manager_ids::STAGE_THUMBNAILS);
}

void ThemeSelectionScreen::stages_on_show(UIControl*) {
  enable_input();
  stages_panel_->focus_on_last_unlocked();
  state_ = ScreenState::StageSelection;
}

void ThemeSelectionScreen::stages_on_stage_selected(UIControl* sender) {
  SnailsGame* g = SnailsGame::instance();
  if (g && g->theme_music.song() && g->theme_music.is_playing() && services().music)
    services().music->fade_music(0, audio_tags::MUSIC_FADE_MSECONDS);
  disable_input();
  stages_panel_->raise_stage_leave_event = false;
  UIStage* stage = static_cast<UIStage*>(sender);
  if (stage->locked() && is_trial() && stage->level_stage_info() && !stage->level_stage_info()->available_in_demo &&
      settings().with_app_store) {
    navigate_to_purchase();
    return;
  }
  if (stage->locked()) return;
  stage->do_on_leave_effect = false;  // no minimize effect on the stage control
  Levels::current_stage_nr = stage->stage_nr();
  Levels::current_level_stage = stage->level_stage_info();  // SELECTED_STAGE_INFO
  ScreenGlobalCache& c = navigator()->global_cache;
  c.set_bool(global_cache_keys::STAGE_START_SHOW_STAGE_INFO, false);
  c.set_bool(global_cache_keys::STAGE_START_SHOW_XBOX_HELP, false);  // Platform == XBox
  c.set_bool(global_cache_keys::SHOW_TIP_ON_LOADING, true);
  c.set_int(global_cache_keys::STAGE_START_SCREEN_CALLER, (i64)ScreenType::ThemeSelection);
  navigate_to("InGame", screen_type_name(ScreenType::StageStart), ScreenTransitions::leafs_closing, Ref<Transition>());
}

void ThemeSelectionScreen::stages_on_stage_enter(UIControl* sender) {
  UIStage* stage = static_cast<UIStage*>(sender);
  if (stage->locked() || !levels_) return;
  const LevelStage* ls = levels_->get_level_stage(themes_panel_->selected_theme()->theme_id(), stage->stage_nr());
  stage->set_level_stage_info(ls);
  stage_info_->set_visible(true);
  stage_info_->initialize(ls);
}

void ThemeSelectionScreen::stages_on_stage_leave(UIControl* sender) {
  UIStage* stage = static_cast<UIStage*>(sender);
  if (stage_info_->visible() && stage_info_->stage_info() && stage_info_->stage_info()->stage_nr == stage->stage_nr())
    stage_info_->set_visible(false);
}

}  // namespace snails
