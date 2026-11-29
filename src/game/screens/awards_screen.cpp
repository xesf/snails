#include "screens/awards_screen.h"

#include "configuration/game_settings.h"
#include "resources/resource_manager.h"
#include "screens/main_menu_screen.h"
#include "snails_game.h"

namespace snails {

typedef UIControl::UIEvent::Handler H;

// --- UIArrow -----------------------------------------------------------------------------------------

UIArrow::UIArrow(UIScreen* owner, ArrowType type, ArrowSize size) : UIControl(owner), size_(size) {
  set_accept_controller_input(false);
  container_ = make_ref<UIPanel>(owner);
  container_->set_parent_alignment(align::HorizontalyVertically);
  controls().add(container_);
  arrow_ = make_ref<UIImage>(owner);
  container_->controls().add(arrow_);
  container_->set_size(arrow_->size());
  set_orientation(type);
}

void UIArrow::set_orientation(ArrowType t) {
  type_ = t;
  static const char* names[] = {"ArrowUp", "ArrowDown", "ArrowLeft", "ArrowRight"};
  String res = String::format("spriteset/menu-elements-1/%s%s", names[(i32)t], size_ == ArrowSize::Small ? "Small" : "");
  arrow_->set_sprite(services().resources->sprite(res, CACHE_TEMPORARY));
  container_->set_size(arrow_->size());
  set_size(arrow_->size());
}

void UIArrow::set_visible(bool v) {
  UIControl::set_visible(v);
  if (container_) container_->set_visible(v);
  if (arrow_) arrow_->set_visible(v);
}

void UIArrow::do_hoover(Vector2 pos) {
  arrow_->offset = (type_ == ArrowType::Left || type_ == ArrowType::Up) ? pos : Vector2(-pos.x, -pos.y);
}

// --- UISnailsScrollablePanel -------------------------------------------------------------------------

UISnailsScrollablePanel::UISnailsScrollablePanel(UIScreen* owner, UIScrollablePanel::PanelOrientation orientation, bool with_slider,
                                                 f32 sheet_length)
    : UIPanel(owner) {
  pnl_container_ = make_ref<UIPanel>(owner);
  pnl_container_->set_parent_alignment(align::HorizontalyVertically);
  pnl_container_->show_effect = make_ref<SquashEffect>(0.85f, 4.0f, 0.03f, Color::white(), Vector2(1, 1));
  pnl_container_->hide_effect = make_ref<PopOutEffect>(Vector2(1.2f, 1.2f), 6.0f);
  pnl_container_->background_color = Color{0, 0, 0, 100};
  pnl_container_->on_hide.add(H::bind<UISnailsScrollablePanel, &UISnailsScrollablePanel::container_on_hide>(this));
  pnl_container_->on_show.add(H::bind<UISnailsScrollablePanel, &UISnailsScrollablePanel::container_on_show>(this));
  controls().add(pnl_container_);
  panel_ = make_ref<UIScrollablePanel>(owner, orientation);
  panel_->clip_to_parent = true;
  panel_->set_size(Size(sheet_length, sheet_length));  // square, whatever the orientation
  panel_->on_scroll.add(H::bind<UISnailsScrollablePanel, &UISnailsScrollablePanel::panel_on_scroll>(this));
  pnl_container_->controls().add(panel_);
  pnl_footer_ = make_ref<UIPanel>(owner);
  pnl_footer_->background_color = Color::transparent();
  pnl_footer_->set_parent_alignment(align::Bottom);
  pnl_footer_->set_visible(false);
  pnl_container_->controls().add(pnl_footer_);
  slider_ = make_ref<UISlider>(owner, StrView(), StrView("spriteset/boards/ScrollManipulator"));
  slider_->set_orientation(orientation == UIScrollablePanel::PanelOrientation::Vertical ? SliderOrientation::Vertical
                                                                                       : SliderOrientation::Horizontal);
  slider_->background_color = Color{0, 0, 0, 200};
  slider_->auto_set_slider_slot = true;
  slider_->min_value = 0;
  slider_->max_value = panel_->height();
  slider_->set_visible(with_slider);
  pnl_container_->controls().add(slider_);
  img_panel_top_ = make_ref<UIImage>(owner);
  img_panel_top_->set_scale(from_native_resolution(Vector2(1, 1)));
  pnl_container_->controls().add(img_panel_top_);
  img_panel_bottom_ = make_ref<UIImage>(owner);
  img_panel_bottom_->set_scale(from_native_resolution(Vector2(1, 1)));
  pnl_container_->controls().add(img_panel_bottom_);
  arrow_beginning_ = make_ref<UIArrow>(owner, UIArrow::ArrowType::Up, UIArrow::ArrowSize::Small);
  pnl_container_->controls().add(arrow_beginning_);
  arrow_end_ = make_ref<UIArrow>(owner, UIArrow::ArrowType::Down, UIArrow::ArrowSize::Small);
  pnl_container_->controls().add(arrow_end_);
  if (with_slider) panel_->connect_slider(slider_);
  with_slider_ = with_slider;
  on_before_control_added =
      Delegate<bool(UIControl*, UIControl*)>::bind<UISnailsScrollablePanel, &UISnailsScrollablePanel::on_before_control_added_handler>(this);
  on_size_changed.add(H::bind<UISnailsScrollablePanel, &UISnailsScrollablePanel::on_size_changed_handler>(this));
  refresh();
}

f32 UISnailsScrollablePanel::length() const { return vertical() ? panel_->height() : panel_->width(); }

void UISnailsScrollablePanel::set_length(f32 v) {
  if (vertical()) panel_->set_height(v);
  else panel_->set_width(v);
  refresh();
}

void UISnailsScrollablePanel::container_on_hide(UIControl*) {
  invoke_on_hide();
  set_visible(false);
}

void UISnailsScrollablePanel::update(const BrainGameTime& t) {
  UIPanel::update(t);
  if (!arrow_effect_) return;
  arrow_effect_->update(t);
  if (arrow_beginning_->visible()) arrow_beginning_->do_hoover(arrow_effect_->position_v2());
  if (arrow_end_->visible()) arrow_end_->do_hoover(arrow_effect_->position_v2());
}

void UISnailsScrollablePanel::refresh() {
  pnl_container_->set_size(size());
  if (vertical()) {
    if (with_slider_) {
      slider_->set_size(Size(100, height()));
      slider_->set_position(Vector2(width(), 0));
      slider_->set_slider_margin(img_panel_top_->height() / 2);
      slider_->max_value = panel_->height() - height();
    }
    panel_->set_size(Size(width(), panel_->height()));
  } else {
    if (with_slider_) {
      slider_->set_size(Size(width(), 100));
      slider_->set_position(Vector2(0, height()));
      slider_->set_slider_margin(img_panel_top_->width() / 2);
      slider_->max_value = panel_->width() - width();
    }
    panel_->set_size(Size(panel_->width(), height()));
  }
  const char* log = !vertical() ? "spriteset/main-menu-objects2/LogSmallV"
                    : distance() > 5000 ? "spriteset/main-menu-objects2/LogLong"
                                        : "spriteset/main-menu-objects2/LogSmall";
  const Sprite* s = services().resources->sprite(log, CACHE_TEMPORARY);
  img_panel_top_->set_sprite(s);
  img_panel_bottom_->set_sprite(s);
  if (!vertical()) {
    img_panel_top_->margins.set_top(0);
    img_panel_top_->margins.set_left(-from_native_resolution_x(img_panel_top_->width()) / 2);
    img_panel_top_->set_parent_alignment(align::Vertically | align::Left);
    img_panel_bottom_->margins.set_right(-from_native_resolution_x(img_panel_bottom_->width()) / 2);
    img_panel_bottom_->margins.set_bottom(0);
    img_panel_bottom_->set_parent_alignment(align::Vertically | align::Right);
    arrow_beginning_->set_parent_alignment(align::Bottom | align::Left);
    arrow_beginning_->margins.clear();
    arrow_beginning_->margins.set_left(from_native_resolution_x(300));
    arrow_beginning_->set_orientation(UIArrow::ArrowType::Left);
    arrow_end_->set_parent_alignment(align::Bottom | align::Right);
    arrow_end_->margins.clear();
    arrow_end_->margins.set_right(from_native_resolution_x(300));
    arrow_end_->set_orientation(UIArrow::ArrowType::Right);
    arrow_effect_ = make_ref<HooverEffect>(1.0f, 3.0f, 90.0f);
  } else {
    img_panel_top_->margins.set_left(0);
    img_panel_top_->margins.set_top(-from_native_resolution_y(img_panel_top_->height()) / 2);
    img_panel_top_->set_parent_alignment(align::Horizontaly | align::Top);
    img_panel_bottom_->margins.set_bottom(-from_native_resolution_y(img_panel_bottom_->height()) / 2);
    img_panel_bottom_->margins.set_right(0);
    img_panel_bottom_->set_parent_alignment(align::Horizontaly | align::Bottom);
    arrow_beginning_->set_parent_alignment(align::Right | align::Top);
    arrow_beginning_->margins.clear();
    arrow_beginning_->margins.set_top(from_native_resolution_y(500));
    arrow_beginning_->set_orientation(UIArrow::ArrowType::Up);
    arrow_end_->set_parent_alignment(align::Right | align::Bottom);
    arrow_end_->margins.clear();
    arrow_end_->margins.set_bottom(panel_->bottom_margin == 0 ? from_native_resolution_y(500) : panel_->bottom_margin);
    arrow_end_->set_orientation(UIArrow::ArrowType::Down);
    arrow_effect_ = make_ref<HooverEffect>(1.0f, 3.0f, 0.0f);
  }
  refresh_scroll_indicators();
  pnl_footer_->set_width(width());
}

bool UISnailsScrollablePanel::on_before_control_added_handler(UIControl*, UIControl* control) {
  panel_->controls().add(Ref<UIControl>(control));
  return false;
}

void UISnailsScrollablePanel::show() {
  set_visible(true);
  pnl_container_->show();
}

void UISnailsScrollablePanel::refresh_scroll_indicators() {
  Vector2 h = arrow_effect_ ? arrow_effect_->position_v2() : Vector2();
  arrow_beginning_->set_visible(!panel_->at_beginning() && !with_slider_ && show_scroll_indicators);
  arrow_beginning_->do_hoover(h);
  arrow_end_->set_visible(!panel_->at_end() && !with_slider_ && show_scroll_indicators);
  arrow_end_->do_hoover(h);
}

// --- UIAchievement -----------------------------------------------------------------------------------

static constexpr Color CAPTION_COLOR_WON{173, 216, 230, 255}, CAPTION_COLOR_NOT_WON{128, 128, 128, 255};  // LightBlue, Gray

static PlayerProfile* current_profile() {
  SnailsGame* g = SnailsGame::instance();
  return g ? g->profiles().current_profile() : nullptr;
}

UIAchievement::UIAchievement(UIScreen* owner, BrainAchievement* achievement) : UIPanel(owner), achievement_(achievement) {
  image_ = make_ref<UIImage>(owner);
  image_->set_position(Vector2(50, 0));
  if (settings().presentation() == GameSettings::PresentationType::LD) image_->set_scale(Vector2(0.85f, 0.85f));
  controls().add(image_);
  cap_line1_ = make_ref<UICaption>(owner, StrView(), Color::white(), UICaption::CaptionStyle::AwardCaption);
  cap_line1_->set_position(Vector2(650, 200));
  controls().add(cap_line1_);
  cap_line2_ = make_ref<UICaption>(owner, StrView(), Color::white(), UICaption::CaptionStyle::AwardCaption);
  cap_line2_->set_position(Vector2(650, 500));
  controls().add(cap_line2_);
  cap_completion_ = make_ref<UICaption>(owner, StrView(), Color::white(), UICaption::CaptionStyle::AwardCaption);
  cap_completion_->set_parent_alignment(align::Right | align::Vertically);
  controls().add(cap_completion_);
  refresh();
  set_size(Size(6400, 900));
  cap_completion_->margins.set_right(0);
  background_color = Color{0, 0, 0, 50};
}

f32 UIAchievement::completion_percentage() const {
  PlayerProfile* p = current_profile();
  if (p && p->is_achievement_earned(achievement_->event_type)) return 100;
  if (achievement_->quantity <= 0) return 0;
  AchievementsManager* am = services().achievements;
  i32 value = am ? am->verify(achievement_->event_type) : -1;
  if (value == -1) return 0;
  return (f32)value / (f32)achievement_->quantity * 100;
}

void UIAchievement::refresh() {
  if (!achievement_) return;
  image_->set_sprite(achievement_->trophy());
  String line1 = achievement_->description(), line2;
  bool two_lines = false;
  if (settings().presentation() == GameSettings::PresentationType::LD && line1.size() > (u32)MAX_CHARS_PER_LINE) {
    StrView d = line1.view();
    i32 j = MAX_CHARS_PER_LINE - 1;
    while (j >= 0 && d[(u32)j] != ' ') --j;
    String first(d.sub(0, (u32)(j < 0 ? 0 : j)).trim());
    line2 = String(d.sub(first.size()).trim());
    line1 = first;
    two_lines = true;
  }
  cap_line1_->set_text(line1);
  cap_line2_->set_text(line2);
  if (!two_lines) {
    cap_line1_->set_parent_alignment(align::Vertically);
    cap_line2_->set_visible(false);
  } else {
    cap_line1_->set_parent_alignment(align::Top);
    cap_line2_->set_visible(true);
    cap_line2_->set_parent_alignment(align::Bottom);
  }
  cap_completion_->set_text(String::format("%.0f%%", (f64)completion_percentage()));
  PlayerProfile* p = current_profile();
  bool won = p && p->is_achievement_earned(achievement_->event_type);
  image_->set_blend_color(won ? Color::white() : Color{0, 0, 0, 255});
  cap_line1_->set_blend_color(won ? CAPTION_COLOR_WON : CAPTION_COLOR_NOT_WON);
  cap_line2_->set_blend_color(won ? CAPTION_COLOR_WON : CAPTION_COLOR_NOT_WON);
}

// --- AwardsScreen ------------------------------------------------------------------------------------

static constexpr f32 AWARDS_TOP_MARGIN = 700, AWARDS_BOTTOM_MARGIN = 400, AWARDS_SPACING = 350, AWARDS_LEFT_MARGIN = 250;

void AwardsScreen::on_load() {
  SnailsScreen::on_load();
  title_ = make_ref<UISnailsMenuTitle>(this);
  title_->set_parent_alignment(align::Horizontaly);
  title_->set_position(Vector2(0, 200));
  title_->set_text_resource_id("TITLE_SNAILS_AWARDS");
  controls().add(title_);
  panel_ = make_ref<UISnailsScrollablePanel>(this, UIScrollablePanel::PanelOrientation::Vertical, !settings().use_touch, 10000.0f);
  panel_->set_parent_alignment(align::Horizontaly);
  panel_->set_size(Size(7000, 6500));
  panel_->set_position(Vector2(0, 2400));
  controls().add(panel_);
  btn_back_ = make_ref<UIBackButton>(this);
  btn_back_->set_parent_alignment(align::Left | align::Bottom);
  btn_back_->margins.set_left(150);
  btn_back_->margins.set_bottom(250);
  btn_back_->on_press.add(H::bind<AwardsScreen, &AwardsScreen::btn_back_on_press>(this));
  controls().add(btn_back_);
  background_image_blend_color = colors::AwardsScrBkColor;
  set_background_type(ScreenBackgroundType::Image);
  show_trial_tag = false;
  show_rate_tag = true;
}

void AwardsScreen::on_start() {
  SnailsScreen::on_start();
  Vector2 pos(AWARDS_LEFT_MARGIN, AWARDS_TOP_MARGIN);
  panel_->clear();
  if (AchievementsManager* am = services().achievements) {
    for (BrainAchievement* a : am->achievements()) {
      if (!settings().with_app_store && a->show_on_app_store) continue;  // App Store only
      Ref<UIAchievement> ui = make_ref<UIAchievement>(this, a);
      ui->set_position(pos);
      panel_->controls().add(ui);
      pos = pos + Vector2(0, ui->height() + AWARDS_SPACING);
    }
  }
  panel_->set_length(pos.y + AWARDS_BOTTOM_MARGIN);
  panel_->reset();
  enable_input();
}

void AwardsScreen::btn_back_on_press(UIControl*) {
  disable_input();
  navigator()->global_cache.set_int(global_cache_keys::MAIN_SCREEN_STARTUP_MODE, (i64)MainMenuScreen::StartupType::TitleAndMenuVisible);
  navigate_to(screen_type_name(ScreenType::MainMenu), ScreenTransitions::leafs_closing, ScreenTransitions::leafs_opening);
}

}  // namespace snails
