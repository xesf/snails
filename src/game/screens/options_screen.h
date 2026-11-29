#pragma once
// Port of SnailsEngine/Screens/OptionsScreen.cs with UISoundMenu and UILanguageMenu.

#include "screens/controls/intro_picture.h"
#include "screens/controls/snails_menu.h"
#include "screens/snails_screen.h"

namespace snails {

class UISoundMenu : public UISnailsMenu {
 public:
  bool stop_play_music = false;
  explicit UISoundMenu(UIScreen* owner);

 private:
  void on_shown(UIControl*);
  void on_shown_begin(UIControl*);
  void fx_on_value_changed(UIControl*);
  void music_on_value_changed(UIControl*);
  void music_on_value_changed_ended(UIControl*);
  void on_back(UIControl*) { invoke_on_hide(); }
  UISnailsSliderMenuItem* fx_slider_ = nullptr;
  UISnailsSliderMenuItem* music_slider_ = nullptr;
  bool control_ready_ = false;
};

class UILanguageMenu : public UIControl {
 public:
  UIEvent on_language_selected;
  explicit UILanguageMenu(UIScreen* owner);
  void show() override;
  void set_focus(i32 idx) { menu_->set_focus(idx); }

 private:
  void menu_on_size_changed(UIControl*) { set_size(menu_->size()); }
  void menu_on_shown(UIControl*) { invoke_on_show(); }
  void on_english(UIControl*) { set_language(LanguageCode::en); }
  void on_portuguese(UIControl*) { set_language(LanguageCode::pt); }
  void on_french(UIControl*) { set_language(LanguageCode::fr); }
  void on_spanish(UIControl*) { set_language(LanguageCode::es); }
  void on_italian(UIControl*) { set_language(LanguageCode::it); }
  void on_german(UIControl*) { set_language(LanguageCode::de); }
  void on_back(UIControl*) { close(); }
  void set_language(LanguageCode c);
  void close();
  Ref<UISnailsMenu> menu_;
};

class OptionsScreen : public SnailsScreen {
 public:
  enum class StartupType : u8 { MenuHidden, MenuVisible };
  explicit OptionsScreen(ScreenNavigator* owner) : SnailsScreen(owner, ScreenType::Options) {}
  void on_load() override;
  void on_start() override;

 private:
  enum class ScreenState : u8 { None, MainMenu, SoundFxToggle, MusicToggle, Language, ControlsHelp, HowToPlay };
  void on_open_transition_ended_handler(UIControl*);
  void on_popup_closed_handler(UIControl*) { enable_input(); }
  void options_on_shown(UIControl*);
  void options_on_item_selected_begin(UIControl*) { disable_input(); }
  void on_sound_settings(UIControl*);
  void on_screen_size(UIControl*);
  void on_language(UIControl*);
  void on_toggle_fullscreen(UIControl*);
  void on_how_to_play(UIControl*);
  void on_credits(UIControl*);
  void options_on_back_pressed(UIControl*) { navigate_to_main(); }
  void set_toggle_screen_mode_menu_item_name();
  void navigate_to_main();
  void sound_on_hide(UIControl*) { mnu_options_->show(); }
  void sound_on_show(UIControl*) { enable_input(); }
  void language_on_hide(UIControl*) { mnu_options_->show(); }
  void language_on_show(UIControl*);
  void language_on_selected(UIControl*) { navigate_to_main(); }

  Ref<UIMainMenuBodyPanel> pnl_body_;
  Ref<UISnailsMenu> mnu_options_;
  Ref<UISoundMenu> mnu_sound_;
  UISnailsMenuItem* itm_toggle_fullscreen_ = nullptr;
  Ref<UILanguageMenu> mnu_language_;
  StartupType start_type_ = StartupType::MenuHidden;
  UISnailsMenuItem* item_screen_size_ = nullptr;
  Ref<UITimer> tmr_generic_;
  Ref<UIIntroPicture> intro_picture_;
  ScreenState state_ = ScreenState::None;
  bool show_how_to_play_option_ = false, show_credits_option_ = true;
};

}  // namespace snails
