#pragma once
// Port of SnailsEngine/Screens/CommonControls: UICaption, UISnailsBoard and UISnailsButton.

#include "effects/game_effects.h"
#include "ui/controls.h"

namespace snails {

using namespace brain;

class UICaption : public UITextFontLabel {
 public:
  enum class CaptionStyle : u8 {
    AutoSaveMessage, OverscanMessage, NormalText, NormalTextSmall, Heading1, CreditsCategory, CreditsName,
    StageSelectionStageNr, NormalTextMedium, ThemeUnlockInfo, ThemeUnlockInfoTitle, Notebook, StageStartBoardCaptions,
    StageCompletedTitle, StageCompletedCaptions, MissionFailedCaptions, ThemeStats, StageInfoHeader, StageInfoDetail,
    IntroPressAnyKey, ControllerHelp, GoldMedalInfo, StageId, AwardCaption, PlayerStats, LoadingTip
  };
  UICaption(UIScreen* owner, StrView text, Color color, CaptionStyle style);
  Vector2 measure_string() const;

 private:
  void set_style(CaptionStyle s);
  const TextFont *notebook_ = nullptr, *notebook_medium_ = nullptr, *main_medium_ = nullptr, *main_big_ = nullptr,
                 *main_small_ = nullptr, *main_medium_small_ = nullptr;
  CaptionStyle style_ = CaptionStyle::NormalText;
};

class UISnailsBoard : public UIControl {
 public:
  enum class BoardType : u8 { LightWoodMedium, LightWoodLongNarrow, LeafsMedium, LightWoodMediumLong };
  UISnailsBoard(UIScreen* owner, BoardType type);
  UIImage* board_image() const { return img_background_.get(); }
  BoardType type() const { return type_; }
  void set_type(BoardType t);

 private:
  void on_initialize_from_content_handler(UIControl*);
  void on_show_begin_handler(UIControl*) { if (show_sample_) show_sample_->play(); }
  void on_hide_begin_handler(UIControl*) { if (hide_sample_) hide_sample_->play(); }
  BoardType type_ = BoardType::LightWoodMedium;
  Ref<Sample> hide_sample_, show_sample_;
  Ref<UIImage> img_background_;
};

class UISnailsButton : public UIControl {
 public:
  enum class ButtonSizeType : u8 { Small, Medium };
  enum class ButtonLabelType : u8 { Text, Image };
  enum class ButtonActionType : u8 { Undefined, Back, Next, Start, Previous, MainMenu, StageSelection, Retry, No, Yes };
  static constexpr Vector2 DEFAULT_SCALE{0.85f, 0.85f};

  UIEvent on_press, on_click_begin;

  UISnailsButton(UIScreen* owner, StrView text_resource_id, ButtonSizeType type, u32 action, UIEvent::Handler press_callback,
                 bool use_show_effects);

  ButtonActionType button_action() const { return button_action_; }
  void set_button_action(ButtonActionType a);
  void set_controller_action_code(i32 code);  // `new ControllerActionCode`
  void set_text(StrView t) override;
  void set_visible(bool v) override;
  void initialize_from_content() override;
  void show() override;

 private:
  void set_label_type(ButtonLabelType t);
  void update_labels();
  void reset_state();
  void on_enter_handler(UIControl*);
  void on_leave_handler(UIControl*) { reset_state(); }
  void on_screen_start_handler(UIControl*) { reset_state(); }
  void on_initialize_from_content_handler(UIControl*);
  void on_accept_handler(UIControl*) { on_click_begin(this); }
  void btn_on_show_begin(UIControl*) { if (shown_sound_) shown_sound_->play(); }
  void btn_on_show(UIControl*) { invoke_on_show(); }
  void btn_on_press(UIControl*) { on_press(this); }
  void pnl_on_show(UIControl*) { invoke_on_show(); }
  void pnl_on_hide(UIControl*);

  ButtonSizeType size_type_;
  ButtonLabelType label_type_ = ButtonLabelType::Text;
  ButtonActionType button_action_ = ButtonActionType::Undefined;
  Ref<UIPanel> pnl_container_;
  Ref<UIButton> btn_button_;
  Ref<UITextFontLabel> lbl_caption1_, lbl_caption2_;
  Ref<UIImage> image_;
  Vector2 caption1_small_, caption2_small_, caption1_medium_, caption2_medium_;
  Ref<Sample> focus_sound_, shown_sound_;
};

}  // namespace snails
