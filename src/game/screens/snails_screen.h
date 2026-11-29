#pragma once
// Port of SnailsEngine/Screens/SnailsScreen.cs: the base of the game's screens.
// WithBlurEffect: the pause background of the in-game screens (the grayout variant, see PauseTransition).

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
  void fade_blur_out() {  // FadeBlurOut: TransitionOut
    if (with_blur_effect) {
      pause_.fading_out = true;
      pause_.alpha = 1;
    }
  }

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
  // SnailsGrayoutTransition (GrayoutTransition): the stage under a dark veil. Applied in 6 steps of 10 ms,
  // then OnBlurEffectEnded; TransitionOut fades it, then OnBlurEffectFadeEnded. The shader blur variant
  // (SnailsBlurTransition) is not ported.
  struct PauseTransition {
    bool ended = false, fading_out = false, is_transition_out = false;
    f32 alpha = 1;
    f64 time = 0;
    i32 counter = 0;
  } pause_;
  void update_pause_transition(const BrainGameTime& t);
  void draw_pause_transition();
  ScreenBackgroundType background_type_ = ScreenBackgroundType::None;
  Ref<LeafTransition> leafs_;
  Ref<UIImage> img_trial_, img_rate_;
};

bool is_trial();  // SnailsGame.IsTrial

}  // namespace snails
