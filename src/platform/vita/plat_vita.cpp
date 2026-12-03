// PS Vita platform layer (vitasdk): the GXM device, SceCtrl buttons and sticks as an XNA gamepad, the
// front touch panel, SceAudio output, the save and content directories, time and mutexes.

#include <psp2/apputil.h>
#include <psp2/audioout.h>
#include <psp2/ctrl.h>
#include <psp2/io/stat.h>
#include <psp2/kernel/processmgr.h>
#include <psp2/kernel/threadmgr.h>
#include <psp2/system_param.h>
#include <math.h>
#include <psp2/touch.h>
#include <pthread.h>
#include <string.h>

#include "core/log.h"
#include "gxm_device.h"
#include "platform.h"

// The packs are read whole into memory (44 MB) and decoded into textures: give newlib a large heap. 256 MB
// does not fit in a homebrew app's memory budget: the heap block fails to allocate, newlib is left with no
// heap and the first `new` throws (hardware crash dump, 2026-11-29).
extern "C" {
int _newlib_heap_size_user = 128 * 1024 * 1024;
}

using namespace brain;

namespace plat {

namespace {

GxmDevice* g_gfx = nullptr;
KeyboardState g_keyboard = {};
MouseState g_mouse;
GamePadState g_pads[4];
TouchState g_touch;
SceUInt64 g_time_start = 0;
SceTouchPanelInfo g_panel;
bool g_rear_was = false;
f32 g_rear_x = 0, g_rear_y = 0, g_rear_travel = 0;
SceUInt64 g_rear_start = 0;
i32 g_rear_tap_frames = 0;

f32 stick(u8 v) {  // 0..255, centre 128 -> -1..1
  f32 f = ((f32)v - 127.5f) / 127.5f;
  return f < -1 ? -1 : f > 1 ? 1 : f;
}

void update_pad() {
  SceCtrlData c;
  memset(&c, 0, sizeof c);
  if (sceCtrlPeekBufferPositive(0, &c, 1) < 0) return;
  GamePadState& s = g_pads[0];
  s.connected = true;
  s.buttons = 0;
  struct { u32 vita, xna; } map[] = {
      {SCE_CTRL_CROSS, buttons::A},          {SCE_CTRL_CIRCLE, buttons::B},
      {SCE_CTRL_SQUARE, buttons::X},         {SCE_CTRL_TRIANGLE, buttons::Y},
      {SCE_CTRL_LTRIGGER, buttons::LeftShoulder}, {SCE_CTRL_RTRIGGER, buttons::RightShoulder},
      {SCE_CTRL_START, buttons::Start},      {SCE_CTRL_SELECT, buttons::Back},
      {SCE_CTRL_UP, buttons::DPadUp},        {SCE_CTRL_DOWN, buttons::DPadDown},
      {SCE_CTRL_LEFT, buttons::DPadLeft},    {SCE_CTRL_RIGHT, buttons::DPadRight},
  };
  for (auto& m : map)
    if (c.buttons & m.vita) s.buttons |= m.xna;
  static u32 last_buttons = 0xFFFFFFFF, logged = 0;
  if (s.buttons != last_buttons && logged < 40) {  // diagnostics: what the game sees from the pad
    ++logged;
    BRAIN_LOG_INFO("pad: vita buttons 0x%08x -> xna 0x%08x", (unsigned)c.buttons, (unsigned)s.buttons);
  }
  last_buttons = s.buttons;
  s.left_x = stick(c.lx);
  s.left_y = -stick(c.ly);  // XNA: y up
  s.right_x = stick(c.rx);
  s.right_y = -stick(c.ry);
  s.left_trigger = s.right_trigger = 0;  // the Vita has no analogue triggers
}

void update_touch() {
  SceTouchData t;
  memset(&t, 0, sizeof t);
  if (sceTouchPeek(SCE_TOUCH_PORT_FRONT, &t, 1) < 0) return;
  // Panel coordinates (1920 x 1088 on the front) -> display pixels (960 x 544).
  f32 sx = (f32)GxmDevice::DISPLAY_WIDTH / (f32)(g_panel.maxAaX - g_panel.minAaX + 1);
  f32 sy = (f32)GxmDevice::DISPLAY_HEIGHT / (f32)(g_panel.maxAaY - g_panel.minAaY + 1);
  bool was = g_touch.active;
  g_touch.active = t.reportNum > 0;
  if (g_touch.active) {
    g_touch.x = (f32)(t.report[0].x - g_panel.minAaX) * sx;
    g_touch.y = (f32)(t.report[0].y - g_panel.minAaY) * sy;
    if (!was) {  // a new first finger (counted, so a tap shorter than a frame is not lost)
      g_touch.presses++;
      g_touch.press_x = g_touch.x;
      g_touch.press_y = g_touch.y;
      g_mouse.left_presses++;
    }
    g_mouse.x = (i32)g_touch.x;  // the first finger is also the mouse pointer: menus and the stage tools use it
    g_mouse.y = (i32)g_touch.y;
  }
  // The rear panel is a trackpad: a finger sliding on it moves the pointer (relative, like a laptop's), and a short tap
  // clicks. A hand holding the Vita rests on it without sliding, so resting contact is not mouse use (it was, once,
  // and every grip switched the input mode away from the pad: see the log).
  {
    constexpr f32 SPEED = 1.6f;          // display pixels per panel pixel of finger travel
    constexpr f32 DEAD = 3.0f;           // panel pixels: smaller moves are a resting hand
    constexpr f32 TAP_MAX_TRAVEL = 40.0f;  // panel pixels, and
    constexpr SceUInt64 TAP_MAX_US = 220000;  // time of a tap
    constexpr i32 TAP_FRAMES = 6;        // the left button stays down this many frames after a tap
    SceTouchData rear;
    memset(&rear, 0, sizeof rear);
    if (sceTouchPeek(SCE_TOUCH_PORT_BACK, &rear, 1) >= 0) {
      bool now = rear.reportNum > 0;
      f32 rx = now ? (f32)rear.report[0].x : 0, ry = now ? (f32)rear.report[0].y : 0;
      if (now && g_rear_was) {
        f32 dx = rx - g_rear_x, dy = ry - g_rear_y;
        g_rear_travel += fabsf(dx) + fabsf(dy);
        if (fabsf(dx) + fabsf(dy) >= DEAD) {
          f32 px = (f32)g_mouse.x + dx * SPEED, py = (f32)g_mouse.y + dy * SPEED;
          g_mouse.x = (i32)(px < 0 ? 0 : px > GxmDevice::DISPLAY_WIDTH - 1 ? GxmDevice::DISPLAY_WIDTH - 1 : px);
          g_mouse.y = (i32)(py < 0 ? 0 : py > GxmDevice::DISPLAY_HEIGHT - 1 ? GxmDevice::DISPLAY_HEIGHT - 1 : py);
        }
      } else if (now) {
        g_rear_travel = 0;
        g_rear_start = sceKernelGetProcessTimeWide();
      } else if (g_rear_was && g_rear_travel < TAP_MAX_TRAVEL && sceKernelGetProcessTimeWide() - g_rear_start < TAP_MAX_US) {
        g_rear_tap_frames = TAP_FRAMES;  // a tap: press now, release after a few frames
        g_mouse.left_presses++;
      }
      g_rear_x = rx;
      g_rear_y = ry;
      g_rear_was = now;
    }
    if (g_rear_tap_frames > 0) --g_rear_tap_frames;
  }
  g_mouse.left = g_touch.active || g_rear_tap_frames > 0;
  g_touch.second = t.reportNum > 1;
  if (g_touch.second) {
    g_touch.x2 = (f32)(t.report[1].x - g_panel.minAaX) * sx;
    g_touch.y2 = (f32)(t.report[1].y - g_panel.minAaY) * sy;
  }
}

}  // namespace

bool init(const Config&) {
  g_time_start = sceKernelGetProcessTimeWide();
  g_mouse.x = GxmDevice::DISPLAY_WIDTH / 2;  // the pointer starts in the middle, for the rear trackpad
  g_mouse.y = GxmDevice::DISPLAY_HEIGHT / 2;
  sceCtrlSetSamplingMode(SCE_CTRL_MODE_ANALOG);
  sceTouchSetSamplingState(SCE_TOUCH_PORT_FRONT, SCE_TOUCH_SAMPLING_STATE_START);
  sceTouchGetPanelInfo(SCE_TOUCH_PORT_FRONT, &g_panel);
  sceTouchSetSamplingState(SCE_TOUCH_PORT_BACK, SCE_TOUCH_SAMPLING_STATE_START);
  SceAppUtilInitParam ip;
  SceAppUtilBootParam bp;
  memset(&ip, 0, sizeof ip);
  memset(&bp, 0, sizeof bp);
  sceAppUtilInit(&ip, &bp);
  g_gfx = new GxmDevice();
  if (!g_gfx->ok()) {
    BRAIN_LOG_ERROR("graphics: %s", g_gfx->error());
    return false;
  }
  return true;
}

void shutdown() {
  audio_stop();
  delete g_gfx;
  g_gfx = nullptr;
}

const char* settings_platform() { return "PSMobile"; }

bool poll_events() {
  update_pad();
  update_touch();
  return true;  // the system closes the app; there is no quit request to report
}

void set_fullscreen(bool) {}
bool is_fullscreen() { return true; }
bool app_active() { return true; }

f64 time_seconds() { return (f64)(sceKernelGetProcessTimeWide() - g_time_start) * 1e-6; }

GfxDevice* gfx_device() { return g_gfx; }

void drawable_size(u32& w, u32& h) {
  w = GxmDevice::DISPLAY_WIDTH;
  h = GxmDevice::DISPLAY_HEIGHT;
}

const KeyboardState& keyboard() { return g_keyboard; }
const TouchState& touch() { return g_touch; }
const MouseState& mouse() { return g_mouse; }
const GamePadState& gamepad(u32 i) { return g_pads[i < 4 ? i : 0]; }
void set_mouse_position(i32 x, i32 y) {  // the gamepad drives the pointer
  g_mouse.x = x;
  g_mouse.y = y;
}
u32 text_input(u32*, u32) { return 0; }

// --- Audio ------------------------------------------------------------------------------------------

namespace {
constexpr u32 AUDIO_GRAIN = 1024;  // frames per output call
int g_port = -1;
pthread_t g_audio_thread;
volatile bool g_audio_running = false;
AudioCallback g_audio_cb = nullptr;
void* g_audio_user = nullptr;

void* audio_thread(void*) {
  static f32 buf[AUDIO_GRAIN * 2];
  static i16 out[2][AUDIO_GRAIN * 2];
  u32 which = 0;
  while (g_audio_running) {
    g_audio_cb(buf, AUDIO_GRAIN, g_audio_user);
    for (u32 i = 0; i < AUDIO_GRAIN * 2; ++i) {
      f32 v = buf[i] < -1.0f ? -1.0f : buf[i] > 1.0f ? 1.0f : buf[i];
      out[which][i] = (i16)(v * 32767.0f);
    }
    sceAudioOutOutput(g_port, out[which]);  // blocks until the port takes it
    which ^= 1;
  }
  return nullptr;
}
}  // namespace

bool audio_start(u32 rate, AudioCallback cb, void* user) {
  audio_stop();
  g_port = sceAudioOutOpenPort(SCE_AUDIO_OUT_PORT_TYPE_BGM, AUDIO_GRAIN, rate, SCE_AUDIO_OUT_MODE_STEREO);
  if (g_port < 0) return false;
  int vol[2] = {SCE_AUDIO_VOLUME_0DB, SCE_AUDIO_VOLUME_0DB};
  sceAudioOutSetVolume(g_port, (SceAudioOutChannelFlag)(SCE_AUDIO_VOLUME_FLAG_L_CH | SCE_AUDIO_VOLUME_FLAG_R_CH), vol);
  g_audio_cb = cb;
  g_audio_user = user;
  g_audio_running = true;
  if (pthread_create(&g_audio_thread, nullptr, audio_thread, nullptr) != 0) {
    g_audio_running = false;
    sceAudioOutReleasePort(g_port);
    g_port = -1;
    return false;
  }
  return true;
}

void audio_stop() {
  if (g_port < 0) return;
  g_audio_running = false;
  pthread_join(g_audio_thread, nullptr);
  sceAudioOutReleasePort(g_port);
  g_port = -1;
  g_audio_cb = nullptr;
}

// --- Files and threads -----------------------------------------------------------------------------

const char* user_dir() {
  static bool made = false;
  if (!made) {
    sceIoMkdir("ux0:data/snails", 0777);
    made = true;
  }
  return "ux0:data/snails";
}

const char* content_dir() { return "app0:content"; }

const char* preferred_language() {
  int lang = SCE_SYSTEM_PARAM_LANG_ENGLISH_US;
  sceAppUtilSystemParamGetInt(SCE_SYSTEM_PARAM_ID_LANG, &lang);
  switch (lang) {
    case SCE_SYSTEM_PARAM_LANG_PORTUGUESE_PT:
    case SCE_SYSTEM_PARAM_LANG_PORTUGUESE_BR: return "pt";
    case SCE_SYSTEM_PARAM_LANG_FRENCH: return "fr";
    case SCE_SYSTEM_PARAM_LANG_ITALIAN: return "it";
    case SCE_SYSTEM_PARAM_LANG_SPANISH: return "es";
    case SCE_SYSTEM_PARAM_LANG_GERMAN: return "de";
    default: return "en";
  }
}

struct Mutex {
  pthread_mutex_t m;
};
Mutex* mutex_create() {
  Mutex* m = new Mutex;
  pthread_mutex_init(&m->m, nullptr);
  return m;
}
void mutex_destroy(Mutex* m) {
  pthread_mutex_destroy(&m->m);
  delete m;
}
void mutex_lock(Mutex* m) { pthread_mutex_lock(&m->m); }
void mutex_unlock(Mutex* m) { pthread_mutex_unlock(&m->m); }

}  // namespace plat
