#pragma once
// InputSource over the platform layer: raw device state mapped into game coordinates.

#include "input/input.h"

namespace plat {

class PlatformInputSource : public brain::InputSource {
 public:
  // The rectangle of the backbuffer the game is drawn into (letterbox) and the game's virtual size:
  // mouse and touch positions are mapped from one to the other, so the game sees the 1280 x 720
  // coordinates the original's back buffer had.
  void set_view(const brain::Rectangle& viewport, brain::f32 virtual_w, brain::f32 virtual_h);

  brain::RawMouse mouse() override;
  brain::RawKeyboard keyboard() override;
  brain::RawGamePad gamepad(brain::i32 index) override;
  brain::RawTouch touch() override;
  void set_mouse_position(brain::i32 x, brain::i32 y) override;
  void set_vibration(brain::i32 index, brain::f32 left, brain::f32 right) override;
  bool app_active() override;

 private:
  brain::Rectangle viewport_{0, 0, 1280, 720};
  brain::f32 vw_ = 1280, vh_ = 720;
};

}  // namespace plat
