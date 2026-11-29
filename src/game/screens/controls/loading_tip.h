#pragma once
// Port of SnailsEngine/Screens/CommonControls/UILoadingTip.cs: the "Tip" band shown while a stage
// loads, cycling through MSG_HINT1..10 with the profile's LastHintMessageSeen.

#include "screens/controls/common.h"

namespace snails {

class UILoadingTip : public UIControl {
 public:
  static constexpr f32 TIP_LEFT_MARGIN = 200.0f;
  static constexpr i32 HINT_COUNT = 10;
  explicit UILoadingTip(UIScreen* owner);
  i32 message_size() const;  // Text.Length: characters, not bytes
  static bool available_for_current_locale();
  void initialize_hint_text();

 private:
  String next_hint();
  Ref<UICaption> cap_hint_message_, cap_hint_;
};

}  // namespace snails
