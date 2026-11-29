#pragma once
// Port of SnailsEngine/Screens/CommonControls: UIFooterMessage, UIAsync (with AsyncProcessor),
// UIInstructionLabel and UIInstructionBar.

#include "ui/controls.h"

namespace snails {

using namespace brain;

class UIFooterMessage : public UIControl {
 public:
  static constexpr f32 SPEED = 0.3f;
  explicit UIFooterMessage(UIScreen* owner);
  void initialize();
  void update(const BrainGameTime& t) override;

 private:
  void on_language_changed_handler(UIControl*);
  void build_message(const Array<String>& messages);
  Ref<UISpriteFontLabel> lbl_message_;
  f32 speed_ = SPEED;
};

// IAsyncOperation
class AsyncOperation {
 public:
  virtual ~AsyncOperation() = default;
  virtual void begin_load() = 0;
};

// The original ran the operations on a thread and polled IsLoading. The port runs them in Begin(), so a
// load is over by the next update (the FNA build turned asynchronous group loading off too).
class AsyncProcessor {
 public:
  Array<AsyncOperation*> operations;
  bool is_loading() const { return false; }
  void begin() {
    for (AsyncOperation* op : operations) op->begin_load();
  }
};

class UIAsync : public UIControl {
 public:
  UIEvent on_async_operation_ended;
  AsyncProcessor processor;

  explicit UIAsync(UIScreen* owner);
  f64 minimum_time() const { return minimum_time_timer_->time; }
  void set_minimum_time(f64 v) { minimum_time_timer_->time = v; }
  void clear_operations() { processor.operations.clear(); }
  void add_operation(AsyncOperation* op);
  void start_load();
  void update(const BrainGameTime& t) override;

 private:
  bool with_minimum_time() const { return minimum_time_timer_->time > 0; }
  void on_minimum_time(UIControl*) { can_end_ = true; }
  void operation_ended();
  Ref<UITimer> minimum_time_timer_;
  bool can_end_ = false;
};

class UIInstructionLabel : public UIControl {
 public:
  enum class LabelActionTypes : u8 { Select, Back, TuneUpDown, AdjustSize, Accept, ToggleSlider, Continue, Start, StartNextStage, Quit, Retry };
  enum class ControllerKeys : u8 { LeftStick, RightStick, A, B, Y, X, LeftRight };

  UIInstructionLabel(UIScreen* owner, LabelActionTypes type);
  LabelActionTypes label_type() const { return label_type_; }
  void set_label_type(LabelActionTypes t);
  ControllerKeys controller_key() const { return controller_key_; }
  const String& caption() const { return lbl_caption_->text(); }

 private:
  void set_controller_key(ControllerKeys k);
  void resize_control();
  LabelActionTypes label_type_ = LabelActionTypes::Select;
  ControllerKeys controller_key_ = ControllerKeys::A;
  Ref<UISpriteFontLabel> lbl_caption_;
  Ref<UIImage> img_icon_;
};

class UIInstructionBar : public UIControl {
 public:
  static constexpr f32 LABEL_SPACE = 200.0f;
  explicit UIInstructionBar(UIScreen* owner);
  bool visible() const override;
  void set_visible(bool v) override;
  void add_label(UIInstructionLabel::LabelActionTypes t);
  void show_label(UIInstructionLabel::LabelActionTypes t);
  void hide_label(UIInstructionLabel::LabelActionTypes t);
  void hide_all_labels();
  void order_labels();
  void update(const BrainGameTime& t) override { reposition_labels(); }

 private:
  void reposition_labels();
  bool any_label_visible() const;
  Array<Ref<UIInstructionLabel>> labels_;
};

}  // namespace snails
