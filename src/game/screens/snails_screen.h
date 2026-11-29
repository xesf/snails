#pragma once
// Port of SnailsEngine/Screens/SnailsScreen.cs: the base of the game's screens.
// The pause backgrounds (WithBlurEffect: SnailsBlurTransition / SnailsGrayoutTransition) come with the
// in-game screens; no screen ported so far turns them on.

#include "consts.h"
#include "screens/controls/screen_bars.h"
#include "screens/transitions.h"

namespace snails {

class SnailsScreen : public UIScreen {
 public:
  Event<> on_blur_effect_fade_ended, on_blur_effect_ended;
  bool use_audible_sounds_bounding_box = false;

  SnailsScreen(ScreenNavigator* owner, ScreenType type) : UIScreen(owner), screen_type_(type) {}

  UIInstructionBar* instruction_bar() const { return ib_inst_bar_.get(); }
  void on_load() override;
  void on_start() override;
  void on_update(const BrainGameTime& t) override;
  void disable_input();
  virtual void enable_input();
  void navigate_to_purchase();

 protected:
  enum class ScreenBackgroundType : u8 { None, Image, Leafs };
  ScreenBackgroundType background_type() const { return background_type_; }
  void set_background_type(ScreenBackgroundType t);
  void enable_input(bool hide_cursor);
  void fade_blur_out() {}  // no pause transition yet (see above)

  Ref<UIInstructionBar> ib_inst_bar_;
  Ref<UIAsync> async_load_;
  Ref<UIFooterMessage> footer_message;
  bool with_blur_effect = false;
  bool show_trial_tag = false;
  bool show_rate_tag = false;
  ScreenType screen_type_;

 private:
  void initialize_rate_icon_for_locale();
  void on_gameplay_mode_changed_handler(UIControl*);
  void on_before_controls_draw_handler(UIControl*);
  void img_rate_on_language_changed(UIControl*) { initialize_rate_icon_for_locale(); }
  void img_rate_on_accept(UIControl*) {}   // SnailsGame.OpenStoreReviewPanel: App Store builds only
  void img_trial_on_accept(UIControl*);
  ScreenBackgroundType background_type_ = ScreenBackgroundType::None;
  Ref<LeafTransition> leafs_;
  Ref<UIImage> img_trial_, img_rate_;
};

bool is_trial();  // SnailsGame.IsTrial

}  // namespace snails
