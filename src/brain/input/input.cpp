#include "input/input.h"

#include <math.h>

#include "game_services.h"

namespace brain {

u32 KeyboardInput::pressed_keys(u8* out, u32 max) const {
  u32 n = 0;
  for (u32 k = 0; k < 256 && n < max; ++k)
    if (current_.is_down((u8)k)) out[n++] = (u8)k;
  return n;
}

// FNA's GamePad dead zones (the XInput values XNA used) in IndependentAxes mode.
static f32 exclude_axis_dead_zone(f32 v, f32 dz) {
  if (v < -dz) v += dz;
  else if (v > dz) v -= dz;
  else return 0.0f;
  return v / (1.0f - dz);
}

GamePadState gamepad_state_from_raw(const RawGamePad& raw) {
  using namespace xna_buttons;
  constexpr f32 LEFT_DZ = 7849.0f / 32768.0f, RIGHT_DZ = 8689.0f / 32768.0f, TRIGGER = 30.0f / 255.0f;
  GamePadState s;
  s.connected = raw.connected;
  if (!raw.connected) return s;
  s.left_stick = Vector2(exclude_axis_dead_zone(raw.left_x, LEFT_DZ), exclude_axis_dead_zone(raw.left_y, LEFT_DZ));
  s.right_stick = Vector2(exclude_axis_dead_zone(raw.right_x, RIGHT_DZ), exclude_axis_dead_zone(raw.right_y, RIGHT_DZ));
  s.left_trigger = raw.left_trigger;
  s.right_trigger = raw.right_trigger;
  s.buttons = raw.buttons & ~(LeftTrigger | RightTrigger | LeftThumbstickLeft | LeftThumbstickRight | LeftThumbstickUp |
                              LeftThumbstickDown | RightThumbstickLeft | RightThumbstickRight | RightThumbstickUp |
                              RightThumbstickDown);
  if (raw.left_trigger > TRIGGER) s.buttons |= LeftTrigger;
  if (raw.right_trigger > TRIGGER) s.buttons |= RightTrigger;
  if (s.left_stick.x < 0) s.buttons |= LeftThumbstickLeft;
  if (s.left_stick.x > 0) s.buttons |= LeftThumbstickRight;
  if (s.left_stick.y > 0) s.buttons |= LeftThumbstickUp;
  if (s.left_stick.y < 0) s.buttons |= LeftThumbstickDown;
  if (s.right_stick.x < 0) s.buttons |= RightThumbstickLeft;
  if (s.right_stick.x > 0) s.buttons |= RightThumbstickRight;
  if (s.right_stick.y > 0) s.buttons |= RightThumbstickUp;
  if (s.right_stick.y < 0) s.buttons |= RightThumbstickDown;
  return s;
}

bool GamePadInput::set_vibration(f32 left, f32 right) {
  if (allow_vibration && current_.connected) {
    src_.set_vibration(player_index, left, right);
    return true;
  }
  return false;
}

i32 GamePadInput::check_action_start_pressed() {
  for (i32 i = 0; i < 4; ++i)
    if (gamepad_state_from_raw(src_.gamepad(i)).is_down(xna_buttons::Start)) return i;
  return -1;
}

bool GamePadInput::skip_any() {
  for (i32 i = 0; i < 4; ++i)
    if (gamepad_state_from_raw(src_.gamepad(i)).is_down(xna_buttons::A)) return true;
  return false;
}

i32 GamePadInput::is_controller_connected(i32 preferred) {
  if (src_.gamepad(preferred).connected) return preferred;
  for (i32 i = 0; i < 4; ++i)
    if (src_.gamepad(i).connected) return i;
  return -1;
}

// --- Touch -----------------------------------------------------------------------------------------

void TouchInput::update(const BrainGameTime& t) {
  f64 dt = t.elapsed_real().total_ms();
  gestures_ = 0;
  RawTouch raw = src_.touch();
  // A tap that started and ended since the last sample reads as one sample down at its start, so
  // the release (and the Tap gesture) comes on the next sample.
  if (!raw.active && !was_active_ && raw.presses != last_presses_) {
    raw.active = true;
    raw.position = raw.press_position;
    raw.second = false;
  }
  last_presses_ = raw.presses;
  previous_state_ = state_ == State::Invalid ? previous_state_ : state_;
  since_last_tap_ms_ += dt;

  if (raw.active) {
    if (!was_active_) {  // finger down
      state_ = State::Pressed;
      start_ = last_pos_ = raw.position;
      down_ms_ = 0;
      dragging_ = held_ = false;
      drag_kind_ = 0;
      velocity_ = Vector2();
    } else {
      down_ms_ += dt;
      state_ = raw.position != position_ ? State::Moved : State::Pressed;
      if (dt > 0) velocity_ = (raw.position - last_pos_) * (f32)(1000.0 / dt);
      last_pos_ = raw.position;
      Vector2 d = raw.position - start_;
      if (!dragging_ && d.length() > DRAG_THRESHOLD) {
        dragging_ = true;
        drag_kind_ = fabsf(d.x) > fabsf(d.y) * 2 ? HORIZONTAL_DRAG : fabsf(d.y) > fabsf(d.x) * 2 ? VERTICAL_DRAG : FREE_DRAG;
      }
      if (dragging_ && raw.position != position_) gestures_ |= drag_kind_;
      if (!dragging_ && !held_ && down_ms_ >= HOLD_MS) {
        held_ = true;
        gestures_ |= HOLD;
      }
    }
    position_ = raw.position;
    // Pinch: two fingers.
    if (raw.second) {
      if (pinching_) {
        pinch_prev_distance_ = Vector2::distance(prev_p1_, prev_p2_);
        pinch_distance_ = Vector2::distance(raw.position, raw.position2);
        pinch_center_ = (raw.position + raw.position2) / 2;
        gestures_ |= PINCH;
      }
      pinching_ = true;
      prev_p1_ = raw.position;
      prev_p2_ = raw.position2;
    } else if (pinching_) {
      pinching_ = false;
      gestures_ |= PINCH_COMPLETE;
    }
  } else if (was_active_) {  // finger up
    state_ = State::Released;
    if (dragging_) {
      gestures_ |= DRAG_COMPLETE;
      if (velocity_.length() >= FLICK_MIN_SPEED) {
        gestures_ |= FLICK;
        flick_delta_ = velocity_;
      }
    } else if (!held_) {
      if (since_last_tap_ms_ <= DOUBLE_TAP_MS) {
        gestures_ |= DOUBLE_TAP;
        since_last_tap_ms_ = 1e9;
      } else {
        gestures_ |= TAP;
        since_last_tap_ms_ = 0;
      }
    }
  } else {
    state_ = State::Invalid;
  }
  was_active_ = raw.active;
}

// --- InputBase -------------------------------------------------------------------------------------

MouseInput* InputBase::mouse_ = nullptr;
KeyboardInput* InputBase::keyboard_ = nullptr;
GamePadInput* InputBase::gamepad_ = nullptr;
TouchInput* InputBase::touch_ = nullptr;
InputBase* InputBase::current_ = nullptr;

InputBase::~InputBase() {
  if (current_ == this) current_ = nullptr;
}

void InputBase::destroy_devices() {
  delete mouse_;
  delete keyboard_;
  delete gamepad_;
  delete touch_;
  mouse_ = nullptr;
  keyboard_ = nullptr;
  gamepad_ = nullptr;
  touch_ = nullptr;
}

void InputBase::initialize(const Config& c) {
  motion_pointer_down_ = true;
  prev_motion_pointer_down_ = true;
  controller_index_ = c.controller_index;
  if (c.use_mouse && !mouse_) mouse_ = new MouseInput(src_);
  if (c.use_keyboard && !keyboard_) keyboard_ = new KeyboardInput(src_);
  if (c.use_gamepad && !gamepad_) gamepad_ = new GamePadInput(src_, c.controller_index);
  if (c.use_touch && !touch_) {
    touch_ = new TouchInput(src_);
    motion_pointer_down_ = false;
    prev_motion_pointer_down_ = true;
  }
}

void InputBase::update_devices(const BrainGameTime& t) {
  if (mouse_) mouse_->update();
  if (keyboard_) keyboard_->update();
  if (gamepad_) gamepad_->update();
  if (touch_) touch_->update(t);
}

void InputBase::update(const BrainGameTime& t) {
  using namespace xna_buttons;
  reset();
  if (mouse_) {
    actions &= ~AcceptUp;
    if (mouse_->clicked(MOUSE_LEFT)) actions |= Accept;
    if (mouse_->down(MOUSE_LEFT)) actions |= AcceptDown | Start;
    if (mouse_->released(MOUSE_LEFT)) {
      actions &= ~AcceptDown;
      actions |= AcceptUp;
    }
    if (mouse_->down(MOUSE_RIGHT)) actions |= Start;
    Vector2 p = mouse_->position();  // ViewportRatioX/Y are 1 in the original
    motion_position = auxiliary_motion_position = p;
    if (motion_position != prev_motion_position) {
      actions |= CursorMotion;
      prev_motion_position = motion_position;
    }
  }
  if (gamepad_ && (services().settings.use_gamepad || !mouse_)) {  // the gamepad mode, or no mouse at all
    GamePadInput& g = *gamepad_;
    if (g.clicked(A)) actions |= Accept;
    if (g.clicked(X)) actions |= Cancel;
    if (g.clicked(Y)) actions |= Cancel;
    if (g.clicked(B) || g.clicked(xna_buttons::Back)) actions |= InputBase::Back;
    motion_position = g.left_thumb();
    auxiliary_motion_position = g.right_thumb();
    if (motion_position != Vector2() || auxiliary_motion_position != Vector2()) actions |= CursorMotion;
    struct { u32 button, action; } held[] = {
        {DPadUp, CursorUp}, {DPadDown, CursorDown}, {DPadLeft, CursorLeft}, {DPadRight, CursorRight}};
    for (auto& h : held)
      if (g.pressed(h.button)) { actions |= h.action; actions &= ~CursorMotion; }
    struct { u32 button, action; } clicks[] = {{DPadUp, CursorUpClicked}, {DPadDown, CursorDownClicked},
                                               {DPadLeft, CursorLeftClicked}, {DPadRight, CursorRightClicked}};
    for (auto& c : clicks)
      if (g.clicked(c.button)) { actions |= c.action; actions &= ~CursorMotion; }
    if (g.released(DPadLeft)) { actions |= CursorLeftReleased; actions &= ~CursorMotion; }
    if (g.released(DPadRight)) { actions |= CursorRightReleased; actions &= ~CursorMotion; }
    if (g.pressed(xna_buttons::Start)) actions |= InputBase::Start;
    if (g.released(LeftShoulder) || g.released(LeftTrigger)) actions |= Prev;
    if (g.released(RightShoulder) || g.released(RightTrigger)) actions |= Next;
    if (g.disconnected() && !check_for_controller_) check_for_controller_ = true;
    if (check_for_controller_) {
      i32 idx = g.is_controller_connected(controller_index_);
      if (idx != -1) {
        g.player_index = idx;
        controller_index_ = idx;
        check_for_controller_ = false;
      }
    }
  }
  if (keyboard_) {
    KeyboardInput& k = *keyboard_;
    if (k.key_pressed(xna_keys::Enter)) actions |= Accept;
    if (k.key_pressed(xna_keys::Up)) actions |= CursorUpClicked;
    if (k.key_pressed(xna_keys::Down)) actions |= CursorDownClicked;
    if (k.key_pressed(xna_keys::Left)) actions |= CursorLeftClicked;
    if (k.key_pressed(xna_keys::Right)) actions |= CursorRightClicked;
    if (k.key_pressed(xna_keys::Back)) actions |= InputBase::Back;
    if (k.key_pressed(xna_keys::Escape)) actions |= Cancel | InputBase::Back;
    if (k.key_down(xna_keys::Up)) actions |= CursorUp;
    if (k.key_down(xna_keys::Down)) actions |= CursorDown;
    if (k.key_down(xna_keys::Left)) actions |= CursorLeft;
    if (k.key_down(xna_keys::Right)) actions |= CursorRight;
    if (k.key_released(xna_keys::Left)) actions |= CursorLeftReleased;
    if (k.key_released(xna_keys::Right)) actions |= CursorRightReleased;
  }
  if (touch_) {
    TouchInput& tc = *touch_;
    prev_motion_pointer_down_ = motion_pointer_down_;
    flick_delta = Vector2();
    touch_positioned = tc.can_get_position();
    if (tc.can_get_position()) {
      motion_position = tc.touch_position();
      if (motion_position != Vector2()) actions |= CursorMotion;
    } else if (!services().settings.use_gamepad || services().settings.use_mouse) {
      motion_position = Vector2();  // (in pad mode the stick's motion stays)
    }
    if (tc.was_pressed() || tc.has_moved()) {
      motion_pointer_down_ = true;
      actions |= AcceptDown;
    }
    if (tc.was_released()) {
      motion_pointer_down_ = false;
      actions &= ~AcceptDown;
      actions |= AcceptUp | DragComplete;
    }
    if (tc.is_tapping()) actions |= Accept | AcceptUp;
    if (tc.is_double_tapping()) actions |= DoubleTap | InputBase::Start;
    // The original also reads the phone's Back button (GamePad One, Buttons.Back) here.
    if (gamepad_state_from_raw(src_.gamepad(0)).is_down(xna_buttons::Back)) actions |= Cancel | InputBase::Back;
    if (tc.start_dragging()) {
      actions |= FreeDrag;
      if (tc.is_horizontal_drag()) actions |= HorizontalDrag;
      if (tc.is_vertical_drag()) actions |= VerticalDrag;
    }
    if (tc.end_dragging()) actions |= DragComplete;
    if (tc.has_flick()) {
      actions |= Flick;
      flick_delta = tc.flick_delta();
    }
  }
  // A pad has no pointer to lift: without this a finger released before the switch to the pad left the pointer "up",
  // which cleared the menu focus every frame (the focus is only taken while the pointer is down).
  if (services().settings.use_gamepad && !services().settings.use_mouse && !touch_positioned) motion_pointer_down_ = true;
  if (actions == None) time_idle_ms_ += t.elapsed_real().total_ms();
  else time_idle_ms_ = 0;
}

void InputBase::set_motion_position(Vector2 p) {
  if (src_.app_active() && mouse_) {  // only with focus, or the mouse jumps in another app
    mouse_->set_position((i32)p.x, (i32)p.y);
    motion_position = p;
  }
}

Vector2 InputBase::motion_position_now() { return mouse_ ? mouse_->updated_position() : Vector2(); }

bool InputBase::check_action_start_pressed() {
  if (gamepad_) {
    i32 idx = gamepad_->check_action_start_pressed();
    if (idx != -1) {
      gamepad_->player_index = idx;
      controller_index_ = idx;
    }
    if (idx != -1) return true;
  }
  // Any other way to start (the intro's "press any button"): the pad's A and Start edges, a click, a tap.
  if (gamepad_ && gamepad_->activity()) return true;
  if (mouse_ && mouse_->pressed(MOUSE_LEFT)) return true;
  if (touch_ && touch_->check_action_start_pressed()) return true;
  return has(InputBase::Start) || has(Accept);
}

// --- Recorder ------------------------------------------------------------------------------------

void InputRecorderStream::append(f64 ms, u64 action, Vector2 position) {
  if (!items_.empty() && items_.back().action == action && items_.back().position == position) return;
  Item& it = items_.push();
  it.ms = ms;
  it.action = action;
  it.position = position;
}

void InputRecorder::update(const BrainGameTime& t, u64 action, Vector2 position) {
  if (!is_active()) return;
  if (state_ == State::Recording) {
    elapsed_ += t.elapsed_game().total_ms();
    stream_.append(elapsed_, action, position);
    return;
  }
  if (position_ < (i32)stream_.count()) {
    elapsed_ += t.elapsed_game().total_ms();
    while (stream_[(u32)position_].ms < elapsed_) {
      position_++;
      if (position_ >= (i32)stream_.count()) break;
    }
  }
  if (position_ >= (i32)stream_.count()) stop();
}

void ControllerRumble::update(const BrainGameTime& t) {
  if (!enabled_) return;
  if (timer_ > 0) {
    timer_ -= t.elapsed_game().milliseconds();
    return;
  }
  timer_ = 5;
  left_ -= 0.1f;
  right_ -= 0.1f;
  if (left_ < 0) left_ = 0;
  if (right_ < 0) right_ = 0;
  if (left_ == 0 && right_ == 0) {
    enabled_ = false;
    timer_ = 0;
  }
  if (pad_) pad_->set_vibration(left_, right_);
}

void ControllerRumble::add_effect(i32 duration, f32 left, f32 right) {
  enabled_ = true;
  left_ = left;
  right_ = right;
  timer_ = duration;
  if (pad_) pad_->set_vibration(left_, right_);
}

}  // namespace brain
