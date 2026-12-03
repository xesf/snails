#include "screens/intro_screens.h"

#include "configuration/game_settings.h"
#include "consts.h"
#include "resources/resource_manager.h"
#include "screens/transitions.h"

namespace snails {


// --- StartupScreen -----------------------------------------------------------------------------------

StartupScreen::StartupScreen(ScreenNavigator* owner) : UIScreen(owner) { background_color = Color::white(); }

void StartupScreen::on_update(const BrainGameTime&) { navigate_to(screen_type_name(ScreenType::BrainsLogo), Ref<Transition>(), Ref<Transition>()); }

// --- BrainsLogoScreen --------------------------------------------------------------------------------

BrainsLogoScreen::BrainsLogoScreen(ScreenNavigator* owner) : UIScreen(owner) {
  background_color = Color::white();
  img_logo_ = make_ref<UIImage>(this, StrView("spriteset/brains-logo/BrainsLogo"), StrView(CACHE_TEMPORARY));
  img_logo_->set_parent_alignment(align::HorizontalyVertically);
  controls().add(img_logo_);

  tmr_skip_ = make_ref<UITimer>(this, 2500, false);
  tmr_skip_->on_timer.add(UIControl::UIEvent::Handler::bind<BrainsLogoScreen, &BrainsLogoScreen::on_skip_timer>(this));
  controls().add(tmr_skip_);

  // As in the original, the logo screen showed Facebook and Twitter icons below the logo; left out here.

  on_accept.add(UIControl::UIEvent::Handler::bind<BrainsLogoScreen, &BrainsLogoScreen::on_accept_handler>(this));
  // BrainGame.DisplayHDDAccessIcon = false: the port has no storage-access icon.
}

void BrainsLogoScreen::on_start() {
  UIScreen::on_start();
  tmr_skip_->enabled = true;
}

void BrainsLogoScreen::navigate_to_main() {
  services().clear_color = Color::white();
  if (settings().show_auto_save_screen)
    navigate_to(screen_type_name(ScreenType::AutoSave), ScreenTransitions::fade_out, ScreenTransitions::fade_in);
  else
    navigate_to("MainMenu", screen_type_name(ScreenType::MainMenu), ScreenTransitions::fade_out_white,
                ScreenTransitions::fade_in_white);
}

}  // namespace snails
