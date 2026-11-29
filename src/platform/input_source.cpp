#include "input_source.h"

#include <string.h>

#include "platform.h"

namespace plat {

using namespace brain;

void PlatformInputSource::set_view(const Rectangle& viewport, f32 vw, f32 vh) {
  viewport_ = viewport;
  vw_ = vw;
  vh_ = vh;
}

RawMouse PlatformInputSource::mouse() {
  const MouseState& m = plat::mouse();
  RawMouse r;
  r.x = viewport_.width ? (f32)(m.x - viewport_.x) * vw_ / (f32)viewport_.width : 0;
  r.y = viewport_.height ? (f32)(m.y - viewport_.y) * vh_ / (f32)viewport_.height : 0;
  r.left = m.left;
  r.right = m.right;
  r.middle = m.middle;
  r.wheel = m.wheel;
  r.left_presses = m.left_presses;
  r.right_presses = m.right_presses;
  r.middle_presses = m.middle_presses;
  return r;
}

RawKeyboard PlatformInputSource::keyboard() {
  RawKeyboard k;
  memcpy(k.down, plat::keyboard().down, sizeof k.down);
  return k;
}

RawGamePad PlatformInputSource::gamepad(i32 index) {
  const GamePadState& p = plat::gamepad((u32)index);
  RawGamePad g;
  g.connected = p.connected;
  g.buttons = p.buttons;  // platform buttons use the XNA bit values
  g.left_x = p.left_x;
  g.left_y = p.left_y;
  g.right_x = p.right_x;
  g.right_y = p.right_y;
  g.left_trigger = p.left_trigger;
  g.right_trigger = p.right_trigger;
  return g;
}

RawTouch PlatformInputSource::touch() {
  const TouchState& t = plat::touch();
  auto to_game = [&](f32 x, f32 y) {
    return Vector2(viewport_.width ? (x - viewport_.x) * vw_ / (f32)viewport_.width : 0,
                   viewport_.height ? (y - viewport_.y) * vh_ / (f32)viewport_.height : 0);
  };
  RawTouch r;
  r.active = t.active;
  r.position = to_game(t.x, t.y);
  r.second = t.second;
  r.position2 = to_game(t.x2, t.y2);
  r.presses = t.presses;
  r.press_position = to_game(t.press_x, t.press_y);
  return r;
}

void PlatformInputSource::set_mouse_position(i32 x, i32 y) {
  f32 px = (f32)viewport_.x + (f32)x * (f32)viewport_.width / vw_;
  f32 py = (f32)viewport_.y + (f32)y * (f32)viewport_.height / vh_;
  plat::set_mouse_position((i32)px, (i32)py);
}

void PlatformInputSource::set_vibration(i32, f32, f32) {}  // not wired up on macOS yet

bool PlatformInputSource::app_active() { return plat::app_active(); }

}  // namespace plat
