#include "screens/controls/stage_controls.h"

#include <math.h>

#include "consts.h"
#include "resources/resource_manager.h"
#include "stages/levels.h"

namespace snails {

static ResourceManager& rm() { return *services().resources; }

// --- UILocker ----------------------------------------------------------------------------------------

UILocker::UILocker(UIScreen* owner) : UIImage(owner) {
  open_sprite_ = rm().sprite("spriteset/common-elements-1", "LockerOpen", CACHE_STATIC);
  close_sprite_ = rm().sprite("spriteset/common-elements-1", "Locker", CACHE_STATIC);
  set_locked(true);
  blend_color_with_parent = false;
  set_effect(make_ref<ScaleEffect>(Vector2(1, 1), 0.1f, Vector2(0.95f, 0.95f), true));
}

void UILocker::set_locker_type(LockerImageType t) {
  locker_type_ = t;
  if (t == LockerImageType::Normal) close_sprite_ = rm().sprite("spriteset/common-elements-1", "Locker", CACHE_STATIC);
  else if (t == LockerImageType::Demo) close_sprite_ = rm().sprite("spriteset/menu-elements-1", "LockedInDemo", CACHE_TEMPORARY);
  update_sprite();
}

void UILocker::set_locked(bool v) {
  locked_ = v;
  update_sprite();
}

// --- UISnailsThemeIcon -------------------------------------------------------------------------------

void UISnailsThemeIcon::set_theme(ThemeType t) {
  theme_ = t;
  set_sprite(rm().sprite(String::format("spriteset/common-elements-1/%sThemeIcon", theme_type_name(t)), CACHE_STATIC));
}

// --- UISnailsStageGoalIcon ---------------------------------------------------------------------------

UISnailsStageGoalIcon::UISnailsStageGoalIcon(UIScreen* owner) : UIImage(owner) {
  animate = false;
  set_icon_size(GoalIconSize::Big);
}

void UISnailsStageGoalIcon::set_icon_size(GoalIconSize s) {
  icon_size_ = s;
  set_sprite(rm().sprite(s == GoalIconSize::Big ? "spriteset/common-elements-1/Goal" : "spriteset/common-elements-1/GoalSmall",
                         CACHE_STATIC));
}

// --- UISnailStamp ------------------------------------------------------------------------------------

UISnailStamp::UISnailStamp(UIScreen* owner, StrView image_resource, StrView cache) : UIControl(owner) {
  img_image_ = make_ref<UIImage>(owner);
  if (image_resource.len) img_image_->set_sprite(rm().sprite(image_resource, cache));
  img_image_->on_show.add(UIEvent::Handler::bind<UISnailStamp, &UISnailStamp::img_on_show>(this));
  img_image_->show_effect = make_ref<ScaleEffect>(Vector2(10, 10), 30.0f, Vector2(1, 1), false);
  img_image_->blend_color_with_parent = true;
  controls().add(img_image_);
  set_accept_controller_input(false);
  show_sample = rm().sample(audio_tags::FAIL_STAMP, CACHE_TEMPORARY);
  reset();
}

void UISnailStamp::show() {
  if (!ignore_show_effect) {
    UIControl::show();
    if (show_sample) show_sample->play();
  } else {
    set_visible(true);
  }
}

void UISnailStamp::img_on_show(UIControl*) {
  Ref<TransformEffect> e = make_ref<SquashEffect>(0.8f, 4.0f, 0.04f, blend_color(), scale());
  e->on_end = Delegate<void(void*)>::bind<UISnailStamp, &UISnailStamp::effect_ended>(this);
  set_effect(e);
}

// --- UISnailsMedal -----------------------------------------------------------------------------------

UISnailsMedal::UISnailsMedal(UIScreen* owner, MedalType face) : UISnailStamp(owner) {
  set_face(face);
  show_sample = rm().sample(audio_tags::MEDAL, CACHE_TEMPORARY);
}

void UISnailsMedal::update_sprite() {
  const char* base = nullptr;
  switch (face_) {
    case MedalType::Bronze: base = "BronzeMedal"; break;
    case MedalType::Silver: base = "SilverMedal"; break;
    case MedalType::Gold: base = "GoldMedal"; break;
    default: return;  // no face: the sprite stays
  }
  const char* suffix = medal_size_ == MedalSizeType::Small ? "Small" : medal_size_ == MedalSizeType::Tiny ? "Tiny" : "";
  img_image_->set_sprite(rm().sprite("spriteset/common-elements-1", String::format("%s%s", base, suffix), CACHE_STATIC));
}

// --- UIValuedCaption ---------------------------------------------------------------------------------

UIValuedCaption::UIValuedCaption(UIScreen* owner, StrView text_resource_id, StrView value, Color color, Color val_color,
                                 UICaption::CaptionStyle style, f32 width, bool play_show_sound)
    : UIControl(owner) {
  set_value(value);
  construct(text_resource_id, value, color, val_color, style, width, play_show_sound);
}

UIValuedCaption::UIValuedCaption(UIScreen* owner, StrView text_resource_id, i32 value, Color color, Color val_color,
                                 UICaption::CaptionStyle style, f32 width, bool play_show_sound)
    : UIControl(owner) {
  set_value(value);
  construct(text_resource_id, String::format("%d", value), color, val_color, style, width, play_show_sound);
}

void UIValuedCaption::construct(StrView text_resource_id, StrView initial, Color color, Color val_color,
                                UICaption::CaptionStyle style, f32 width, bool play_show_sound) {
  animate_value = true;
  tmr_timer_ = make_ref<UITimer>(screen_owner, COUNTER_TIMER, true);
  tmr_timer_->on_timer.add(UIEvent::Handler::bind<UIValuedCaption, &UIValuedCaption::on_timer>(this));
  controls().add(tmr_timer_);
  cap_text_ = make_ref<UICaption>(screen_owner, "", color, style);
  cap_text_->set_text_resource_id(text_resource_id);
  cap_text_->on_show.add(UIEvent::Handler::bind<UIValuedCaption, &UIValuedCaption::cap_text_on_show>(this));
  cap_text_->show_effect = make_ref<SquashEffect>(0.9f, 4.0f, 0.04f, cap_text_->blend_color(), cap_text_->scale());
  controls().add(cap_text_);
  cap_value_ = make_ref<UICaption>(screen_owner, initial, val_color, style);
  cap_value_->set_parent_alignment(align::Right);
  cap_value_->show_effect = make_ref<SquashEffect>(0.9f, 4.0f, 0.04f, cap_value_->blend_color(), cap_value_->scale());
  controls().add(cap_value_);
  set_size(Size(width, cap_text_->size().height));
  increment = 1;
  set_accept_controller_input(false);
  auto_compute_increment = true;
  refresh();
  point_inc_sample_ = rm().sample(audio_tags::POINT_INCREMENT, CACHE_STATIC);
  if (play_show_sound) show_sound_effect = rm().sample(audio_tags::CAPTION_SHOW, CACHE_STATIC);
}

void UIValuedCaption::set_value(i32 v) {
  val_type_ = ValueType::Int;
  int_value_ = v;
  int_counter_ = 0;
  if (auto_compute_increment) {
    increment = (i32)ceil((f64)v * COUNTER_TIMER / TOTAL_VALUE_COUNTER_TIME);
    if (increment <= 0) increment = 1;
  }
}

void UIValuedCaption::set_value(TimeSpan v) {
  val_type_ = ValueType::Time;
  time_value_ = v;
  time_counter_ = TimeSpan();
  if (auto_compute_increment) {
    increment = (i32)ceil(v.total_seconds() * COUNTER_TIMER / TOTAL_VALUE_COUNTER_TIME);
    if (increment <= 0) increment = 1;
  }
}

void UIValuedCaption::set_value(StrView v) {
  val_type_ = ValueType::String;
  string_value_ = v;
}

void UIValuedCaption::set_value_color(Color c) {
  cap_value_->set_blend_color(c);
  if (cap_value_->show_effect && cap_value_->show_effect->type() == EffectType::Squash)
    static_cast<SquashEffect*>(cap_value_->show_effect.get())->set_blend_color(c);
}

void UIValuedCaption::set_caption_color(Color c) {
  cap_text_->set_blend_color(c);
  if (cap_text_->show_effect && cap_text_->show_effect->type() == EffectType::Squash)
    static_cast<SquashEffect*>(cap_text_->show_effect.get())->set_blend_color(c);
}

void UIValuedCaption::update(const BrainGameTime& t) {
  UIControl::update(t);
  if (!animate_value) {
    int_counter_ = int_value_;
    time_counter_ = time_value_;
  }
  switch (val_type_) {
    case ValueType::Int:
      if (mode == CaptionMode::Simple) cap_value_->set_text(cs_format("{0}", int_counter_));
      else if (mode == CaptionMode::Fraction) cap_value_->set_text(cs_format("{0}/{1}", int_counter_, fraction_value));
      else if (mode == CaptionMode::Multiplier) cap_value_->set_text(cs_format("{0}X{1}", int_counter_, multiplier_value));
      break;
    case ValueType::Time: {
      TimeSpan ts = time_counter_;
      switch (mode) {
        case CaptionMode::Simple:
          cap_value_->set_text(ts.hours() > 0 ? String("60:00") : cs_format("{0:00}:{1:00}", ts.hours() * 60 + ts.minutes(), ts.seconds()));
          break;
        case CaptionMode::Multiplier:
          cap_value_->set_text(cs_format("{0}X{1}", (i32)ts.total_seconds(), multiplier_value));
          break;
        case CaptionMode::Fulltime:
          cap_value_->set_text(cs_format("{0:00}:{1:00},{2:000}", ts.minutes(), ts.seconds(), ts.milliseconds()));
          break;
        case CaptionMode::FulltimeHours:
          cap_value_->set_text(cs_format("{0:00}:{1:00}:{2:00},{3:000}", ts.hours(), ts.minutes(), ts.seconds(), ts.milliseconds()));
          break;
        default: break;  // Fraction: "Not implemented" in the original
      }
      break;
    }
    case ValueType::String: cap_value_->set_text(string_value_); break;
    default: break;
  }
}

void UIValuedCaption::refresh() {
  if (caption_alignment_ == ValueAlignmentMode::Right) {
    cap_value_->set_parent_alignment(align::Right);
  } else {
    cap_value_->set_parent_alignment(align::None);
    cap_value_->set_position(cap_text_->position() + Vector2(cap_text_->width() + caption_spacing_, 0.0f));
  }
}

void UIValuedCaption::quick_show() {
  int_counter_ = int_value_;
  time_counter_ = time_value_;
  show();
}

void UIValuedCaption::on_timer(UIControl*) {
  bool ended = false;
  if (val_type_ == ValueType::Int) {
    i64 v = int_counter_ + increment;
    if (v > int_value_) {
      v = int_value_;
      ended = true;
    }
    int_counter_ = v;
  } else if (val_type_ == ValueType::Time) {
    TimeSpan v{time_counter_.ticks + (i64)increment * TimeSpan::TICKS_PER_SECOND};
    if (v.ticks > time_value_.ticks) {
      v = time_value_;
      ended = true;
    }
    time_counter_ = v;
  } else {
    ended = true;
  }
  if (ended) {
    tmr_timer_->enabled = false;
    invoke_on_show();
    if (point_inc_sample_) point_inc_sample_->stop();
  } else if (point_inc_sample_) {
    point_inc_sample_->play(true);
  }
}

}  // namespace snails
