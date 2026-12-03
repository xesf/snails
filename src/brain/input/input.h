#pragma once
// Port of BrainEngine.Input: MouseInput, KeyboardInput, GamePadInput, TouchInput, InputBase,
// InputRecorder(+Stream) and ControllerRumble.
//
// Devices read raw state through InputSource, which the engine implements over the platform layer
// (and tests implement with scripted states). Raw values are converted the way XNA/FNA did: mouse
// positions are already in game (back buffer) coordinates, sticks get XNA's independent-axes dead
// zones, triggers count as buttons past XInput's threshold.

#include "core/array.h"
#include "core/game_time.h"
#include "core/math.h"

namespace brain {

// XNA Buttons bit values.
namespace xna_buttons {
enum : u32 {
  DPadUp = 0x1, DPadDown = 0x2, DPadLeft = 0x4, DPadRight = 0x8, Start = 0x10, Back = 0x20, LeftStick = 0x40,
  RightStick = 0x80, LeftShoulder = 0x100, RightShoulder = 0x200, BigButton = 0x800, A = 0x1000, B = 0x2000,
  X = 0x4000, Y = 0x8000, LeftThumbstickLeft = 0x200000, RightTrigger = 0x400000, LeftTrigger = 0x800000,
  RightThumbstickUp = 0x1000000, RightThumbstickDown = 0x2000000, RightThumbstickRight = 0x4000000,
  RightThumbstickLeft = 0x8000000, LeftThumbstickUp = 0x10000000, LeftThumbstickDown = 0x20000000,
  LeftThumbstickRight = 0x40000000,
};
}

// XNA Keys values (Windows virtual-key codes), the ones the engine and game name.
namespace xna_keys {
enum : u8 {
  Back = 8, Tab = 9, Enter = 13, Escape = 27, Space = 32, Left = 37, Up = 38, Right = 39, Down = 40, Delete = 46,
  LeftShift = 160, RightShift = 161, LeftControl = 162, RightControl = 163,
};
}

struct RawMouse {
  f32 x = 0, y = 0;  // game coordinates (the original's back buffer: 1280 x 720)
  bool left = false, right = false, middle = false;
  i32 wheel = 0;
  // Button-down events counted by the platform, so a press released before the next sample (a
  // trackpad tap-to-click, a fast click) is still seen as one sample down. 0 when not counted.
  u32 left_presses = 0, right_presses = 0, middle_presses = 0;
};
struct RawKeyboard {
  u8 down[32] = {};
  bool is_down(u8 k) const { return (down[k >> 3] >> (k & 7)) & 1; }
};
struct RawGamePad {
  bool connected = false;
  u32 buttons = 0;  // face, shoulder, stick and d-pad bits; triggers and stick directions are derived
  f32 left_x = 0, left_y = 0, right_x = 0, right_y = 0;  // raw -1..1, y up
  f32 left_trigger = 0, right_trigger = 0;
};
enum class TouchPhase : u8 { Released, Pressed, Moved };
struct RawTouch {
  bool active = false;  // a finger (the first) is on the screen
  Vector2 position;     // game coordinates
  bool second = false;  // a second finger, for pinch
  Vector2 position2;
  u32 presses = 0;        // first-finger downs counted by the platform (see RawMouse)
  Vector2 press_position; // where the last of them started
};

class InputSource {
 public:
  virtual ~InputSource() = default;
  virtual RawMouse mouse() = 0;
  virtual RawKeyboard keyboard() = 0;
  virtual RawGamePad gamepad(i32 index) = 0;
  virtual RawTouch touch() = 0;
  virtual void set_mouse_position(i32 x, i32 y) = 0;
  virtual void set_vibration(i32 index, f32 left, f32 right) = 0;
  virtual bool app_active() = 0;  // BrainGame.Instance.IsActive
};

enum MouseButton : u8 { MOUSE_LEFT = 1, MOUSE_MIDDLE = 2, MOUSE_RIGHT = 4 };

class MouseInput {
 public:
  explicit MouseInput(InputSource& src) : src_(src) { current_ = src.mouse(); }
  // Samples the source once per tick. A button pressed and released since the last sample (the
  // platform counted the press but the level is up again) reads as down for this sample, so the
  // release edge comes on the next one: XNA's level-only Mouse.GetState dropped such clicks.
  void update() {
    previous_ = current_;
    current_ = src_.mouse();
    latch(current_.left, previous_.left, current_.left_presses, previous_.left_presses);
    latch(current_.right, previous_.right, current_.right_presses, previous_.right_presses);
    latch(current_.middle, previous_.middle, current_.middle_presses, previous_.middle_presses);
    if (warped_) {  // the game's own cursor move (a pad driving the pointer) is not the player using the mouse
      f32 dx = current_.x - (f32)warp_x_, dy = current_.y - (f32)warp_y_;
      if (dx * dx + dy * dy <= 9.0f) {
        previous_.x = current_.x;
        previous_.y = current_.y;
      } else {
        warped_ = false;
      }
    }
  }
  i32 x() const { return (i32)current_.x; }
  i32 y() const { return (i32)current_.y; }
  Vector2 position() const { return Vector2((f32)(i32)current_.x, (f32)(i32)current_.y); }  // XNA: integers
  // Mouse.GetState().X/Y mid-tick: only the position, so the buttons stay those of update().
  Vector2 updated_position() {
    RawMouse m = src_.mouse();
    current_.x = m.x;
    current_.y = m.y;
    return position();
  }
  i32 scroll_wheel() const { return current_.wheel; }
  i32 scroll_wheel_transformed() const { return ((current_.wheel - previous_.wheel) / 120) * -1; }
  bool clicked(MouseButton b) const { return was(previous_, b) && !was(current_, b); }  // same as released
  bool down(MouseButton b) const { return was(current_, b); }
  bool pressed(MouseButton b) const { return was(current_, b) && !was(previous_, b); }
  bool released(MouseButton b) const { return was(previous_, b) && !was(current_, b); }
  // The player used the mouse this sample: it moved more than 2 pixels or a button went down.
  bool activity() const {
    f32 dx = current_.x - previous_.x, dy = current_.y - previous_.y;
    return dx * dx + dy * dy > 4.0f || pressed(MOUSE_LEFT) || pressed(MOUSE_RIGHT) || pressed(MOUSE_MIDDLE) ||
           current_.wheel != previous_.wheel;
  }
  void set_position(i32 x, i32 y) {
    src_.set_mouse_position(x, y);
    warp_x_ = x;
    warp_y_ = y;
    warped_ = true;
  }

 private:
  i32 warp_x_ = 0, warp_y_ = 0;
  bool warped_ = false;
  static void latch(bool& down, bool was_down, u32 presses, u32 previous_presses) {
    if (presses != previous_presses && !down && !was_down) down = true;
  }
  static bool was(const RawMouse& m, MouseButton b) {
    return b == MOUSE_LEFT ? m.left : b == MOUSE_RIGHT ? m.right : m.middle;
  }
  InputSource& src_;
  RawMouse previous_, current_;
};

class KeyboardInput {
 public:
  explicit KeyboardInput(InputSource& src) : src_(src) { current_ = src.keyboard(); }
  void update() { previous_ = current_; current_ = src_.keyboard(); }
  bool control_down() const { return current_.is_down(xna_keys::LeftControl) || current_.is_down(xna_keys::RightControl); }
  bool shift_down() const { return current_.is_down(xna_keys::LeftShift) || current_.is_down(xna_keys::RightShift); }
  bool key_down(u8 k) const { return current_.is_down(k); }
  bool key_pressed(u8 k) const { return !previous_.is_down(k) && current_.is_down(k); }
  bool key_released(u8 k) const { return previous_.is_down(k) && !current_.is_down(k); }
  bool any_key_pressed() const {  // a key went down this sample
    for (u32 i = 0; i < 32; ++i)
      if (current_.down[i] & (u8)~previous_.down[i]) return true;
    return false;
  }
  u32 pressed_keys(u8* out, u32 max) const;  // GetPressedKeys (keys currently down), ascending

 private:
  InputSource& src_;
  RawKeyboard previous_, current_;
};

// XNA GamePadState after the platform's raw values: dead zones, trigger and stick-direction buttons.
struct GamePadState {
  bool connected = false;
  u32 buttons = 0;
  Vector2 left_stick, right_stick;
  f32 left_trigger = 0, right_trigger = 0;
  bool is_down(u32 b) const { return (buttons & b) != 0; }
};
GamePadState gamepad_state_from_raw(const RawGamePad& raw);

class GamePadInput {
 public:
  GamePadInput(InputSource& src, i32 player_index) : player_index(player_index), src_(src) {
    current_ = gamepad_state_from_raw(src.gamepad(player_index));
  }
  i32 player_index;
  bool allow_vibration = false;
  void update() { previous_ = current_; current_ = gamepad_state_from_raw(src_.gamepad(player_index)); }
  bool connected() const { return current_.connected; }
  bool disconnected() const { return !current_.connected; }
  bool clicked(u32 b) const { return current_.connected && current_.is_down(b) && !previous_.is_down(b); }
  bool pressed(u32 b) const { return current_.connected && current_.is_down(b); }
  bool released(u32 b) const { return current_.connected && !current_.is_down(b) && previous_.is_down(b); }
  Vector2 left_thumb() const { return current_.connected ? current_.left_stick : Vector2(); }
  Vector2 right_thumb() const { return current_.connected ? current_.right_stick : Vector2(); }
  // The player used the pad this sample: a button went down, or a stick or trigger is pushed well past
  // its dead zone.
  bool activity() const {
    if (!current_.connected) return false;
    if (current_.buttons & ~previous_.buttons) return true;
    return current_.left_stick.length() > 0.5f || current_.right_stick.length() > 0.5f ||
           current_.left_trigger > 0.5f || current_.right_trigger > 0.5f;
  }
  bool stop_vibration() { return set_vibration(0, 0); }
  bool set_vibration(f32 left, f32 right);
  i32 check_action_start_pressed();  // first pad 0..3 holding Start, or -1
  bool skip_any();                   // any pad holding A
  i32 is_controller_connected(i32 preferred);

 private:
  InputSource& src_;
  GamePadState previous_, current_;
};

// TouchPanel with the gestures the game enables (Tap, DoubleTap, Hold, FreeDrag, Horizontal/VerticalDrag,
// Pinch, PinchComplete, Flick, DragComplete), recognised from raw touches.
class TouchInput {
 public:
  explicit TouchInput(InputSource& src) : src_(src) { last_presses_ = src.touch().presses; }
  void update(const BrainGameTime& t);

  bool can_get_position() const { return state_ != State::Invalid; }
  bool was_pressed() const { return state_ == State::Pressed && previous_state_ == State::Released; }
  bool is_down() const { return state_ == State::Pressed || state_ == State::Moved; }
  bool was_released() const { return state_ == State::Released; }
  bool has_moved() const { return state_ == State::Moved; }
  bool is_tapping() const { return gestures_ & TAP; }
  bool is_double_tapping() const { return gestures_ & DOUBLE_TAP; }
  bool start_dragging() const { return gestures_ & (FREE_DRAG | HORIZONTAL_DRAG | VERTICAL_DRAG); }
  bool end_dragging() const { return gestures_ & DRAG_COMPLETE; }
  bool is_horizontal_drag() const { return gestures_ & HORIZONTAL_DRAG; }
  bool is_vertical_drag() const { return gestures_ & VERTICAL_DRAG; }
  bool on_hold() const { return gestures_ & HOLD; }
  bool is_none() const { return gestures_ == 0; }
  bool has_flick() const { return gestures_ & FLICK; }
  bool start_pinching() const { return gestures_ & PINCH; }
  bool end_pinching() const { return gestures_ & PINCH_COMPLETE; }
  Vector2 flick_delta() const { return flick_delta_; }
  f32 pinch_distance() const { return pinch_distance_; }
  f32 pinch_prev_distance() const { return pinch_prev_distance_; }
  Vector2 pinch_center() const { return pinch_center_; }
  Vector2 touch_position() const { return can_get_position() ? position_ : Vector2(); }
  bool check_action_start_pressed() const { return is_tapping() || is_double_tapping(); }

  // Gesture thresholds (XNA did not document its own; these follow its observable behaviour).
  static constexpr f32 DRAG_THRESHOLD = 35.0f;      // px before a touch becomes a drag
  static constexpr f64 HOLD_MS = 1000.0;
  static constexpr f64 DOUBLE_TAP_MS = 300.0;
  static constexpr f32 FLICK_MIN_SPEED = 500.0f;    // px/s at release

 private:
  enum Gesture : u32 {
    TAP = 1, DOUBLE_TAP = 2, HOLD = 4, HORIZONTAL_DRAG = 8, VERTICAL_DRAG = 16, FREE_DRAG = 32, PINCH = 64,
    FLICK = 128, DRAG_COMPLETE = 256, PINCH_COMPLETE = 512,
  };
  enum class State : u8 { Invalid, Released, Pressed, Moved };
  InputSource& src_;
  State state_ = State::Invalid, previous_state_ = State::Released;
  u32 gestures_ = 0;
  Vector2 position_, start_, last_pos_, velocity_;
  f64 down_ms_ = 0, since_last_tap_ms_ = 1e9;
  bool dragging_ = false, held_ = false, pinching_ = false, was_active_ = false;
  u32 last_presses_ = 0;
  u32 drag_kind_ = 0;
  Vector2 flick_delta_, pinch_center_, prev_p1_, prev_p2_;
  f32 pinch_distance_ = 0, pinch_prev_distance_ = 0;
};

class InputBase {
 public:
  enum Action : u32 {
    None = 0, Accept = 0x1, Back = 0x2, Cancel = 0x40, CursorMotion = 0x80, CursorUp = 0x100, CursorDown = 0x200,
    CursorLeft = 0x400, CursorRight = 0x800, CursorUpClicked = 0x1000, CursorDownClicked = 0x2000,
    CursorLeftClicked = 0x4000, CursorRightClicked = 0x8000, AcceptDown = 0x10000, AcceptUp = 0x20000,
    CursorLeftReleased = 0x40000, CursorRightReleased = 0x80000, Start = 0x100000, FreeDrag = 0x200000,
    HorizontalDrag = 0x400000, VerticalDrag = 0x800000, DragComplete = 0x1000000, Flick = 0x2000000,
    Next = 0x4000000, Prev = 0x8000000, DoubleTap = 0x10000000,
  };
  struct Config {  // the BrainSettings flags Initialize reads
    bool use_mouse = true, use_keyboard = true, use_gamepad = false, use_touch = false;
    i32 controller_index = 0;  // BrainGame.CurrentControllerIndex
  };

  // As in the original, the devices are shared by every InputBase (static members); each screen has
  // its own InputBase over them. The last one created is InputBase.Current.
  explicit InputBase(InputSource& src) : src_(src) { current_ = this; }
  virtual ~InputBase();
  static InputBase* current() { return current_; }
  void initialize(const Config& c);  // creates the enabled devices once
  // Devices update once per frame, before the game's Update (they were GameComponents).
  static void update_devices(const BrainGameTime& t);
  static void destroy_devices();  // engine shutdown
  virtual void reset() { actions = None; }
  void reset_time_idle() { time_idle_ms_ = 0; }
  virtual void update(const BrainGameTime& t);

  u32 actions = None;
  bool has(u32 a) const { return (actions & a) == a; }
  bool none() const { return actions == 0; }
  Vector2 prev_motion_position, motion_position, auxiliary_motion_position, flick_delta;
  // A finger is on the touch screen this frame (motion_position is then its position; in pad mode it is the stick).
  bool touch_positioned = false;
  f64 time_idle_ms() const { return time_idle_ms_; }
  bool is_motion_pointer_down() const { return motion_pointer_down_; }
  bool was_motion_pointer_down() const { return prev_motion_pointer_down_; }
  i32 controller_index() const { return gamepad_ ? gamepad_->player_index : 0; }
  i32& current_controller_index() { return controller_index_; }

  static MouseInput* mouse() { return mouse_; }
  static KeyboardInput* keyboard() { return keyboard_; }
  static GamePadInput* gamepad() { return gamepad_; }
  static TouchInput* touch() { return touch_; }
  static bool with_mouse() { return mouse_ != nullptr; }

  void set_motion_position(Vector2 p);
  Vector2 motion_position_now();  // GetMotionPosition: re-reads the mouse
  bool check_action_start_pressed();
  bool skip_any() { return gamepad_ ? gamepad_->skip_any() : false; }

 protected:
  InputSource& src_;
  static MouseInput* mouse_;
  static KeyboardInput* keyboard_;
  static GamePadInput* gamepad_;
  static TouchInput* touch_;
  static InputBase* current_;
  bool check_for_controller_ = false;
  bool motion_pointer_down_ = true, prev_motion_pointer_down_ = true;
  f64 time_idle_ms_ = 0;
  i32 controller_index_ = 0;
};

class InputRecorderStream {
 public:
  struct Item {
    f64 ms = 0;
    u64 action = 0;
    Vector2 position;
  };
  u32 count() const { return items_.size(); }
  const Item& operator[](u32 i) const { return items_[i]; }
  void append(f64 ms, u64 action, Vector2 position);  // skips repeats of the last action and position
  void clear() { items_.clear(); }

 private:
  Array<Item> items_;
};

class InputRecorder {
 public:
  const InputRecorderStream& stream() const { return stream_; }
  InputRecorderStream& stream() { return stream_; }
  const InputRecorderStream::Item* current_item() const {
    return position_ < (i32)stream_.count() ? &stream_[(u32)position_] : nullptr;
  }
  bool is_active() const { return state_ != State::Stopped; }
  bool is_recording() const { return state_ == State::Recording; }
  bool is_playing() const { return state_ == State::Playing; }
  void start_recording() { state_ = State::Recording; stream_.clear(); }
  void stop() { state_ = State::Stopped; }
  void play_back() { state_ = State::Playing; rewind(); }
  void rewind() { position_ = 0; elapsed_ = 0; }
  void update(const BrainGameTime& t, u64 action, Vector2 position);

 private:
  enum class State : u8 { Stopped, Recording, Playing };
  InputRecorderStream stream_;
  f64 elapsed_ = 0;
  State state_ = State::Stopped;
  i32 position_ = 0;
};

class ControllerRumble {
 public:
  explicit ControllerRumble(GamePadInput* pad) : pad_(pad) {}
  void update(const BrainGameTime& t);
  void add_effect(i32 duration, f32 left, f32 right);

 private:
  i32 timer_ = 0;
  bool enabled_ = false;
  f32 left_ = 0, right_ = 0;
  GamePadInput* pad_;
};

}  // namespace brain
