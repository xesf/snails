#include "screens/intro_screens.h"

#include "configuration/game_settings.h"
#include "consts.h"
#include "resources/resource_manager.h"
#include "screens/transitions.h"

namespace snails {

static const GameSettings& settings() { return *(const GameSettings*)services().brain_settings; }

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

  panel_social_ = make_ref<UIPanel>(this);
  panel_social_->set_parent_alignment(align::Horizontaly | align::Bottom);
  panel_social_->margins.set_bottom(500);
  panel_social_->set_size(native_resolution(Size(1000, 1000)));
  controls().add(panel_social_);

  img_facebook_ = make_ref<UIImage>(this, StrView("spriteset/menu-elements-1/Facebook"), StrView(CACHE_TEMPORARY));
  img_facebook_->set_parent_alignment(align::Left | align::Vertically);
  panel_social_->controls().add(img_facebook_);
  img_twitter_ = make_ref<UIImage>(this, StrView("spriteset/menu-elements-1/Twitter"), StrView(CACHE_TEMPORARY));
  img_twitter_->set_parent_alignment(align::Right | align::Vertically);
  panel_social_->controls().add(img_twitter_);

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
