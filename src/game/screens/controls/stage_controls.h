#pragma once
// Port of SnailsEngine/Screens/CommonControls: UILocker, UISnailsThemeIcon, UISnailsStageGoalIcon,
// UISnailStamp, UISnailsMedal and UIValuedCaption.

#include "consts.h"
#include "game_services.h"
#include "screens/controls/common.h"

namespace snails {

class UILocker : public UIImage {
 public:
  enum class LockerImageType : u8 { Normal, Small, Demo };
  explicit UILocker(UIScreen* owner);
  LockerImageType locker_type() const { return locker_type_; }
  void set_locker_type(LockerImageType t);
  bool locked() const { return locked_; }
  void set_locked(bool v);

 private:
  void update_sprite() { set_sprite(locked_ ? close_sprite_ : open_sprite_); }
  bool locked_ = true;
  LockerImageType locker_type_ = LockerImageType::Normal;
  const Sprite *open_sprite_ = nullptr, *close_sprite_ = nullptr;
};

class UISnailsThemeIcon : public UIImage {
 public:
  explicit UISnailsThemeIcon(UIScreen* owner) : UIImage(owner) {}
  ThemeType theme() const { return theme_; }
  void set_theme(ThemeType t);

 private:
  ThemeType theme_ = ThemeType::ThemeA;
};

class UISnailsStageGoalIcon : public UIImage {
 public:
  enum class GoalIconSize : u8 { Small, Big };
  explicit UISnailsStageGoalIcon(UIScreen* owner);
  GoalType goal() const { return goal_; }
  void set_goal(GoalType g) { goal_ = g; set_current_frame((i32)g); }
  void set_icon_size(GoalIconSize s);

 private:
  GoalType goal_ = GoalType::SnailDelivery;
  GoalIconSize icon_size_ = GoalIconSize::Big;
};

class UISnailStamp : public UIControl {
 public:
  bool ignore_show_effect = false;
  Ref<Sample> show_sample;
  explicit UISnailStamp(UIScreen* owner, StrView image_resource = StrView(), StrView cache = StrView());
  void show() override;
  void reset() { set_scale(Vector2(1, 1)); }

 protected:
  Ref<UIImage> img_image_;

 private:
  void img_on_show(UIControl*);
  void effect_ended(void*) { invoke_on_show(); }
};

class UISnailsMedal : public UISnailStamp {
 public:
  enum class MedalSizeType : u8 { Normal, Small, Tiny };
  UISnailsMedal(UIScreen* owner, MedalType face);
  MedalType face() const { return face_; }
  void set_face(MedalType f) { face_ = f; update_sprite(); }
  void set_medal_size(MedalSizeType s) { medal_size_ = s; update_sprite(); }

 private:
  void update_sprite();
  MedalType face_ = MedalType::None;
  MedalSizeType medal_size_ = MedalSizeType::Normal;
};

// The original's Value was an object holding an int, a TimeSpan or a string.
class UIValuedCaption : public UIControl {
 public:
  enum class CaptionMode : u8 { Simple, Fraction, Multiplier, Fulltime, FulltimeHours };
  enum class ValueAlignmentMode : u8 { Right, Left };
  static constexpr i32 TOTAL_VALUE_COUNTER_TIME = 1000, COUNTER_TIMER = 50;

  i32 fraction_value = 0, multiplier_value = 0;
  CaptionMode mode = CaptionMode::Simple;
  i32 increment = 1;
  bool animate_value = true, auto_compute_increment = true;

  UIValuedCaption(UIScreen* owner, StrView text_resource_id, StrView value, Color color, Color val_color,
                  UICaption::CaptionStyle style, f32 width, bool play_show_sound);
  UIValuedCaption(UIScreen* owner, StrView text_resource_id, i32 value, Color color, Color val_color,
                  UICaption::CaptionStyle style, f32 width, bool play_show_sound);
  void set_value(i32 v);
  void set_value(TimeSpan v);
  void set_value(StrView v);
  void set_value_color(Color c);
  void set_caption_color(Color c);
  const String& text() const override { return cap_text_->text(); }
  void set_text(StrView t) override { cap_text_->set_text(t); }
  Size caption_size() const { return cap_text_->size(); }
  void set_value_position(Vector2 p) { cap_value_->set_position(p); }
  void set_caption_alignment(ValueAlignmentMode m) { caption_alignment_ = m; refresh(); }
  void set_caption_spacing(f32 s) { caption_spacing_ = s; refresh(); }
  void update(const BrainGameTime& t) override;
  void reset() { tmr_timer_->enabled = false; }
  void refresh();
  void quick_show();

 private:
  enum class ValueType : u8 { None, Int, Time, String };
  void construct(StrView text_resource_id, StrView initial, Color color, Color val_color, UICaption::CaptionStyle style,
                 f32 width, bool play_show_sound);
  void cap_text_on_show(UIControl*) { if (animate_value) tmr_timer_->enabled = true; }
  void on_timer(UIControl*);
  Ref<UICaption> cap_text_, cap_value_;
  Ref<UITimer> tmr_timer_;
  Ref<Sample> point_inc_sample_;
  ValueAlignmentMode caption_alignment_ = ValueAlignmentMode::Right;
  f32 caption_spacing_ = 0;
  ValueType val_type_ = ValueType::None;
  i64 int_value_ = 0, int_counter_ = 0;
  TimeSpan time_value_, time_counter_;
  String string_value_;
};

}  // namespace snails
