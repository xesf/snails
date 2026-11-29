#pragma once
// Port of SnailsEngine/Screens/CreditsScreen.cs (the Steam release's names and version line) with
// UICreditsPanel and UIMiniSnailsTitle.

#include "screens/controls/common.h"
#include "screens/snails_screen.h"

namespace snails {

class UICreditsPanel : public UIPanel {
 public:
  explicit UICreditsPanel(UIScreen* owner);
  void set_visible(bool v) override;  // the labels too
  void add_category(StrView text_resource_id);
  void add_name(StrView text);

 private:
  void grow_to(const UICaption& c);
  f32 pos_y_ = 0;
};

class UIMiniSnailsTitle : public UIControl {
 public:
  explicit UIMiniSnailsTitle(UIScreen* owner);

 private:
  Ref<UIImage> img_title_;
};

class CreditsScreen : public SnailsScreen {
 public:
  explicit CreditsScreen(ScreenNavigator* owner) : SnailsScreen(owner, ScreenType::Credits) {}
  void on_load() override;
  void on_start() override;
  void on_update(const BrainGameTime& t) override;

 private:
  enum class ScreenState : u8 { ShowingPanels, Active };
  void on_initialize_from_content_handler(UIControl*);
  void on_after_initialize_from_content_handler(UIControl*);
  void tmr_show_panels_on_timer(UIControl*);
  Ref<UICreditsPanel> pnl_game_design_, pnl_art_, pnl_music_, pnl_add_level_design_, pnl_special_thanks_, pnl_team_,
      pnl_additional_sound_effects_;
  Ref<UIMiniSnailsTitle> title_;
  Ref<UIImage> img_brains_logo_;
  Ref<UITimer> tmr_show_panels_;
  i32 timer_index_ = 0;
  Ref<UISpriteFontLabel> version_and_contact_;
  ScreenState state_ = ScreenState::Active;
  f32 panel_spacing_ = 0, column1_position_ = 0, column2_position_ = 0, y_position_ = 0;
  Ref<Sample> show_sound_, applause_sound_;
};

}  // namespace snails
