#pragma once
// Port of SnailsEngine/Screens/HowToPlayScreen.cs with UISnailsWindow, UICloseButton, UITutorialTopic and
// UIHowToPlayWindow (the Steam release's versions: Back closes the window, the close button sits at the
// top right of the board).

#include "screens/controls/common.h"
#include "screens/controls/snails_menu.h"
#include "screens/controls/stage_controls.h"
#include "screens/snails_screen.h"
#include "tutorials/tutorial.h"

namespace snails {

class UICloseButton : public UIButton {
 public:
  enum class ButtonFaceType : u8 { Dark, Light };
  explicit UICloseButton(UIScreen* owner);
  void set_face_type(ButtonFaceType t);
  void set_use_hot_key(bool v) { set_controller_action_code(v ? (i32)InputBase::Back : 0); }

 private:
  void on_screen_start_handler(UIControl*) { set_blend_color(Color::white()); }  // a press effect may have changed it
  Ref<UIImage> img_button_;
};

class UISnailsWindow : public UIControl {
 public:
  enum class ButtonType : u8 { Start, Dismiss, YesNo };
  UIEvent on_dismiss, on_dismiss_begin, on_dismiss_pressed, on_dismiss_button_shown, on_yes, on_no;
  bool with_title = false;

  explicit UISnailsWindow(UIScreen* owner);
  UISnailsBoard* board() const { return board_.get(); }
  void set_title_resource_id(StrView id) { title_->set_text_resource_id(id); }
  void set_board_type(UISnailsBoard::BoardType t);
  bool dismiss_button_visible() const { return btn_button1_->visible(); }
  void set_dismiss_button_visible(bool v) { btn_button1_->set_visible(v); }
  void set_button_caption_type(ButtonType t);
  void initialize_from_content() override;
  void show() override;
  void update(const BrainGameTime& t) override;
  void focus() override { btn_button1_->focus(); }
  void close() { dismiss(); }

 protected:
  UISnailsButton* continue_button() const { return btn_button1_.get(); }
  UICloseButton* close_button() const { return btn_close_.get(); }
  void dismiss();

 private:
  void on_after_initialize_from_content_handler(UIControl*);
  void board_on_show(UIControl*) {
    place_close_button();
    invoke_on_show();
  }
  void place_close_button();
  void board_on_hide(UIControl*);
  void btn_button2_on_click(UIControl*);
  void btn_continue_on_click(UIControl*);
  void btn_button1_on_show(UIControl*) { on_dismiss_button_shown(this); }
  void btn_close_on_press(UIControl*) { dismiss(); }
  Ref<UISnailsBoard> board_;
  Ref<UISnailsMenuTitle> title_;
  Ref<UISnailsButton> btn_button1_, btn_button2_;
  Ref<UICloseButton> btn_close_;
  ButtonType button_type_ = ButtonType::Dismiss;
};

class UITutorialTopic : public UIControl {
 public:
  explicit UITutorialTopic(UIScreen* owner);
  TutorialTopic* topic() const { return topic_; }
  void set_topic(TutorialTopic* t);
  void begin_draw() override;
  void set_counter(i32 num, i32 total);

 private:
  void on_show_handler(UIControl*);
  void on_hide_begin_handler(UIControl*);
  TutorialTopic* topic_ = nullptr;
  Ref<UILocker> locker_;
  Ref<UICaption> cap_topic_counter_;
  bool locked_ = false;
};

class UIHowToPlayWindow : public UISnailsWindow {
 public:
  explicit UIHowToPlayWindow(UIScreen* owner);
  void set_topics(const Array<TutorialTopic*>& topics);
  void set_use_close_hot_key(bool v) { close_button()->set_use_hot_key(v); }
  void hide_topic() { topic_control_->hide(); }
  void close();
  // For the Vita manual (snails --howto): the pages are captured without the "?" and close icons.
  static bool capture_mode;

 private:
  void on_screen_start_handler(UIControl*);
  void on_show_begin_handler(UIControl*);
  void on_show_handler(UIControl*);
  void on_dismiss_begin_handler(UIControl*);
  void btn_next_on_click_begin(UIControl*);
  void btn_prev_on_click_begin(UIControl*);
  void topic_on_show(UIControl*);
  void topic_on_hide(UIControl*);
  void show_topic(i32 idx);
  void enable_buttons();
  Ref<UITutorialTopic> topic_control_;
  Ref<UISnailsButton> btn_next_, btn_prev_;
  Ref<UIPanel> topic_container_;
  Ref<UIImage> info_sign_img_;
  Array<TutorialTopic*> topics_;
  i32 current_idx_ = 0, next_idx_ = -1;
};

class HowToPlayScreen : public SnailsScreen {
 public:
  explicit HowToPlayScreen(ScreenNavigator* owner);
  void on_load() override;
  void on_start() override;
  void on_close() override;
  // PopUp(topics, showBlur): the topics to show go through the screen (TUTORIAL_TOPIC_LIST).
  static void pop_up(const Array<TutorialTopic*>& topics, bool show_blur = false);

 private:
  void window_on_dismiss(UIControl*) { close(); }
  void window_on_show(UIControl*);
  void window_on_dismiss_pressed(UIControl*) { window_->close(); }
  Ref<UIHowToPlayWindow> window_;
  static Array<TutorialTopic*> pending_topics_;
  static bool pending_blur_;
};

}  // namespace snails
