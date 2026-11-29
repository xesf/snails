#include "screens/in_game_screens.h"

#include "configuration/game_settings.h"
#include "formater.h"
#include "localization/language_manager.h"
#include "player/achievements.h"
#include "player/achievements_type.h"
#include "resources/resource_manager.h"
#include "screens/how_to_play_screen.h"
#include "screens/main_menu_screen.h"
#include "snails_game.h"
#include "stages/stage.h"

namespace snails {

typedef UIControl::UIEvent::Handler H;
typedef Event<>::Handler H0;
typedef UIInstructionLabel::LabelActionTypes LabelAction;

static PlayerProfile* current_profile() {
  SnailsGame* g = SnailsGame::instance();
  return g ? g->profiles().current_profile() : nullptr;
}
static void save_profiles() {
  if (SnailsGame* g = SnailsGame::instance()) g->profiles().save();
}
static void notify(i32 achievement) {
  if (AchievementsManager* am = services().achievements) am->notify(achievement);
}

// --- UIGoldMedalInfoPanel ----------------------------------------------------------------------------

UIGoldMedalInfoPanel::UIGoldMedalInfoPanel(UIScreen* owner) : UIControl(owner) {
  const Color label_color{60, 240, 240, 255};
  pnl_container_ = make_ref<UIPanel>(owner);
  pnl_container_->set_size(native_resolution(Size(3800, 600)));
  controls().add(pnl_container_);
  img_info_ = make_ref<UIImage>(owner, StrView("spriteset/common-elements-1/InformationSign"), StrView(CACHE_STATIC));
  img_info_->set_position(native_resolution(Vector2(0, 300)));
  pnl_container_->controls().add(img_info_);
  cap_level_ = make_ref<UIValuedCaption>(owner, "LBL_LEVEL", 0, label_color, Color::white(), UICaption::CaptionStyle::GoldMedalInfo, 900.0f, false);
  cap_level_->set_position(native_resolution(Vector2(300, 100)));
  cap_level_->set_caption_alignment(UIValuedCaption::ValueAlignmentMode::Left);
  cap_level_->set_caption_spacing(50);
  cap_level_->animate_value = false;
  pnl_container_->controls().add(cap_level_);
  cap_gold_ = make_ref<UIValuedCaption>(owner, "LBL_GOLD_MEDAL_SCORE", 0, label_color, Color::white(), UICaption::CaptionStyle::GoldMedalInfo, 2300.0f, false);
  cap_gold_->set_position(native_resolution(Vector2(1100, 100)));
  cap_gold_->set_caption_alignment(UIValuedCaption::ValueAlignmentMode::Left);
  cap_gold_->set_caption_spacing(50);
  cap_gold_->animate_value = false;
  pnl_container_->controls().add(cap_gold_);
  on_screen_start.add(H::bind<UIGoldMedalInfoPanel, &UIGoldMedalInfoPanel::on_screen_start_handler>(this));
  set_size(pnl_container_->size());
  background_color = Color{0, 0, 0, 160};
  show_effect = make_ref<ColorEffect>(Color::transparent(), Color::white(), 0.1f, false);
  hide_effect = make_ref<ColorEffect>(Color::white(), Color::transparent(), 0.1f, false);
}

void UIGoldMedalInfoPanel::on_screen_start_handler(UIControl*) {
  Stage* st = Stage::current();
  if (!st) return;
  cap_level_->set_value(st->level_stage.stage_nr);
  String v = String::format("%s, %s", formater::format_level_time(st->level_stage.gold_medal_time).c_str(),
                            formater::format_level_score(st->level_stage.gold_medal_score).c_str());
  cap_gold_->set_value(StrView(v));
}

// --- UIStars ----------------------------------------------------------------------------------------

UIStars::UIStars(UIScreen* owner, i32 num_stars, i32 duration, i32 min, i32 max)
    : UIControl(owner), star_count_(num_stars), duration_(duration), duration_max_(max), duration_min_(min) {
  sprite_ = services().resources->sprite("spriteset/common-elements-1", "Star", CACHE_STATIC);
  set_accept_controller_input(false);
}

void UIStars::randomize(Star& s) {
  DotNetRandom& r = services().rand;
  s.position = Vector2((f32)r.next((i32)size().width), (f32)r.next((i32)size().height));
  s.scale = 0.4f + (f32)r.next(60) / 100.0f;
  s.speed = 0.8f + (f32)r.next(100) / 100.0f;
  s.fade_speed = 0.04f;
  s.color = Color{(u8)(128 + r.next(128)), (u8)(128 + r.next(128)), (u8)(128 + r.next(128)), 255};
  s.color_alpha = 1;
  s.decay_time = duration_min_ + r.next(duration_max_ - duration_min_);
  s.cur_decay_time = 0;
}

void UIStars::initialize() {
  stars_.clear();
  for (i32 i = 0; i < star_count_; ++i) {
    Star s;
    randomize(s);
    s.release_time = services().rand.next(2000);
    s.visible = false;
    stars_.push(s);
  }
  elapsed_duration_ = 0;
  duration_expired_ = false;
}

void UIStars::update(const BrainGameTime& t) {
  UIControl::update(t);
  i32 ms = t.elapsed_game().milliseconds();  // the integer Milliseconds component, as in the original
  if (elapsed_duration_ < duration_) elapsed_duration_ += ms;
  else duration_expired_ = true;
  for (Star& s : stars_) {
    if (s.visible) {
      s.position = s.position - Vector2(0, s.speed * ms);
      s.cur_decay_time += ms;
      if (s.cur_decay_time > s.decay_time) {  // fade out; the alpha compounds every update, as in the original
        s.color = Color{(u8)(i32)(s.color.r * s.color_alpha), (u8)(i32)(s.color.g * s.color_alpha),
                        (u8)(i32)(s.color.b * s.color_alpha), (u8)(i32)(s.color.a * s.color_alpha)};
        s.color_alpha -= s.fade_speed * ms / 1000.0f;
        if (s.color.a == 0) {
          randomize(s);
          s.visible = false;
        }
      }
    } else if (!duration_expired_) {
      s.cur_release_time += ms;
      if (s.cur_release_time >= s.release_time) {
        s.cur_release_time = s.release_time;  // recycled stars come back without a pause
        s.visible = true;
      }
    }
  }
}

void UIStars::draw() {
  UIControl::draw();
  if (!sprite_) return;
  Vector2 base = absolute_position_in_pixels();
  for (const Star& s : stars_)
    if (s.visible) sprite_->draw_scaled(sprite_batch(), units_to_pixels(s.position) + base, 0, 0, s.scale, s.scale, s.color);
}

// --- ThemeUnlockedScreen -----------------------------------------------------------------------------

static constexpr f32 THEME_UNLOCK_LINE_SPACING = 400;

void ThemeUnlockedScreen::on_load() {
  SnailsScreen::on_load();
  name = "ThemeUnlocked";
  background_image = nullptr;
  background_color = Color{0, 0, 0, 175};
  on_initialize_from_content.add(H::bind<ThemeUnlockedScreen, &ThemeUnlockedScreen::on_initialize_from_content_handler>(this));
  on_after_initialize_from_content.add(H::bind<ThemeUnlockedScreen, &ThemeUnlockedScreen::on_after_initialize_from_content_handler>(this));
  board_ = make_ref<UISnailsBoard>(this, UISnailsBoard::BoardType::LightWoodMedium);
  board_->name = "_board";
  board_->set_parent_alignment(align::Horizontaly);
  board_->on_show.add(H::bind<ThemeUnlockedScreen, &ThemeUnlockedScreen::board_on_show>(this));
  board_->set_size(Size(board_->size().width, 5800));
  controls().add(board_);
  title_ = make_ref<UISnailsMenuTitle>(this);
  title_->name = "_title";
  title_->set_text_resource_id("TITLE_THEME_UNLOCK");
  title_->set_board_size(UISnailsMenuTitle::TitleSize::Big);
  board_->controls().add(title_);
  img_theme_ = make_ref<UISnailsThemeIcon>(this);
  img_theme_->name = "_imgTheme";
  img_theme_->set_parent_alignment(align::Horizontaly);
  board_->controls().add(img_theme_);
  Array<String> help;
  language_manager::get_multi_string("LBL_THEME_UNLOCK_HELP", help);
  for (const String& line : help) {
    Ref<UICaption> c = make_ref<UICaption>(this, line, Color::white(), UICaption::CaptionStyle::NormalTextSmall);
    c->set_parent_alignment(align::Horizontaly);
    board_->controls().add(c);
    cap_help_.push(c);
  }
  btn_stage_sel_ = make_ref<UISnailsButton>(this, "BTN_STAGE_SELECTION", UISnailsButton::ButtonSizeType::Medium, InputBase::Back,
                                            H::bind<ThemeUnlockedScreen, &ThemeUnlockedScreen::btn_stage_sel>(this), false);
  btn_stage_sel_->name = "_btnStageSel";
  btn_stage_sel_->set_parent_alignment(align::Bottom);
  btn_stage_sel_->set_button_action(UISnailsButton::ButtonActionType::StageSelection);
  board_->controls().add(btn_stage_sel_);
  btn_proceed_ = make_ref<UISnailsButton>(this, "BTN_PROCEED", UISnailsButton::ButtonSizeType::Medium, InputBase::None,
                                          H::bind<ThemeUnlockedScreen, &ThemeUnlockedScreen::btn_proceed>(this), false);
  btn_proceed_->name = "_btnProceed";
  btn_proceed_->set_parent_alignment(align::Bottom);
  btn_proceed_->set_button_action(UISnailsButton::ButtonActionType::Next);
  board_->controls().add(btn_proceed_);
  stars_ = make_ref<UIStars>(this, 20, 2600, 500, 1000);
  stars_->name = "_stars";
  stars_->set_size(Size(board_->size().width, 500));
  board_->controls().add(stars_);
  unlock_sound_ = services().resources->sample(audio_tags::THEME_UNLOCKED, CACHE_TEMPORARY);
}

void ThemeUnlockedScreen::on_initialize_from_content_handler(UIControl*) {
  message_position_ = content_vector2("messagePosition", message_position_);
}

void ThemeUnlockedScreen::on_after_initialize_from_content_handler(UIControl*) {
  Vector2 p = message_position_;
  for (Ref<UICaption>& c : cap_help_) {
    c->set_position(p);
    p = p + Vector2(0, THEME_UNLOCK_LINE_SPACING);
  }
}

void ThemeUnlockedScreen::on_start() {
  SnailsScreen::on_start();
  disable_input();
  board_->set_visible(false);
  board_->show();
  ScreenGlobalCache& c = navigator()->global_cache;
  next_screen_ = (ScreenType)c.get_int(global_cache_keys::THEME_UNLOCK_NEXT_SCREEN, (i64)ScreenType::None);
  next_group_ = c.get_string(global_cache_keys::THEME_UNLOCK_NEXT_SCREEN_GROUP, StrView());
  opening_transition_ = Ref<Transition>(static_cast<Transition*>(c.get_object(global_cache_keys::THEME_UNLOCK_OPEN_TRANSITION)));
  unlocked_theme_ = (ThemeType)c.get_int(global_cache_keys::THEME_UNLOCK_UNLOCKED_THEME, (i64)ThemeType::None);
  if (next_screen_ == ScreenType::ThemeSelection) {
    btn_stage_sel_->set_visible(false);
    btn_proceed_->set_parent_alignment(align::Horizontaly | align::Bottom);
  } else {
    btn_stage_sel_->set_visible(true);
    btn_proceed_->set_parent_alignment(align::Bottom);
  }
  if (unlocked_theme_ != ThemeType::None) {
    img_theme_->set_theme(unlocked_theme_);
    for (Ref<UICaption>& cap : cap_help_) cap->set_blend_color(colors::ThemeCaptions[(i32)unlocked_theme_]);
  }
  stars_->initialize();
  disable_input();
  switch (unlocked_theme_) {
    case ThemeType::ThemeB: notify(achievements_type::UnlockEgyptTheme); break;
    case ThemeType::ThemeC: notify(achievements_type::UnlockGraveyardTheme); break;
    case ThemeType::ThemeD: notify(achievements_type::UnlockGoldminesTheme); break;
    default: break;
  }
  if (unlock_sound_) unlock_sound_->play();
}

void ThemeUnlockedScreen::btn_proceed(UIControl*) {
  disable_input();
  navigator()->global_cache.set_bool(global_cache_keys::AUTO_SELECT_STAGE, false);
  navigate_to(next_group_, screen_type_name(next_screen_), ScreenTransitions::leafs_closing, opening_transition_);
}

void ThemeUnlockedScreen::btn_stage_sel(UIControl*) {
  disable_input();
  navigator()->global_cache.set_bool(global_cache_keys::AUTO_SELECT_STAGE, false);  // show the theme icons, with the new one
  navigate_to("MainMenu", screen_type_name(ScreenType::ThemeSelection), ScreenTransitions::leafs_closing,
              ScreenTransitions::leafs_opening);
}

void ThemeUnlockedScreen::board_on_show(UIControl*) {
  enable_input();
  btn_proceed_->focus();
}

// --- StageCompletedScreen ----------------------------------------------------------------------------

void StageCompletedScreen::on_load() {
  SnailsScreen::on_load();
  background_image = nullptr;
  name = "StageCompleted";
  on_initialize_from_content.add(H::bind<StageCompletedScreen, &StageCompletedScreen::on_initialize_from_content_handler>(this));
  on_after_initialize_from_content.add(H::bind<StageCompletedScreen, &StageCompletedScreen::on_after_initialize_from_content_handler>(this));
  leafs_board_ = make_ref<UISnailsBoard>(this, UISnailsBoard::BoardType::LeafsMedium);
  leafs_board_->name = "_leafsBoard";
  controls().add(leafs_board_);
  board_ = make_ref<UISnailsBoard>(this, UISnailsBoard::BoardType::LightWoodMedium);
  board_->name = "_board";
  board_->set_parent_alignment(align::Horizontaly);
  board_->on_show.add(H::bind<StageCompletedScreen, &StageCompletedScreen::board_on_show>(this));
  leafs_board_->controls().add(board_);
  title_ = make_ref<UISnailsMenuTitle>(this);
  title_->name = "_title";
  title_->set_text_resource_id("TITLE_STAGE_COMPLETED");
  title_->set_board_size(UISnailsMenuTitle::TitleSize::Big);
  board_->controls().add(title_);
  auto caption = [&](Ref<UIValuedCaption>& c, const char* text, Color color, const char* nm) {
    c = make_ref<UIValuedCaption>(this, text, 0, color, color, UICaption::CaptionStyle::StageCompletedCaptions, 0.0f, true);
    if (nm) c->name = nm;
    c->mode = UIValuedCaption::CaptionMode::Simple;
    c->on_show.add(H::bind<StageCompletedScreen, &StageCompletedScreen::captions_on_show>(this));
    board_->controls().add(c);
  };
  caption(cap_snails_delivered_, "LBL_STAGE_COMPL_SNAILS_DELIVERED", colors::StageCompletedCaptions, "_capSnailsDelivered");
  caption(cap_time_taken_, "LBL_STAGE_COMPL_TIME_TAKEN", colors::StageCompletedCaptions, nullptr);
  cap_time_taken_->set_value(TimeSpan{0});
  caption(cap_snails_bonus_, "LBL_STAGE_COMPL_SNAILS_BONUS", colors::StageCompletedBonusCaptions, nullptr);
  caption(cap_time_bonus_, "LBL_STAGE_COMPL_TIME_BONUS", colors::StageCompletedBonusCaptions, nullptr);
  cap_time_bonus_->set_value(TimeSpan{0});
  caption(cap_coins_bonus_, "LBL_STAGE_COMPL_COIN_BONUS", colors::StageCompletedBonusCaptions, nullptr);
  caption(cap_total_points_, "LBL_STAGE_COMPL_TOTAL_POINTS", colors::StageCompletedBonusCaptions, nullptr);
  tmr_show_captions_ = make_ref<UITimer>(this, 600.0, false);
  tmr_show_captions_->on_timer.add(H::bind<StageCompletedScreen, &StageCompletedScreen::tmr_show_captions_on_timer>(this));
  controls().add(tmr_show_captions_);
  btn_quit_ = make_ref<UISnailsButton>(this, "BTN_STAGE_SELECTION", UISnailsButton::ButtonSizeType::Medium, InputBase::Back,
                                       H::bind<StageCompletedScreen, &StageCompletedScreen::btn_back>(this), true);
  btn_quit_->name = "_btnQuit";
  btn_quit_->set_parent_alignment(align::Bottom);
  btn_quit_->set_position(Vector2(0, 0));
  btn_quit_->set_button_action(UISnailsButton::ButtonActionType::StageSelection);
  board_->controls().add(btn_quit_);
  btn_again_ = make_ref<UISnailsButton>(this, "BTN_PLAY_AGAIN", UISnailsButton::ButtonSizeType::Medium, InputBase::None,
                                        H::bind<StageCompletedScreen, &StageCompletedScreen::btn_again>(this), true);
  btn_again_->name = "_btnAgain";
  btn_again_->set_parent_alignment(align::Bottom);
  btn_again_->set_position(Vector2(1300, 0));
  btn_again_->set_button_action(UISnailsButton::ButtonActionType::Retry);
  board_->controls().add(btn_again_);
  btn_next_ = make_ref<UISnailsButton>(this, "BTN_NEXT_STAGE", UISnailsButton::ButtonSizeType::Medium, InputBase::None,
                                       H::bind<StageCompletedScreen, &StageCompletedScreen::btn_next>(this), true);
  btn_next_->name = "_btnNext";
  btn_next_->set_parent_alignment(align::Bottom);
  btn_next_->set_position(Vector2(2600, 0));
  btn_next_->set_button_action(UISnailsButton::ButtonActionType::Next);
  board_->controls().add(btn_next_);
  medal_ = make_ref<UISnailsMedal>(this, MedalType::None);
  medal_->name = "_medal";
  medal_->on_show.add(H::bind<StageCompletedScreen, &StageCompletedScreen::medal_on_show>(this));
  board_->controls().add(medal_);
  // The original never added the highscore image to the controls, so it never showed; kept that way.
  img_highscore_ = make_ref<UIImage>(this, StrView("spriteset/common-elements-1/NewHighscore"), StrView(CACHE_STATIC));
  img_highscore_->name = "_imgHighscore";
  img_highscore_->set_position(Vector2(2630, 3650));
  gold_medal_sound_ = services().resources->sample(audio_tags::GOLD_MEDAL, CACHE_STATIC);
  tictic_sound_ = services().resources->sample(audio_tags::STAGE_COMPLETE_TICTIC, CACHE_TEMPORARY);
  with_blur_effect = true;
  // The original added this handler on every OnStart, so it ran once more per visit; added once here.
  on_blur_effect_ended.add(H0::bind<StageCompletedScreen, &StageCompletedScreen::on_blur_effect_ended_handler>(this));
}

StageCompletedScreen::CaptionList StageCompletedScreen::all_captions() const {
  return CaptionList{{cap_snails_delivered_.get(), cap_time_taken_.get(), cap_snails_bonus_.get(), cap_time_bonus_.get(),
                      cap_coins_bonus_.get(), cap_total_points_.get()}};
}

void StageCompletedScreen::on_initialize_from_content_handler(UIControl*) {
  top_margin_ = content_float("topMargin", top_margin_);
  line_spacing_ = content_float("lineSpacing", line_spacing_);
  section_spacing_ = content_float("sectionSpacing", section_spacing_);
  caption_width_ = content_float("captionWidth", caption_width_);
  caption_left_margin_ = content_float("captionLeftMargin", caption_left_margin_);
}

void StageCompletedScreen::on_after_initialize_from_content_handler(UIControl*) {
  cap_snails_delivered_->set_position(Vector2(caption_left_margin_, top_margin_));
  cap_time_taken_->set_position(cap_snails_delivered_->position() + Vector2(0, line_spacing_));
  cap_snails_bonus_->set_position(cap_time_taken_->position() + Vector2(0, section_spacing_));
  cap_time_bonus_->set_position(cap_snails_bonus_->position() + Vector2(0, line_spacing_));
  cap_coins_bonus_->set_position(cap_time_bonus_->position() + Vector2(0, line_spacing_));
  cap_total_points_->set_position(cap_coins_bonus_->position() + Vector2(0, section_spacing_));
  for (UIValuedCaption* c : all_captions())
    c->set_width(caption_width_);
}

void StageCompletedScreen::on_start() {
  SnailsScreen::on_start();
  if (services().music) services().music->fade_music(0, audio_tags::MUSIC_FADE_MSECONDS);
  next_stage_ = nullptr;
  profile_stats_update();
  disable_input();
  for (UIValuedCaption* c : all_captions())
    c->set_visible(false);
  leafs_board_->set_visible(false);
  caption_idx_ = 0;
  tmr_show_captions_->enabled = false;
  medal_->set_visible(false);
  medal_->reset();
  state_ = ScreenState::Bluring;
  Stage* st = Stage::current();
  const StageStats& s = st->stats;
  if (st->level_stage.goal == GoalType::SnailKiller) {
    cap_snails_delivered_->set_value(s.num_snails_dead());
    cap_snails_delivered_->set_text(language_manager::get_string("LBL_STAGE_COMPL_SNAILS_KILLED"));
  } else {
    cap_snails_delivered_->set_value(s.num_snails_safe());
    cap_snails_delivered_->set_text(language_manager::get_string("LBL_STAGE_COMPL_SNAILS_DELIVERED"));
  }
  cap_time_taken_->set_value(s.time_taken);
  cap_snails_bonus_->set_value(s.snails_delivered_points_won);
  cap_time_bonus_->set_value(s.time_points_won);
  cap_coins_bonus_->set_value(s.coin_points_won);
  cap_total_points_->set_value(s.total_score);
  medal_->set_face(s.medal_won);
  img_highscore_->set_visible(false);
  if (Cursor* c = services().cursor) c->set_cursor(game_cursors::Default);
  btn_again_->set_visible(false);
  btn_next_->set_visible(false);
  btn_quit_->set_visible(false);
  if (tictic_sound_) tictic_sound_->play(true);
}

void StageCompletedScreen::on_update(const BrainGameTime& t) {
  SnailsScreen::on_update(t);
  if (gold_medal_sound_) gold_medal_sound_->fade_update(t);
  if (state_ == ScreenState::ShowingLabels && input()->has(InputBase::Accept)) {
    tmr_show_captions_->enabled = false;
      for (UIValuedCaption* c : all_captions())
      c->quick_show();
    state_ = ScreenState::ShowLabelsSkipped;
    accept_controller_input_ = true;
  }
}

void StageCompletedScreen::fade_samples() {
  if (gold_medal_sound_) gold_medal_sound_->fade_out(TimeSpan::from_ms(1000));
}

void StageCompletedScreen::set_unlocked_theme(ThemeType t) {
  unlocked_theme_ = t;
  navigator()->global_cache.set_int(global_cache_keys::THEME_UNLOCK_UNLOCKED_THEME, (i64)t);
}

void StageCompletedScreen::show_theme_unlocked(StrView group, ScreenType next, Ref<Transition> opening) {
  ScreenGlobalCache& c = navigator()->global_cache;
  c.set_string(global_cache_keys::THEME_UNLOCK_NEXT_SCREEN_GROUP, group);
  c.set_int(global_cache_keys::THEME_UNLOCK_NEXT_SCREEN, (i64)next);
  c.set_object(global_cache_keys::THEME_UNLOCK_OPEN_TRANSITION, Ref<RefCounted>(opening.get()));
  pop_up(screen_type_name(ScreenType::ThemeUnlocked), false);
}

void StageCompletedScreen::btn_again(UIControl*) {
  fade_samples();
  if (unlocked_theme_ != ThemeType::None) {
    show_theme_unlocked("InGame", ScreenType::StageStart, Ref<Transition>());
    return;
  }
  ScreenGlobalCache& c = navigator()->global_cache;
  c.set_bool(global_cache_keys::SHOW_TIP_ON_LOADING, false);
  c.set_int(global_cache_keys::STAGE_START_SCREEN_CALLER, (i64)ScreenType::StageCompleted);
  navigate_to(screen_type_name(ScreenType::StageStart), ScreenTransitions::leafs_closing, Ref<Transition>());
}

void StageCompletedScreen::btn_back(UIControl*) {
  fade_samples();
  if (unlocked_theme_ != ThemeType::None) {
    show_theme_unlocked("MainMenu", ScreenType::ThemeSelection, ScreenTransitions::leafs_opening);
    return;
  }
  navigator()->global_cache.set_bool(global_cache_keys::AUTO_SELECT_STAGE, true);
  navigate_to("MainMenu", screen_type_name(ScreenType::ThemeSelection), ScreenTransitions::leafs_closing,
              ScreenTransitions::leafs_opening);
}

void StageCompletedScreen::btn_next(UIControl*) {
  fade_samples();
  if (allow_next_stage_ && next_stage_) {
    Levels::current_level_stage = next_stage_;  // SELECTED_STAGE_INFO
    ScreenGlobalCache& c = navigator()->global_cache;
    c.set_bool(global_cache_keys::STAGE_START_SHOW_STAGE_INFO, false);
    c.set_bool(global_cache_keys::STAGE_START_SHOW_XBOX_HELP, false);
    c.set_bool(global_cache_keys::SHOW_TIP_ON_LOADING, true);
    c.set_int(global_cache_keys::STAGE_START_SCREEN_CALLER, (i64)ScreenType::StageCompleted);
    if (unlocked_theme_ != ThemeType::None) show_theme_unlocked("InGame", ScreenType::StageStart, Ref<Transition>());
    else navigate_to(screen_type_name(ScreenType::StageStart), ScreenTransitions::leafs_closing, Ref<Transition>());
  } else {
    navigate_to_purchase();
  }
}

void StageCompletedScreen::captions_on_show(UIControl*) {
  if (state_ == ScreenState::ShowLabelsSkipped) {
    if (!medal_->visible()) show_medal();
  } else if (state_ == ScreenState::ShowingLabels) {
    tmr_show_captions_->reset();
    tmr_show_captions_->enabled = true;
  }
}

void StageCompletedScreen::on_blur_effect_ended_handler() {
  leafs_board_->show();
  state_ = ScreenState::ShowingBoard;
}

void StageCompletedScreen::tmr_show_captions_on_timer(UIControl*) {
  switch (caption_idx_++) {
    case 0: cap_snails_delivered_->show(); break;
    case 1: cap_time_taken_->show(); break;
    case 2: cap_snails_bonus_->show(); break;
    case 3: cap_time_bonus_->show(); break;
    case 4: cap_coins_bonus_->show(); break;
    case 5: cap_total_points_->show(); break;
    case 6:
      if (!medal_->visible()) show_medal();
      break;
    default: break;
  }
}

void StageCompletedScreen::board_on_show(UIControl*) {
  state_ = ScreenState::ShowingLabels;
  tmr_show_captions_->reset();
  tmr_show_captions_->enabled = true;
}

void StageCompletedScreen::profile_stats_update() {
  set_unlocked_theme(ThemeType::None);
  PlayerProfile* p = current_profile();
  if (!p) return;
  Stage* st = Stage::current();
  Levels* levels = Levels::current();
  const StageStats& s = st->stats;
  // GetNextStageInfo: the next stage number, wrapping to the next theme (and from the last theme to the first).
  const LevelStage* next = nullptr;
  if (!st->level_stage.is_custom_stage && levels) {
    i32 nr = Levels::current_stage_nr + 1;
    i32 theme = (i32)Levels::current_theme;
    if (nr > Levels::MAX_NUMBER_STAGES_PER_THEME) {
      nr = 1;
      theme = theme + 1 > (i32)ThemeType::ThemeD ? (i32)ThemeType::ThemeA : theme + 1;
    }
    next = levels->find_stage_info((ThemeType)theme, nr);
  }
  if (next && !next->is_custom_stage) {
    if (!is_trial() || next->available_in_demo) {
      p->last_played_stage_nr = next->stage_nr;
      p->last_played_theme = next->theme_id;
    } else {  // the next one is locked: keep the current one
      p->last_played_stage_nr = st->level_stage.stage_nr;
      p->last_played_theme = st->level_stage.theme_id;
    }
  }
  PlayerStats& ps = p->player_stats;
  bool b = ps.is_theme_unlocked(ThemeType::ThemeB), c = ps.is_theme_unlocked(ThemeType::ThemeC),
       d = ps.is_theme_unlocked(ThemeType::ThemeD);
  if (PlayerStageStats* stage_stats = ps.get_stage_stats(st->level_stage.stage_id)) {
    stage_stats->times_played++;
    if (s.num_snails_safe() > stage_stats->num_snails_safe) stage_stats->num_snails_safe = s.num_snails_safe();
    // The Steam release: the first stage of Wild Nature, instead of escorting every snail of a stage.
    if (st->level_stage.theme_id == ThemeType::ThemeA && st->level_stage.stage_nr == 1)
      notify(achievements_type::SuccessfullyCompleteFirstLevel);
    if (s.num_gold_coins > stage_stats->num_gold_coins) stage_stats->num_gold_coins = s.num_gold_coins;
    if (s.num_silver_coins > stage_stats->num_silver_coins) stage_stats->num_silver_coins = s.num_silver_coins;
    if (s.num_bronze_coins > stage_stats->num_bronze_coins) stage_stats->num_bronze_coins = s.num_bronze_coins;
    has_highscore_ = false;
    if (s.total_score >= stage_stats->highscore) {
      stage_stats->highscore = s.total_score;
      has_highscore_ = true;
      stage_stats->completion_time = s.time_taken;
    }
    if ((i32)s.medal_won > (i32)stage_stats->medal) stage_stats->medal = s.medal_won;
  }
  next_stage_ = ps.unlock_next_stage(&st->level_stage, true);
  if (next_stage_) {
    navigator()->global_cache.set_bool(global_cache_keys::NEXT_STAGE_AVAILABLE, true);
    set_unlocked_theme(check_if_theme_unlocked(b, c, d));
    if (unlocked_theme_ != ThemeType::None) ps.unlock_first_stage(unlocked_theme_);
    allow_next_stage_ = true;
  } else {
    allow_next_stage_ = false;
  }
  if (ps.clear_stages_for_theme(Levels::current_theme) == Levels::MAX_NUMBER_STAGES_PER_THEME) {
    switch (Levels::current_theme) {
      case ThemeType::ThemeA: notify(achievements_type::ClearAllWildNatureStages); break;
      case ThemeType::ThemeB: notify(achievements_type::ClearAllEgyptStages); break;
      case ThemeType::ThemeC: notify(achievements_type::ClearAllGraveyardStages); break;
      case ThemeType::ThemeD: notify(achievements_type::ClearAllGoldminesStages); break;
      default: break;
    }
  }
  // The bronze and silver medal checks were disabled in the Steam release (no such Steam achievements).
  if (ps.is_all_medals_get(MedalType::Gold)) notify(achievements_type::GetAllGoldMedals);
  save_profiles();
}

ThemeType StageCompletedScreen::check_if_theme_unlocked(bool b, bool c, bool d) const {
  PlayerProfile* p = current_profile();
  if (!p) return ThemeType::None;
  const PlayerStats& ps = p->player_stats;
  if (!b && ps.is_theme_unlocked(ThemeType::ThemeB)) return ThemeType::ThemeB;
  if (!c && ps.is_theme_unlocked(ThemeType::ThemeC)) return ThemeType::ThemeC;
  if (!d && ps.is_theme_unlocked(ThemeType::ThemeD)) return ThemeType::ThemeD;
  return ThemeType::None;
}

void StageCompletedScreen::show_labels_ended() {
  enable_input();
  instruction_bar()->hide_all_labels();
  instruction_bar()->show_label(LabelAction::StartNextStage);
  instruction_bar()->show_label(LabelAction::Quit);
  board_->focus();
  state_ = ScreenState::Idle;
  btn_again_->show();
  if (allow_next_stage_ || settings().with_app_store) btn_next_->show();
  btn_quit_->show();
  if (btn_next_->visible()) btn_next_->focus();
  else btn_quit_->focus();
  if (tictic_sound_) tictic_sound_->stop();
}

void StageCompletedScreen::show_medal() {
  if (medal_->face() != MedalType::None) {
    medal_->show();
    if (medal_->face() == MedalType::Gold && gold_medal_sound_) gold_medal_sound_->play();
  } else {  // no medal: its OnShow would never call ShowLabelsEnded
    show_labels_ended();
  }
}

// --- MissionFailedScreen -----------------------------------------------------------------------------

void MissionFailedScreen::on_load() {
  SnailsScreen::on_load();
  name = "MissionFailed";
  on_initialize_from_content.add(H::bind<MissionFailedScreen, &MissionFailedScreen::on_initialize_from_content_handler>(this));
  on_after_initialize_from_content.add(H::bind<MissionFailedScreen, &MissionFailedScreen::on_after_initialize_from_content_handler>(this));
  leafs_board_ = make_ref<UISnailsBoard>(this, UISnailsBoard::BoardType::LeafsMedium);
  leafs_board_->name = "_leafsBoard";
  leafs_board_->set_parent_alignment(align::Horizontaly);
  leafs_board_->set_size(Size(leafs_board_->size().width, leafs_board_->size().height + 900));  // the buttons must be inside
  controls().add(leafs_board_);
  board_ = make_ref<UISnailsBoard>(this, UISnailsBoard::BoardType::LightWoodMedium);
  board_->name = "_board";
  board_->set_parent_alignment(align::Horizontaly);
  board_->on_show.add(H::bind<MissionFailedScreen, &MissionFailedScreen::board_on_show>(this));
  board_->set_size(Size(board_->size().width, board_->size().height + 1500));
  leafs_board_->controls().add(board_);
  title_ = make_ref<UISnailsMenuTitle>(this);
  title_->name = "_title";
  title_->set_text_resource_id("TITLE_MISSION_FAILED");
  title_->set_board_size(UISnailsMenuTitle::TitleSize::Big);
  board_->controls().add(title_);
  fail_stamp_ = make_ref<UISnailStamp>(this, StrView("spriteset/common-elements-1/Fail"), StrView(CACHE_STATIC));
  fail_stamp_->name = "_failStamp";
  fail_stamp_->set_position(Vector2(800, 3000));
  fail_stamp_->on_show.add(H::bind<MissionFailedScreen, &MissionFailedScreen::fail_stamp_on_show>(this));
  fail_stamp_->set_blend_color(Color{180, 180, 180, 180});
  board_->controls().add(fail_stamp_);
  for (i32 i = 0; i < REASON_LINES_COUNT; ++i) {
    cap_reason_lines_[i] = make_ref<UICaption>(this, StrView(), colors::MissionFailedCaptions, UICaption::CaptionStyle::MissionFailedCaptions);
    cap_reason_lines_[i]->set_parent_alignment(align::Horizontaly);
    board_->controls().add(cap_reason_lines_[i]);
  }
  btn_quit_ = make_ref<UISnailsButton>(this, "BTN_STAGE_SELECTION", UISnailsButton::ButtonSizeType::Medium, InputBase::Back,
                                       H::bind<MissionFailedScreen, &MissionFailedScreen::btn_back>(this), true);
  btn_quit_->name = "_btnQuit";
  btn_quit_->set_parent_alignment(align::Bottom);
  btn_quit_->set_button_action(UISnailsButton::ButtonActionType::StageSelection);
  board_->controls().add(btn_quit_);
  btn_again_ = make_ref<UISnailsButton>(this, "BTN_RETRY", UISnailsButton::ButtonSizeType::Medium, InputBase::None,
                                        H::bind<MissionFailedScreen, &MissionFailedScreen::btn_again>(this), true);
  btn_again_->name = "_btnAgain";
  btn_again_->set_parent_alignment(align::Bottom);
  btn_again_->set_button_action(UISnailsButton::ButtonActionType::Retry);
  board_->controls().add(btn_again_);
  failed_sample_ = services().resources->sample(audio_tags::MISSION_FAILED, CACHE_STATIC);
  with_blur_effect = true;
  on_blur_effect_ended.add(H0::bind<MissionFailedScreen, &MissionFailedScreen::on_blur_effect_ended_handler>(this));
}

void MissionFailedScreen::on_initialize_from_content_handler(UIControl*) {
  line_spacing_ = content_float("lineSpacing", line_spacing_);
  message_position_ = content_vector2("messagePosition", message_position_);
}

void MissionFailedScreen::on_after_initialize_from_content_handler(UIControl*) {
  Vector2 p = message_position_;
  for (i32 i = 0; i < REASON_LINES_COUNT; ++i) {
    cap_reason_lines_[i]->set_position(p);
    p = p + Vector2(0, line_spacing_);
  }
}

void MissionFailedScreen::fail_stamp_on_show(UIControl*) {
  enable_input();
  instruction_bar()->hide_all_labels();
  instruction_bar()->show_label(LabelAction::Quit);
  instruction_bar()->show_label(LabelAction::Retry);
  btn_again_->focus();
}

void MissionFailedScreen::on_start() {
  SnailsScreen::on_start();
  if (services().music) services().music->fade_music(0, audio_tags::MUSIC_FADE_MSECONDS);
  disable_input();
  if (failed_sample_) failed_sample_->play();
  auto reason = (Stage::MissionFailedReasonType)navigator()->global_cache.get_int(global_cache_keys::MISSION_FAILED_REASON, 0);
  const char* id = "MISSION_FAILED_INCOMPLETE";
  switch (reason) {
    case Stage::MissionFailedReasonType::NotEnoughSnails: id = "MISSION_FAILED_NOT_ENOUGH_SNAILS"; break;
    case Stage::MissionFailedReasonType::TimeExpired: id = "MISSION_FAILED_TIME_EXPIRED"; break;
    case Stage::MissionFailedReasonType::KingIsDead: id = "MISSION_FAILED_KING_DEAD"; break;
    default: break;
  }
  Array<String> msg;
  language_manager::get_multi_string(id, msg);
  for (u32 i = 0; i < msg.size() && i < (u32)REASON_LINES_COUNT; ++i) cap_reason_lines_[i]->set_text(msg[i]);
  leafs_board_->set_visible(false);
  fail_stamp_->set_visible(false);
}

void MissionFailedScreen::btn_back(UIControl*) {
  disable_input();
  navigator()->global_cache.set_bool(global_cache_keys::AUTO_SELECT_STAGE, true);
  navigate_to("MainMenu", screen_type_name(ScreenType::ThemeSelection), ScreenTransitions::leafs_closing,
              ScreenTransitions::leafs_opening);
}

void MissionFailedScreen::btn_again(UIControl*) {
  disable_input();
  ScreenGlobalCache& c = navigator()->global_cache;
  c.set_bool(global_cache_keys::SHOW_TIP_ON_LOADING, false);
  c.set_bool(global_cache_keys::STAGE_START_SHOW_STAGE_INFO, false);
  c.set_bool(global_cache_keys::STAGE_START_SHOW_XBOX_HELP, false);
  c.set_int(global_cache_keys::STAGE_START_SCREEN_CALLER, (i64)ScreenType::MissionFailed);
  navigate_to(screen_type_name(ScreenType::StageStart), ScreenTransitions::leafs_closing, Ref<Transition>());
}

// --- InGameOptionsScreen -----------------------------------------------------------------------------

void InGameOptionsScreen::on_load() {
  SnailsScreen::on_load();
  background_image = nullptr;
  name = "InGameOptions";
  board_ = make_ref<UISnailsBoard>(this, UISnailsBoard::BoardType::LeafsMedium);
  board_->name = "_board";
  board_->set_parent_alignment(align::Horizontaly);
  board_->on_show.add(H::bind<InGameOptionsScreen, &InGameOptionsScreen::board_on_show>(this));
  board_->on_hide.add(H::bind<InGameOptionsScreen, &InGameOptionsScreen::board_on_hide>(this));
  board_->on_hide_begin.add(H::bind<InGameOptionsScreen, &InGameOptionsScreen::board_on_hide_begin>(this));
  controls().add(board_);
  pnl_menu_ = make_ref<UIPanel>(this);
  pnl_menu_->name = "_pnlMenu";
  pnl_menu_->set_size(Size(3000, 4300));
  board_->controls().add(pnl_menu_);

  mnu_main_ = make_ref<UISnailsMenu>(this);
  mnu_main_->set_size(Size(3000, 3800));
  mnu_main_->set_text_resource_id("MNU_GAME_PAUSED");
  mnu_main_->set_parent_alignment(align::HorizontalyVertically);
  mnu_main_->on_menu_shown.add(H::bind<InGameOptionsScreen, &InGameOptionsScreen::main_on_shown>(this));
  mnu_main_->on_item_selected_begin.add(H::bind<InGameOptionsScreen, &InGameOptionsScreen::disable_input_handler>(this));
  pnl_menu_->controls().add(mnu_main_);
  if (settings().show_continue_option)
    itm_resume_game_ = mnu_main_->add_menu_item("MNU_ITEM_RESUME_GAME", H::bind<InGameOptionsScreen, &InGameOptionsScreen::menu_on_return_to_game>(this),
                                                InputBase::Back, false);
  mnu_main_->add_menu_item("MNU_ITEM_OPTIONS", H::bind<InGameOptionsScreen, &InGameOptionsScreen::menu_on_options>(this), 0);
  mnu_main_->add_menu_item("MNU_ITEM_QUIT_STAGE", H::bind<InGameOptionsScreen, &InGameOptionsScreen::menu_on_quit_stage>(this), 0,
                           settings().show_confirmation_menus);

  mnu_confirm_ = make_ref<UISnailsMenu>(this);
  mnu_confirm_->name = "_mnuConfirm";
  mnu_confirm_->set_parent_alignment(align::HorizontalyVertically);
  mnu_confirm_->set_size(Size(3000, 3800));
  mnu_confirm_->set_title_size(UISnailsMenuTitle::TitleSize::Big);
  mnu_confirm_->set_visible(false);
  mnu_confirm_->set_text_resource_id("MNU_CONFIRM_QUIT_STAGE");
  mnu_confirm_->default_item_index = 1;
  mnu_confirm_->on_menu_shown.add(H::bind<InGameOptionsScreen, &InGameOptionsScreen::confirm_on_shown>(this));
  mnu_confirm_->on_item_selected_begin.add(H::bind<InGameOptionsScreen, &InGameOptionsScreen::disable_input_handler>(this));
  pnl_menu_->controls().add(mnu_confirm_);
  mnu_confirm_->add_menu_item("MNU_ITEM_YES", H::bind<InGameOptionsScreen, &InGameOptionsScreen::confirm_on_yes>(this), 0, false);
  mnu_confirm_->add_menu_item("MNU_ITEM_NO", H::bind<InGameOptionsScreen, &InGameOptionsScreen::confirm_on_no>(this), InputBase::Back);

  mnu_options_ = make_ref<UISnailsMenu>(this);
  mnu_options_->name = "_mnuOptions";
  mnu_options_->set_parent_alignment(align::HorizontalyVertically);
  mnu_options_->set_size(Size(3000, 3800));
  mnu_options_->set_text_resource_id("MNU_ITEM_OPTIONS");
  mnu_options_->default_item_index = 0;
  mnu_options_->item_size = UISnailsMenu::MenuItemSize::Medium;
  mnu_options_->on_menu_shown.add(H::bind<InGameOptionsScreen, &InGameOptionsScreen::options_on_shown>(this));
  mnu_options_->on_item_selected_begin.add(H::bind<InGameOptionsScreen, &InGameOptionsScreen::disable_input_handler>(this));
  mnu_options_->on_back_pressed.add(H::bind<InGameOptionsScreen, &InGameOptionsScreen::options_on_back_to_main>(this));
  mnu_options_->set_with_back_button(true);
  pnl_menu_->controls().add(mnu_options_);
  mnu_options_->add_menu_item("MNU_ITEM_SOUND_SETTINGS", H::bind<InGameOptionsScreen, &InGameOptionsScreen::options_on_sound_settings>(this), 0);
  if (settings().allow_toggle_full_screen)
    itm_toggle_fullscreen_ = mnu_options_->add_menu_item(StrView(), H::bind<InGameOptionsScreen, &InGameOptionsScreen::options_on_toggle_fullscreen>(this), 0, false);
  mnu_options_->add_menu_item("MNU_ITEM_HOW_TO_PLAY", H::bind<InGameOptionsScreen, &InGameOptionsScreen::options_on_how_to_play>(this), 0, false);

  game_title_ = make_ref<UISnailsTitle>(this);
  game_title_->set_position(Vector2(0, 500));
  game_title_->set_parent_alignment(align::Horizontaly);
  game_title_->set_mode(UISnailsTitle::TitleMode::Log);
  if (settings().show_game_title_in_pause) controls().add(game_title_);
  mnu_sound_settings_ = make_ref<UISoundMenu>(this);
  mnu_sound_settings_->name = "_mnuSoundSettings";
  mnu_sound_settings_->on_hide.add(H::bind<InGameOptionsScreen, &InGameOptionsScreen::sound_on_hide>(this));
  mnu_sound_settings_->on_show.add(H::bind<InGameOptionsScreen, &InGameOptionsScreen::sound_on_show>(this));
  mnu_sound_settings_->set_parent_alignment(align::HorizontalyVertically);
  mnu_sound_settings_->stop_play_music = true;
  pnl_menu_->controls().add(mnu_sound_settings_);
  gold_medal_panel_ = make_ref<UIGoldMedalInfoPanel>(this);
  gold_medal_panel_->name = "_goldMedalPanel";
  gold_medal_panel_->set_parent_alignment(align::Horizontaly | align::Bottom);
  controls().add(gold_medal_panel_);
  // UICloseButton: only added when the game title is not shown in the pause menu (not on desktop).
  on_popup_closed.add(H::bind<InGameOptionsScreen, &InGameOptionsScreen::on_popup_closed_handler>(this));
  on_blur_effect_fade_ended.add(H0::bind<InGameOptionsScreen, &InGameOptionsScreen::on_blur_effect_fade_ended_handler>(this));
  on_blur_effect_ended.add(H0::bind<InGameOptionsScreen, &InGameOptionsScreen::on_blur_effect_ended_handler>(this));
  with_blur_effect = true;
}

void InGameOptionsScreen::on_start() {
  SnailsScreen::on_start();
  save_profiles();
  disable_input();
  game_title_->set_visible(false);
  board_->set_visible(false);
  mnu_main_->set_visible(false);
  mnu_options_->set_visible(false);
  mnu_confirm_->set_visible(false);
  state_ = ScreenState::Idle;
  set_toggle_screen_mode_menu_item_name();
  if (Cursor* c = services().cursor) c->set_cursor(game_cursors::Default);
  mnu_sound_settings_->set_visible(false);
  gold_medal_panel_->set_visible(false);
  game_title_->with_shake = false;
  music_active_when_opened_ = services().music && services().music->is_music_active();
}

void InGameOptionsScreen::on_update(const BrainGameTime& t) {
  SnailsScreen::on_update(t);
  if (state_ != ScreenState::SoundToggle) return;
  if (settings().use_gamepad && !settings().use_mouse) {
    if (input()->has(InputBase::Back) || input()->has(InputBase::Accept)) disable_input();
  } else if (input()->has(InputBase::Back)) {
    disable_input();
  }
}

void InGameOptionsScreen::on_blur_effect_fade_ended_handler() {
  close();
  if (Stage* st = Stage::current()) st->resume_game();
}

void InGameOptionsScreen::on_blur_effect_ended_handler() {
  game_title_->show();
  board_->show();
}

void InGameOptionsScreen::board_on_show(UIControl*) {
  state_ = ScreenState::Idle;
  mnu_main_->show();
  gold_medal_panel_->show();
}

void InGameOptionsScreen::main_on_shown(UIControl*) {
  enable_input();
  if (cursor_mode == CursorMode::SnapToControl && itm_resume_game_) itm_resume_game_->focus();
}

void InGameOptionsScreen::menu_on_options(UIControl*) {
  disable_input();
  mnu_options_->show();
}

void InGameOptionsScreen::menu_on_quit_stage(UIControl*) {
  disable_input();
  if (settings().show_confirmation_menus) {
    state_ = ScreenState::BackToStageSelConfirmation;
    mnu_confirm_->set_text_resource_id("MNU_CONFIRM_QUIT_STAGE");
    mnu_confirm_->set_title_size(UISnailsMenuTitle::TitleSize::Medium);
    mnu_confirm_->show();
  } else {
    return_to_stage_selection();
  }
}

void InGameOptionsScreen::options_on_shown(UIControl*) {
  enable_input();
  state_ = ScreenState::Idle;
  if (cursor_mode == CursorMode::SnapToControl) mnu_options_->set_focus(0);
}

void InGameOptionsScreen::options_on_sound_settings(UIControl*) {
  disable_input();
  state_ = ScreenState::SoundToggle;
  mnu_sound_settings_->show();
}

void InGameOptionsScreen::options_on_how_to_play(UIControl*) {
  if (Tutorial* t = Tutorial::instance()) HowToPlayScreen::pop_up(t->topics());
  enable_input();
}

void InGameOptionsScreen::options_on_back_to_main(UIControl*) {
  disable_input();
  mnu_main_->show();
}

void InGameOptionsScreen::options_on_toggle_fullscreen(UIControl*) {
  SnailsGame* g = SnailsGame::instance();
  if (!g) return;
  g->toggle_full_screen();
  set_toggle_screen_mode_menu_item_name();
  if (PlayerProfile* p = current_profile()) p->fullscreen = g->is_full_screen();
  save_profiles();
  enable_input();
}

void InGameOptionsScreen::set_toggle_screen_mode_menu_item_name() {
  if (!itm_toggle_fullscreen_) return;
  SnailsGame* g = SnailsGame::instance();
  itm_toggle_fullscreen_->set_text_resource_id(g && g->is_full_screen() ? "MNU_ITEM_WINDOWED" : "MNU_ITEM_FULLSCREEN");
}

void InGameOptionsScreen::confirm_on_shown(UIControl*) {
  enable_input();
  if (cursor_mode == CursorMode::SnapToControl) mnu_confirm_->set_focus(1);
}

void InGameOptionsScreen::confirm_on_yes(UIControl*) {
  switch (state_) {
    case ScreenState::BackMainMenuConfirmation: quit_to_main_menu(); break;
    case ScreenState::BackToStageSelConfirmation: return_to_stage_selection(); break;
    case ScreenState::RestartStageConfirmation: restart_stage(); break;
    default: break;
  }
}

void InGameOptionsScreen::confirm_on_no(UIControl*) {
  disable_input();
  mnu_main_->show();
}

void InGameOptionsScreen::quit_to_main_menu() {
  navigator()->global_cache.set_int(global_cache_keys::MAIN_SCREEN_STARTUP_MODE, (i64)MainMenuScreen::StartupType::TitleAndMenuVisible);
  navigate_to("MainMenu", screen_type_name(ScreenType::MainMenu), ScreenTransitions::leafs_closing, ScreenTransitions::leafs_opening);
}

void InGameOptionsScreen::return_to_stage_selection() {
  if (Stage* st = Stage::current()) st->quit_stage();
  navigator()->global_cache.set_bool(global_cache_keys::AUTO_SELECT_STAGE, true);
  navigate_to("MainMenu", screen_type_name(ScreenType::ThemeSelection), ScreenTransitions::leafs_closing,
              ScreenTransitions::leafs_opening);
}

void InGameOptionsScreen::restart_stage() {
  ScreenGlobalCache& c = navigator()->global_cache;
  c.set_bool(global_cache_keys::SHOW_TIP_ON_LOADING, false);
  c.set_bool(global_cache_keys::STAGE_START_SHOW_STAGE_INFO, false);
  c.set_bool(global_cache_keys::STAGE_START_SHOW_XBOX_HELP, false);
  c.set_int(global_cache_keys::STAGE_START_SCREEN_CALLER, (i64)ScreenType::InGameOptions);
  navigate_to(screen_type_name(ScreenType::StageStart), ScreenTransitions::leafs_closing, Ref<Transition>());
}

void InGameOptionsScreen::return_to_game() {
  if (MusicManager* mm = services().music) {
    if (!music_active_when_opened_) mm->stop_music();
    else mm->resume_music();
  }
  disable_input();
  board_->hide();
  game_title_->hide();
}

}  // namespace snails
