#pragma once
// Port of SnailsEngine/Screens/AwardsScreen.cs with UISnailsScrollablePanel, UIArrow and UIAchievement.
// UIAchievement's debug "toggle won" button (DEBUG builds only) is not ported.

#include "player/achievements.h"
#include "screens/controls/common.h"
#include "screens/controls/snails_menu.h"
#include "screens/snails_screen.h"

namespace snails {

class UIArrow : public UIControl {
 public:
  enum class ArrowType : u8 { Up, Down, Left, Right };
  enum class ArrowSize : u8 { Small, Medium };
  UIArrow(UIScreen* owner, ArrowType type, ArrowSize size);
  ArrowType orientation() const { return type_; }
  void set_orientation(ArrowType t);
  void set_visible(bool v) override;
  void do_hoover(Vector2 pos);

 private:
  Ref<UIPanel> container_;
  Ref<UIImage> arrow_;
  ArrowType type_ = ArrowType::Up;
  ArrowSize size_ = ArrowSize::Small;
};

class UISnailsScrollablePanel : public UIPanel {
 public:
  UISnailsScrollablePanel(UIScreen* owner, UIScrollablePanel::PanelOrientation orientation, bool with_slider, f32 sheet_length);
  bool show_scroll_indicators = true;
  f32 length() const;
  void set_length(f32 v);
  void update(const BrainGameTime& t) override;
  void clear() { panel_->controls().clear(); }
  void reset() { panel_->set_scroll(0); }
  void hide() override { pnl_container_->hide(); }
  void show() override;

 private:
  bool vertical() const { return panel_->orientation == UIScrollablePanel::PanelOrientation::Vertical; }
  f32 distance() const { return vertical() ? panel_->width() : panel_->height(); }
  void refresh();
  void refresh_scroll_indicators();
  bool on_before_control_added_handler(UIControl*, UIControl* control);
  void container_on_show(UIControl*) { invoke_on_show(); }
  void container_on_hide(UIControl*);
  void on_size_changed_handler(UIControl*) { refresh(); }
  void panel_on_scroll(UIControl*) { refresh_scroll_indicators(); }
  Ref<UIPanel> pnl_container_, pnl_footer_;
  Ref<UIScrollablePanel> panel_;
  Ref<UISlider> slider_;
  Ref<UIImage> img_panel_top_, img_panel_bottom_;
  Ref<UIArrow> arrow_beginning_, arrow_end_;
  Ref<HooverEffect> arrow_effect_;
  bool with_slider_ = false;
};

class UIAchievement : public UIPanel {
 public:
  static constexpr i32 MAX_CHARS_PER_LINE = 38;
  UIAchievement(UIScreen* owner, BrainAchievement* achievement);
  void refresh();

 private:
  f32 completion_percentage() const;
  BrainAchievement* achievement_;
  Ref<UIImage> image_;
  Ref<UICaption> cap_line1_, cap_line2_, cap_completion_;
};

class AwardsScreen : public SnailsScreen {
 public:
  explicit AwardsScreen(ScreenNavigator* owner) : SnailsScreen(owner, ScreenType::Awards) {}
  void on_load() override;
  void on_start() override;

 private:
  void btn_back_on_press(UIControl*);
  Ref<UISnailsMenuTitle> title_;
  Ref<UIBackButton> btn_back_;
  Ref<UISnailsScrollablePanel> panel_;
};

}  // namespace snails
