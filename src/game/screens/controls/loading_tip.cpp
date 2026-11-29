#include "screens/controls/loading_tip.h"

#include "localization/language_manager.h"
#include "player/players_profile_manager.h"
#include "snails_game.h"

namespace snails {

static String hint_res(i32 i) { return String::format("MSG_HINT%d", i + 1); }

UILoadingTip::UILoadingTip(UIScreen* owner) : UIControl(owner) {
  background_color = Color{0, 0, 0, 180};
  set_parent_alignment(align::Bottom);
  set_size(Size((f32)MAX_SCREEN_UNITS, native_resolution_y(1500.0f)));
  cap_hint_ = make_ref<UICaption>(owner, "", Color{255, 255, 60, 255}, UICaption::CaptionStyle::LoadingTip);
  cap_hint_->set_parent_alignment(align::Top);
  cap_hint_->margins.set_top(native_resolution_y(150.0f));
  cap_hint_->set_position(native_resolution(Vector2(TIP_LEFT_MARGIN, 0)));
  cap_hint_->set_text_resource_id("LBL_TIP");
  controls().add(cap_hint_);
  cap_hint_message_ = make_ref<UICaption>(owner, "", Color{116, 227, 255, 255}, UICaption::CaptionStyle::LoadingTip);
  cap_hint_message_->set_position(native_resolution(Vector2(TIP_LEFT_MARGIN, 500.0f)));
  cap_hint_message_->set_line_spacing(native_resolution_y(50.0f));
  cap_hint_message_->set_horizontal_alignment(HorizontalTextAlignment::Left);
  controls().add(cap_hint_message_);
}

i32 UILoadingTip::message_size() const {
  i32 n = 0;
  StrView t = cap_hint_message_->text().view();
  for (u32 i = 0; i < t.len; ++i)
    if (((u8)t[i] & 0xC0) != 0x80) n++;  // count UTF-8 lead bytes
  return n;
}

bool UILoadingTip::available_for_current_locale() { return language_manager::contains(hint_res(0)); }

void UILoadingTip::initialize_hint_text() { cap_hint_message_->set_text(next_hint()); }

String UILoadingTip::next_hint() {
  SnailsGame* g = SnailsGame::instance();
  PlayerProfile* p = g ? g->profiles().current_profile() : nullptr;
  if (!p) return String();
  p->last_hint_message_seen++;
  if (p->last_hint_message_seen > HINT_COUNT) p->last_hint_message_seen = 1;
  return language_manager::get_string(hint_res(p->last_hint_message_seen - 1));  // not saved, as in the original
}

}  // namespace snails
