#pragma once
// Platform layer (docs/PLAN.md section 3): everything the engine needs from the OS. One
// implementation per platform (macos/, later vita/, linux/, null/). No third-party libraries.

#include "core/types.h"

namespace brain { class GfxDevice; }

namespace plat {

using brain::f32;
using brain::f64;
using brain::i32;
using brain::u32;
using brain::u8;

struct Config {
  const char* title = "Snails";
  u32 width = 1280;  // window size in points
  u32 height = 720;
  bool fullscreen = false;
  bool vsync = true;
};

bool init(const Config& config);
// The game-settings platform whose <Condition>s apply: "MacOSX" on desktops (the FNA build's branch on
// every desktop), "PSMobile" on the Vita (the original's PlayStation Mobile target: 960 x 544, pad and
// touch).
const char* settings_platform();
void shutdown();
// Pumps OS events and updates the input state. Returns false once the user asked to quit.
bool poll_events();
void set_fullscreen(bool fullscreen);
bool app_active();  // the window has focus (Game.IsActive)
bool is_fullscreen();
f64 time_seconds();  // monotonic

// --- Graphics -----------------------------------------------------------------------------------
// The device for the window (Metal on macOS). Owned by the platform layer; valid after init.
brain::GfxDevice* gfx_device();
void drawable_size(u32& width, u32& height);  // backbuffer size in pixels

// --- Input --------------------------------------------------------------------------------------
// Key codes are XNA's Keys values (Windows virtual-key codes), so ported code uses them unchanged.
namespace keys {
enum : u8 {
  Back = 8, Tab = 9, Enter = 13, Escape = 27, Space = 32, PageUp = 33, PageDown = 34, End = 35, Home = 36,
  Left = 37, Up = 38, Right = 39, Down = 40, Delete = 46, D0 = 48, D9 = 57, A = 65, Z = 90,
  F1 = 112, F12 = 123, LeftShift = 160, RightShift = 161, LeftControl = 162, RightControl = 163,
  LeftAlt = 164, RightAlt = 165,
};
}

// XNA Buttons bit values.
namespace buttons {
enum : u32 {
  DPadUp = 0x1, DPadDown = 0x2, DPadLeft = 0x4, DPadRight = 0x8, Start = 0x10, Back = 0x20,
  LeftStick = 0x40, RightStick = 0x80, LeftShoulder = 0x100, RightShoulder = 0x200, BigButton = 0x800,
  A = 0x1000, B = 0x2000, X = 0x4000, Y = 0x8000,
};
}

struct KeyboardState {
  u8 down[32];  // bit per XNA key code
  bool is_down(u8 key) const { return (down[key >> 3] >> (key & 7)) & 1; }
};

struct MouseState {
  i32 x = 0, y = 0;   // backbuffer pixels
  bool left = false, right = false, middle = false;
  i32 wheel = 0;      // accumulated, 120 per notch like XNA
  u32 left_presses = 0, right_presses = 0, middle_presses = 0;  // button-down events seen
};

struct GamePadState {
  bool connected = false;
  u32 buttons = 0;
  f32 left_x = 0, left_y = 0, right_x = 0, right_y = 0;  // -1..1, y up
  f32 left_trigger = 0, right_trigger = 0;
};

// The first two fingers on a touch screen (the Vita's front panel), in backbuffer pixels.
struct TouchState {
  bool active = false, second = false;
  f32 x = 0, y = 0, x2 = 0, y2 = 0;
  u32 presses = 0;            // first-finger downs seen (see MouseState)
  f32 press_x = 0, press_y = 0;
};

const KeyboardState& keyboard();
const TouchState& touch();
const MouseState& mouse();
const GamePadState& gamepad(u32 index);  // index 0..3
// Moves the mouse pointer (backbuffer pixels), like Mouse.SetPosition.
void set_mouse_position(i32 x, i32 y);
// Characters typed since the last poll (UTF-32), for text entry.
u32 text_input(u32* out, u32 max);

// --- Audio --------------------------------------------------------------------------------------
// The callback fills `frames` interleaved stereo float samples; it runs on the audio thread.
typedef void (*AudioCallback)(f32* out, u32 frames, void* user);
bool audio_start(u32 sample_rate, AudioCallback callback, void* user);
void audio_stop();

// --- Files and threads --------------------------------------------------------------------------
// Directory for saves and settings (created if needed), without a trailing slash.
const char* user_dir();
// Directory holding the content packs.
const char* content_dir();
// The user's preferred language as a two-letter ISO 639-1 code ("en", "pt", ...).
const char* preferred_language();

struct Mutex;
Mutex* mutex_create();
void mutex_destroy(Mutex* m);
void mutex_lock(Mutex* m);
void mutex_unlock(Mutex* m);

}  // namespace plat
