#pragma once
// Port of SnailsEngine/Screens/MainMenuScreen.cs and QuitGameScreen.cs.

#include "screens/controls/common.h"
#include "screens/controls/intro_picture.h"
#include "screens/controls/snails_menu.h"
#include "screens/snails_screen.h"

namespace snails {

class MainMenuScreen : public SnailsScreen {
 public:
  enum class StartupType : u8 { IntroPicture, AllHidden, TitleVisibleMenuHidden, TitleAndMenuVisible };
  static constexpr f64 TIME_IDLE_SHOW_INTRO_PIC = 30000, TIME_IDLE_SHOW_MENU = 30000;

  explicit MainMenuScreen(ScreenNavigator* owner) : SnailsScreen(owner, ScreenType::MainMenu) {}
  void on_load() override;
  void on_start() override;
  void on_update(const BrainGameTime& t) override;

 protected:
  enum class State : u8 {
    PressAnyKey, MainMenu, QuitMenu, IntroPicCursorIdle, HiddingMenuCursorIdle, AssyncronousLoad, HowToPlay, ShowMainMenu,
    StageSelection, ContinueGame
  };
  StartupType start_type_ = StartupType::IntroPicture;
  State state_ = State::PressAnyKey;
  Ref<UIIntroPicture> intro_picture_;
  Ref<UICaption> cap_press_any_key_;
  Ref<UIMainMenuBodyPanel> pnl_body_;
  Ref<UISnailsMenu> mnu_main_;
  Ref<UITimer> timer_show_menu_;
  UISnailsMenuItem* itm_new_game_ = nullptr;
  UISnailsMenuItem* itm_stage_selection_ = nullptr;
  Ref<UISnailsButton> btn_purchase_;
  Ref<Sample> blink_sound_;  // the engine BlinkEffect keeps a raw pointer to it
  bool show_how_to_play_option = true;
  bool show_credits_option = false;

 private:
  bool show_purchase_button() const;
  void update_new_game_item();
  void on_gameplay_mode_changed_handler(UIControl*);
  void on_open_transition_ended_handler(UIControl*);
  void on_popup_closed_handler(UIControl*) { enable_input(); }
  void menu_on_shown_begin(UIControl*);
  void menu_on_shown(UIControl*);
  void menu_on_hide_begin(UIControl*);
  void continue_game();
  void on_new_game(UIControl*);
  void on_stage_selection(UIControl*);
  void on_options(UIControl*);
  void on_credits(UIControl*);
  void on_quit(UIControl*) { quit_game(); }
  void on_achievements(UIControl*);
  void on_timer_show_menu(UIControl*) { mnu_main_->show(); }
  void on_back_confirm(UIControl*) { quit_game(); }
  void on_purchase(UIControl*) {}  // SnailsGame.PurchaseGame: App Store builds only
  void quit_game();
  void show_login();
};

class QuitGameScreen : public UIScreen {
 public:
  explicit QuitGameScreen(ScreenNavigator* owner) : UIScreen(owner) {}
  void on_update(const BrainGameTime& t) override;
};

}  // namespace snails
