#pragma once
// Port of SnailsEngine/Screens/StartupScreen.cs and BrainsLogoScreen.cs.

#include "ui/controls.h"
#include "ui/screen.h"

namespace snails {

using namespace brain;

class StartupScreen : public UIScreen {
 public:
  explicit StartupScreen(ScreenNavigator* owner);
  void on_update(const BrainGameTime& t) override;
};

class BrainsLogoScreen : public UIScreen {
 public:
  explicit BrainsLogoScreen(ScreenNavigator* owner);
  void on_start() override;

 private:
  void on_accept_handler(UIControl*) { navigate_to_main(); }
  void on_skip_timer(UIControl*) { navigate_to_main(); }
  void navigate_to_main();
  Ref<UIImage> img_logo_, img_facebook_, img_twitter_;
  Ref<UITimer> tmr_skip_;
  Ref<UIPanel> panel_social_;
};

}  // namespace snails
