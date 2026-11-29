// Linux platform layer (desktop and the Steam Deck): an X11 window with a GLX OpenGL 3.3 core context,
// keyboard and mouse (XNA key codes), evdev gamepads, ALSA audio, XDG paths, time and mutexes.
//
// No headers or import libraries of X11, GL or ALSA are needed: the libraries are loaded with dlopen
// and the few types used are declared here (their layouts are part of the stable Xlib/GLX/ALSA ABI on
// LP64). On the Deck, Steam Input presents the controls as an Xbox 360 pad, which evdev reads with
// the xpad button codes; Gamescope runs the window through Xwayland.

#include <dirent.h>
#include <dlfcn.h>
#include <errno.h>
#include <fcntl.h>
#include <linux/input.h>
#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/ioctl.h>
#include <sys/stat.h>
#include <time.h>
#include <unistd.h>

#include "core/log.h"
#include "gl_device.h"
#include "platform.h"

using namespace brain;

namespace plat {

namespace {

// --- Xlib and GLX declarations --------------------------------------------------------------------

typedef struct _XDisplay Display;
typedef unsigned long XID;
typedef XID Window, Atom, KeySym, Colormap, Cursor, Pixmap, VisualID;
typedef unsigned long XTime;
typedef int Bool;
struct Visual;
struct XVisualInfo {
  Visual* visual;
  VisualID visualid;
  int screen, depth, c_class;
  unsigned long red_mask, green_mask, blue_mask;
  int colormap_size, bits_per_rgb;
};
struct XSetWindowAttributes {
  Pixmap background_pixmap;
  unsigned long background_pixel;
  Pixmap border_pixmap;
  unsigned long border_pixel;
  int bit_gravity, win_gravity, backing_store;
  unsigned long backing_planes, backing_pixel;
  Bool save_under;
  long event_mask, do_not_propagate_mask;
  Bool override_redirect;
  Colormap colormap;
  Cursor cursor;
};
struct XKeyEvent {
  int type;
  unsigned long serial;
  Bool send_event;
  Display* display;
  Window window, root, subwindow;
  XTime time;
  int x, y, x_root, y_root;
  unsigned int state, keycode;
  Bool same_screen;
};
struct XButtonEvent {
  int type;
  unsigned long serial;
  Bool send_event;
  Display* display;
  Window window, root, subwindow;
  XTime time;
  int x, y, x_root, y_root;
  unsigned int state, button;
  Bool same_screen;
};
struct XMotionEvent {
  int type;
  unsigned long serial;
  Bool send_event;
  Display* display;
  Window window, root, subwindow;
  XTime time;
  int x, y, x_root, y_root;
  unsigned int state;
  char is_hint;
  Bool same_screen;
};
struct XConfigureEvent {
  int type;
  unsigned long serial;
  Bool send_event;
  Display* display;
  Window event, window;
  int x, y, width, height, border_width;
  Window above;
  Bool override_redirect;
};
struct XClientMessageEvent {
  int type;
  unsigned long serial;
  Bool send_event;
  Display* display;
  Window window;
  Atom message_type;
  int format;
  union {
    char b[20];
    short s[10];
    long l[5];
  } data;
};
union XEvent {
  int type;
  XKeyEvent xkey;
  XButtonEvent xbutton;
  XMotionEvent xmotion;
  XConfigureEvent xconfigure;
  XClientMessageEvent xclient;
  long pad[24];
};
typedef struct __GLXFBConfigRec* GLXFBConfig;
typedef struct __GLXcontextRec* GLXContext;

enum {
  KeyPress = 2, KeyRelease = 3, ButtonPress = 4, ButtonRelease = 5, MotionNotify = 6, FocusIn = 9, FocusOut = 10,
  ConfigureNotify = 22, ClientMessage = 33,
};
constexpr long KeyPressMask = 1L << 0, KeyReleaseMask = 1L << 1, ButtonPressMask = 1L << 2,
               ButtonReleaseMask = 1L << 3, PointerMotionMask = 1L << 6, StructureNotifyMask = 1L << 17,
               SubstructureNotifyMask = 1L << 19, SubstructureRedirectMask = 1L << 20, FocusChangeMask = 1L << 21;
constexpr unsigned long CWBorderPixel = 1L << 3, CWEventMask = 1L << 11, CWColormap = 1L << 13;

struct X11 {
  void* lib = nullptr;
  Display* (*XOpenDisplay)(const char*);
  int (*XCloseDisplay)(Display*);
  int (*XDefaultScreen)(Display*);
  int (*XDisplayWidth)(Display*, int);
  int (*XDisplayHeight)(Display*, int);
  Window (*XRootWindow)(Display*, int);
  Colormap (*XCreateColormap)(Display*, Window, Visual*, int);
  Window (*XCreateWindow)(Display*, Window, int, int, unsigned, unsigned, unsigned, int, unsigned, Visual*,
                          unsigned long, XSetWindowAttributes*);
  int (*XDestroyWindow)(Display*, Window);
  int (*XStoreName)(Display*, Window, const char*);
  int (*XMapWindow)(Display*, Window);
  Atom (*XInternAtom)(Display*, const char*, Bool);
  int (*XSetWMProtocols)(Display*, Window, Atom*, int);
  int (*XPending)(Display*);
  int (*XNextEvent)(Display*, XEvent*);
  int (*XPeekEvent)(Display*, XEvent*);
  int (*XEventsQueued)(Display*, int);
  KeySym (*XLookupKeysym)(XKeyEvent*, int);
  int (*XLookupString)(XKeyEvent*, char*, int, KeySym*, void*);
  int (*XSendEvent)(Display*, Window, Bool, long, XEvent*);
  int (*XWarpPointer)(Display*, Window, Window, int, int, unsigned, unsigned, int, int);
  int (*XFlush)(Display*);
  int (*XFree)(void*);
};
struct GLX {
  void* lib = nullptr;
  GLXFBConfig* (*glXChooseFBConfig)(Display*, int, const int*, int*);
  XVisualInfo* (*glXGetVisualFromFBConfig)(Display*, GLXFBConfig);
  Bool (*glXMakeCurrent)(Display*, XID, GLXContext);
  void (*glXSwapBuffers)(Display*, XID);
  void (*glXDestroyContext)(Display*, GLXContext);
  void* (*glXGetProcAddressARB)(const unsigned char*);
};

template <typename F>
bool sym(void* lib, F& fn, const char* name) {
  fn = (F)dlsym(lib, name);
  if (!fn) BRAIN_LOG_ERROR("%s is missing", name);
  return fn != nullptr;
}

X11 x;
GLX glx;
Display* g_display = nullptr;
Window g_window = 0;
GLXContext g_context = nullptr;
Atom g_wm_delete = 0, g_net_wm_state = 0, g_net_wm_fullscreen = 0;
GLDevice* g_gfx = nullptr;
bool g_quit = false, g_focused = true, g_fullscreen = false;
u32 g_width = 0, g_height = 0;
KeyboardState g_keyboard = {};
MouseState g_mouse;
GamePadState g_pads[4];
u32 g_text[64];
u32 g_text_count = 0;
timespec g_time_start;
char g_user_dir[1024];
char g_content_dir[1024];

bool load_x11() {
  x.lib = dlopen("libX11.so.6", RTLD_NOW | RTLD_LOCAL);
  if (!x.lib) {
    BRAIN_LOG_ERROR("libX11.so.6 not found: %s", dlerror());
    return false;
  }
  return sym(x.lib, x.XOpenDisplay, "XOpenDisplay") && sym(x.lib, x.XCloseDisplay, "XCloseDisplay") &&
         sym(x.lib, x.XDefaultScreen, "XDefaultScreen") && sym(x.lib, x.XDisplayWidth, "XDisplayWidth") &&
         sym(x.lib, x.XDisplayHeight, "XDisplayHeight") && sym(x.lib, x.XRootWindow, "XRootWindow") &&
         sym(x.lib, x.XCreateColormap, "XCreateColormap") && sym(x.lib, x.XCreateWindow, "XCreateWindow") &&
         sym(x.lib, x.XDestroyWindow, "XDestroyWindow") && sym(x.lib, x.XStoreName, "XStoreName") &&
         sym(x.lib, x.XMapWindow, "XMapWindow") && sym(x.lib, x.XInternAtom, "XInternAtom") &&
         sym(x.lib, x.XSetWMProtocols, "XSetWMProtocols") && sym(x.lib, x.XPending, "XPending") &&
         sym(x.lib, x.XNextEvent, "XNextEvent") && sym(x.lib, x.XPeekEvent, "XPeekEvent") &&
         sym(x.lib, x.XEventsQueued, "XEventsQueued") && sym(x.lib, x.XLookupKeysym, "XLookupKeysym") &&
         sym(x.lib, x.XLookupString, "XLookupString") && sym(x.lib, x.XSendEvent, "XSendEvent") &&
         sym(x.lib, x.XWarpPointer, "XWarpPointer") && sym(x.lib, x.XFlush, "XFlush") &&
         sym(x.lib, x.XFree, "XFree");
}

bool load_glx() {
  glx.lib = dlopen("libGLX.so.0", RTLD_NOW | RTLD_GLOBAL);  // glvnd
  if (!glx.lib) glx.lib = dlopen("libGL.so.1", RTLD_NOW | RTLD_GLOBAL);
  if (!glx.lib) {
    BRAIN_LOG_ERROR("no OpenGL library (libGLX.so.0, libGL.so.1): %s", dlerror());
    return false;
  }
  return sym(glx.lib, glx.glXChooseFBConfig, "glXChooseFBConfig") &&
         sym(glx.lib, glx.glXGetVisualFromFBConfig, "glXGetVisualFromFBConfig") &&
         sym(glx.lib, glx.glXMakeCurrent, "glXMakeCurrent") && sym(glx.lib, glx.glXSwapBuffers, "glXSwapBuffers") &&
         sym(glx.lib, glx.glXDestroyContext, "glXDestroyContext") &&
         sym(glx.lib, glx.glXGetProcAddressARB, "glXGetProcAddressARB");
}

void* gl_proc(const char* name) { return glx.glXGetProcAddressARB((const unsigned char*)name); }

void present(void*) { glx.glXSwapBuffers(g_display, g_window); }

// --- Keyboard -------------------------------------------------------------------------------------

// X11 keysyms -> XNA Keys (Windows virtual-key codes).
u8 map_key(KeySym k) {
  if (k >= 'a' && k <= 'z') return (u8)(k - 'a' + 'A');
  if (k >= 'A' && k <= 'Z') return (u8)k;
  if (k >= '0' && k <= '9') return (u8)k;
  if (k >= 0xffbe && k <= 0xffc9) return (u8)(112 + (k - 0xffbe));  // F1..F12
  if (k >= 0xffb0 && k <= 0xffb9) return (u8)(96 + (k - 0xffb0));   // keypad 0..9
  switch (k) {
    case 0xff08: return 8;    // BackSpace
    case 0xff09: return 9;    // Tab
    case 0xff0d: return 13;   // Return
    case 0xff8d: return 13;   // KP_Enter
    case 0xff1b: return 27;   // Escape
    case 0x0020: return 32;   // space
    case 0xff55: return 33;   // Page_Up
    case 0xff56: return 34;   // Page_Down
    case 0xff57: return 35;   // End
    case 0xff50: return 36;   // Home
    case 0xff51: return 37;   // Left
    case 0xff52: return 38;   // Up
    case 0xff53: return 39;   // Right
    case 0xff54: return 40;   // Down
    case 0xff63: return 45;   // Insert
    case 0xffff: return 46;   // Delete
    case 0xffe5: return 20;   // Caps_Lock
    case 0xffaa: return 106;  // KP_Multiply
    case 0xffab: return 107;  // KP_Add
    case 0xffad: return 109;  // KP_Subtract
    case 0xffae: return 110;  // KP_Decimal
    case 0xffaf: return 111;  // KP_Divide
    case 0xffe1: return 160;  // Shift_L
    case 0xffe2: return 161;  // Shift_R
    case 0xffe3: return 162;  // Control_L
    case 0xffe4: return 163;  // Control_R
    case 0xffe9: return 164;  // Alt_L
    case 0xffea: return 165;  // Alt_R
    case 0xffeb: return 91;   // Super_L (LeftWindows)
    case 0xffec: return 92;   // Super_R
    case 0x003b: return 186;  // semicolon
    case 0x003d: return 187;  // equal
    case 0x002c: return 188;  // comma
    case 0x002d: return 189;  // minus
    case 0x002e: return 190;  // period
    case 0x002f: return 191;  // slash
    case 0x0060: return 192;  // grave
    case 0x005b: return 219;  // bracketleft
    case 0x005c: return 220;  // backslash
    case 0x005d: return 221;  // bracketright
    case 0x0027: return 222;  // apostrophe
    default: return 0;
  }
}

void set_key(u8 key, bool down) {
  if (!key) return;
  if (down) g_keyboard.down[key >> 3] |= (u8)(1 << (key & 7));
  else g_keyboard.down[key >> 3] &= (u8)~(1 << (key & 7));
}

// X sends auto-repeat as a release immediately followed by a press with the same time.
bool is_auto_repeat(const XEvent& release) {
  if (!x.XEventsQueued(g_display, 1 /* QueuedAfterReading */)) return false;
  XEvent next;
  x.XPeekEvent(g_display, &next);
  return next.type == KeyPress && next.xkey.time == release.xkey.time && next.xkey.keycode == release.xkey.keycode;
}

// --- Gamepads (evdev) -----------------------------------------------------------------------------

struct Axis {
  i32 min = 0, max = 0;
  f32 norm(i32 v) const { return max > min ? ((f32)(v - min) / (f32)(max - min)) * 2.0f - 1.0f : 0.0f; }
  f32 norm01(i32 v) const { return max > min ? (f32)(v - min) / (f32)(max - min) : 0.0f; }
};
struct Pad {
  int fd = -1;
  char path[64] = {};
  Axis axes[ABS_CNT];
};
Pad g_evpads[4];
f64 g_next_pad_scan = 0;

bool test_bit(const unsigned long* bits, u32 bit) {
  return (bits[bit / (8 * sizeof(long))] >> (bit % (8 * sizeof(long)))) & 1;
}

bool pad_open(const char* path) {
  for (const Pad& p : g_evpads)
    if (p.fd >= 0 && !strcmp(p.path, path)) return true;
  int slot = -1;
  for (int i = 0; i < 4; ++i)
    if (g_evpads[i].fd < 0) {
      slot = i;
      break;
    }
  if (slot < 0) return false;
  int fd = open(path, O_RDONLY | O_NONBLOCK | O_CLOEXEC);
  if (fd < 0) return false;
  unsigned long key_bits[(KEY_CNT + 8 * sizeof(long) - 1) / (8 * sizeof(long))] = {};
  unsigned long abs_bits[(ABS_CNT + 8 * sizeof(long) - 1) / (8 * sizeof(long))] = {};
  ioctl(fd, EVIOCGBIT(EV_KEY, sizeof key_bits), key_bits);
  ioctl(fd, EVIOCGBIT(EV_ABS, sizeof abs_bits), abs_bits);
  if (!test_bit(key_bits, BTN_GAMEPAD) || !test_bit(abs_bits, ABS_X)) {  // not a gamepad
    close(fd);
    return false;
  }
  Pad& p = g_evpads[slot];
  p.fd = fd;
  snprintf(p.path, sizeof p.path, "%s", path);
  for (u32 a = 0; a < ABS_CNT; ++a) {
    p.axes[a] = Axis();
    input_absinfo info = {};
    if (test_bit(abs_bits, a) && ioctl(fd, EVIOCGABS(a), &info) == 0) {
      p.axes[a].min = info.minimum;
      p.axes[a].max = info.maximum;
    }
  }
  char name[128] = "?";
  ioctl(fd, EVIOCGNAME(sizeof name), name);
  BRAIN_LOG_INFO("gamepad %d: %s (%s)", slot, name, path);
  g_pads[slot] = GamePadState();
  g_pads[slot].connected = true;
  return true;
}

void pad_scan() {
  DIR* d = opendir("/dev/input");
  if (!d) return;
  while (dirent* e = readdir(d)) {
    if (strncmp(e->d_name, "event", 5) != 0) continue;
    char path[64];
    snprintf(path, sizeof path, "/dev/input/%s", e->d_name);
    pad_open(path);
  }
  closedir(d);
}

void pad_close(int slot) {
  close(g_evpads[slot].fd);
  g_evpads[slot] = Pad();
  g_pads[slot] = GamePadState();
}

void update_gamepads() {
  if (time_seconds() >= g_next_pad_scan) {  // hotplug: rescan every two seconds
    pad_scan();
    g_next_pad_scan = time_seconds() + 2.0;
  }
  for (int slot = 0; slot < 4; ++slot) {
    Pad& p = g_evpads[slot];
    if (p.fd < 0) continue;
    GamePadState& s = g_pads[slot];
    input_event ev;
    for (;;) {
      ssize_t n = read(p.fd, &ev, sizeof ev);
      if (n != (ssize_t)sizeof ev) {
        if (n < 0 && errno == ENODEV) pad_close(slot);  // unplugged
        break;
      }
      if (ev.type == EV_KEY) {
        u32 mask = 0;
        switch (ev.code) {  // the xpad layout (Xbox pads and Steam Input's virtual pad)
          case BTN_A: mask = buttons::A; break;
          case BTN_B: mask = buttons::B; break;
          case BTN_X: mask = buttons::X; break;
          case BTN_Y: mask = buttons::Y; break;
          case BTN_TL: mask = buttons::LeftShoulder; break;
          case BTN_TR: mask = buttons::RightShoulder; break;
          case BTN_SELECT: mask = buttons::Back; break;
          case BTN_START: mask = buttons::Start; break;
          case BTN_MODE: mask = buttons::BigButton; break;
          case BTN_THUMBL: mask = buttons::LeftStick; break;
          case BTN_THUMBR: mask = buttons::RightStick; break;
          case BTN_DPAD_UP: mask = buttons::DPadUp; break;
          case BTN_DPAD_DOWN: mask = buttons::DPadDown; break;
          case BTN_DPAD_LEFT: mask = buttons::DPadLeft; break;
          case BTN_DPAD_RIGHT: mask = buttons::DPadRight; break;
          default: break;
        }
        if (ev.value) s.buttons |= mask;
        else s.buttons &= ~mask;
      } else if (ev.type == EV_ABS && ev.code < ABS_CNT) {
        const Axis& a = p.axes[ev.code];
        switch (ev.code) {
          case ABS_X: s.left_x = a.norm(ev.value); break;
          case ABS_Y: s.left_y = -a.norm(ev.value); break;  // XNA: y up
          case ABS_RX: s.right_x = a.norm(ev.value); break;
          case ABS_RY: s.right_y = -a.norm(ev.value); break;
          case ABS_Z: s.left_trigger = a.norm01(ev.value); break;
          case ABS_RZ: s.right_trigger = a.norm01(ev.value); break;
          case ABS_HAT0X:
            s.buttons &= ~(buttons::DPadLeft | buttons::DPadRight);
            if (ev.value < 0) s.buttons |= buttons::DPadLeft;
            if (ev.value > 0) s.buttons |= buttons::DPadRight;
            break;
          case ABS_HAT0Y:
            s.buttons &= ~(buttons::DPadUp | buttons::DPadDown);
            if (ev.value < 0) s.buttons |= buttons::DPadUp;
            if (ev.value > 0) s.buttons |= buttons::DPadDown;
            break;
          default: break;
        }
      }
    }
  }
}

}  // namespace

bool init(const Config& c) {
  clock_gettime(CLOCK_MONOTONIC, &g_time_start);
  if (!load_x11() || !load_glx()) return false;
  g_display = x.XOpenDisplay(nullptr);
  if (!g_display) {
    BRAIN_LOG_ERROR("cannot open the X display (DISPLAY=%s)", getenv("DISPLAY") ? getenv("DISPLAY") : "");
    return false;
  }
  int screen = x.XDefaultScreen(g_display);
  Window root = x.XRootWindow(g_display, screen);
  // On the Steam Deck (Steam sets SteamDeck=1) and when asked for full screen, open at the screen's size
  // so the first frame already has the display's aspect (the extended view is chosen at startup).
  const char* deck = getenv("SteamDeck");
  bool full = c.fullscreen || (deck && deck[0] == '1');
  u32 win_w = full ? (u32)x.XDisplayWidth(g_display, screen) : c.width;
  u32 win_h = full ? (u32)x.XDisplayHeight(g_display, screen) : c.height;
  const int fb_attribs[] = {0x8012 /* GLX_X_RENDERABLE */, 1, 0x8010 /* GLX_DRAWABLE_TYPE */, 1 /* WINDOW */,
                            0x8011 /* GLX_RENDER_TYPE */, 1 /* RGBA */, 0x22 /* GLX_X_VISUAL_TYPE */,
                            0x8002 /* TRUE_COLOR */, 8, 8, 9, 8, 10, 8, 11, 8 /* RGBA sizes */,
                            5 /* GLX_DOUBLEBUFFER */, 1, 0};
  int count = 0;
  GLXFBConfig* configs = glx.glXChooseFBConfig(g_display, screen, fb_attribs, &count);
  if (!configs || count == 0) {
    BRAIN_LOG_ERROR("no GLX framebuffer configuration with RGBA8 and double buffering");
    return false;
  }
  GLXFBConfig config = configs[0];
  x.XFree(configs);
  XVisualInfo* vi = glx.glXGetVisualFromFBConfig(g_display, config);
  if (!vi) return false;
  XSetWindowAttributes swa = {};
  swa.colormap = x.XCreateColormap(g_display, root, vi->visual, 0 /* AllocNone */);
  swa.event_mask = KeyPressMask | KeyReleaseMask | ButtonPressMask | ButtonReleaseMask | PointerMotionMask |
                   StructureNotifyMask | FocusChangeMask;
  g_window = x.XCreateWindow(g_display, root, 0, 0, win_w, win_h, 0, vi->depth, 1 /* InputOutput */, vi->visual,
                             CWBorderPixel | CWColormap | CWEventMask, &swa);
  x.XFree(vi);
  g_width = win_w;
  g_height = win_h;
  x.XStoreName(g_display, g_window, c.title);
  g_wm_delete = x.XInternAtom(g_display, "WM_DELETE_WINDOW", 0);
  x.XSetWMProtocols(g_display, g_window, &g_wm_delete, 1);
  g_net_wm_state = x.XInternAtom(g_display, "_NET_WM_STATE", 0);
  g_net_wm_fullscreen = x.XInternAtom(g_display, "_NET_WM_STATE_FULLSCREEN", 0);
  x.XMapWindow(g_display, g_window);

  typedef GLXContext (*CreateContextAttribs)(Display*, GLXFBConfig, GLXContext, Bool, const int*);
  CreateContextAttribs create = (CreateContextAttribs)gl_proc("glXCreateContextAttribsARB");
  const int ctx_attribs[] = {0x2091 /* MAJOR */, 3, 0x2092 /* MINOR */, 3, 0x9126 /* PROFILE_MASK */, 1 /* CORE */, 0};
  g_context = create ? create(g_display, config, nullptr, 1, ctx_attribs) : nullptr;
  if (!g_context || !glx.glXMakeCurrent(g_display, g_window, g_context)) {
    BRAIN_LOG_ERROR("cannot create an OpenGL 3.3 core context");
    return false;
  }
  typedef void (*SwapIntervalEXT)(Display*, XID, int);
  typedef int (*SwapIntervalMESA)(unsigned);
  if (SwapIntervalEXT ext = (SwapIntervalEXT)gl_proc("glXSwapIntervalEXT")) ext(g_display, g_window, c.vsync ? 1 : 0);
  else if (SwapIntervalMESA mesa = (SwapIntervalMESA)gl_proc("glXSwapIntervalMESA")) mesa(c.vsync ? 1 : 0);

  g_gfx = new GLDevice(gl_proc, g_width, g_height);
  if (!g_gfx->ok()) return false;
  g_gfx->set_present(present, nullptr);
  for (Pad& p : g_evpads) p = Pad();
  pad_scan();
  g_next_pad_scan = time_seconds() + 2.0;
  if (full) set_fullscreen(true);
  return true;
}

void shutdown() {
  audio_stop();
  delete g_gfx;
  g_gfx = nullptr;
  for (int i = 0; i < 4; ++i)
    if (g_evpads[i].fd >= 0) pad_close(i);
  if (g_display) {
    if (g_context) {
      glx.glXMakeCurrent(g_display, 0, nullptr);
      glx.glXDestroyContext(g_display, g_context);
    }
    if (g_window) x.XDestroyWindow(g_display, g_window);
    x.XCloseDisplay(g_display);
  }
  g_display = nullptr;
  g_window = 0;
  g_context = nullptr;
}

bool poll_events() {
  g_text_count = 0;
  while (g_display && x.XPending(g_display)) {
    XEvent e;
    x.XNextEvent(g_display, &e);
    switch (e.type) {
      case KeyPress:
      case KeyRelease: {
        bool down = e.type == KeyPress;
        if (!down && is_auto_repeat(e)) {
          XEvent repeat;
          x.XNextEvent(g_display, &repeat);  // drop the matching press: the key stays down
          e = repeat;
          down = true;
          set_key(map_key(x.XLookupKeysym(&e.xkey, 0)), true);
        } else {
          set_key(map_key(x.XLookupKeysym(&e.xkey, 0)), down);
        }
        if (down) {
          char buf[16];
          KeySym ks = 0;
          int n = x.XLookupString(&e.xkey, buf, sizeof buf, &ks, nullptr);  // Latin-1
          for (int i = 0; i < n && g_text_count < 64; ++i) {
            u32 ch = (u8)buf[i];
            if (ch >= 0x20 && ch != 0x7F) g_text[g_text_count++] = ch;
          }
        }
        break;
      }
      case ButtonPress:
      case ButtonRelease: {
        bool down = e.type == ButtonPress;
        g_mouse.x = e.xbutton.x;
        g_mouse.y = e.xbutton.y;
        switch (e.xbutton.button) {
          case 1:
            g_mouse.left = down;
            if (down) g_mouse.left_presses++;
            break;
          case 2:
            g_mouse.middle = down;
            if (down) g_mouse.middle_presses++;
            break;
          case 3:
            g_mouse.right = down;
            if (down) g_mouse.right_presses++;
            break;
          case 4: if (down) g_mouse.wheel += 120; break;
          case 5: if (down) g_mouse.wheel -= 120; break;
          default: break;
        }
        break;
      }
      case MotionNotify:
        g_mouse.x = e.xmotion.x;
        g_mouse.y = e.xmotion.y;
        break;
      case FocusIn: g_focused = true; break;
      case FocusOut:
        g_focused = false;
        memset(g_keyboard.down, 0, sizeof g_keyboard.down);  // no stuck keys
        break;
      case ConfigureNotify:
        g_width = (u32)(e.xconfigure.width > 0 ? e.xconfigure.width : 1);
        g_height = (u32)(e.xconfigure.height > 0 ? e.xconfigure.height : 1);
        break;
      case ClientMessage:
        if ((Atom)e.xclient.data.l[0] == g_wm_delete) g_quit = true;
        break;
      default: break;
    }
  }
  update_gamepads();
  if (g_gfx) {
    g_gfx->resize_backbuffer(g_width, g_height);
    g_gfx->set_window_size(g_width, g_height);
  }
  return !g_quit;
}

void set_fullscreen(bool fs) {
  if (!g_display || g_fullscreen == fs) return;
  XEvent e = {};
  e.xclient.type = ClientMessage;
  e.xclient.window = g_window;
  e.xclient.message_type = g_net_wm_state;
  e.xclient.format = 32;
  e.xclient.data.l[0] = fs ? 1 : 0;  // _NET_WM_STATE_ADD / REMOVE
  e.xclient.data.l[1] = (long)g_net_wm_fullscreen;
  e.xclient.data.l[3] = 1;  // a normal application
  x.XSendEvent(g_display, x.XRootWindow(g_display, x.XDefaultScreen(g_display)), 0,
               SubstructureRedirectMask | SubstructureNotifyMask, &e);
  x.XFlush(g_display);
  g_fullscreen = fs;
}

bool is_fullscreen() { return g_fullscreen; }
bool app_active() { return g_focused; }

f64 time_seconds() {
  timespec t;
  clock_gettime(CLOCK_MONOTONIC, &t);
  return (f64)(t.tv_sec - g_time_start.tv_sec) + (f64)(t.tv_nsec - g_time_start.tv_nsec) * 1e-9;
}

GfxDevice* gfx_device() { return g_gfx; }

void drawable_size(u32& w, u32& h) {
  w = g_width;
  h = g_height;
}

const KeyboardState& keyboard() { return g_keyboard; }
const TouchState& touch() {  // no touch screen
  static TouchState none;
  return none;
}
const char* settings_platform() { return "MacOSX"; }
const MouseState& mouse() { return g_mouse; }
const GamePadState& gamepad(u32 i) { return g_pads[i < 4 ? i : 0]; }

void set_mouse_position(i32 px, i32 py) {
  if (!g_display) return;
  x.XWarpPointer(g_display, 0, g_window, 0, 0, 0, 0, px, py);
  x.XFlush(g_display);
  g_mouse.x = px;
  g_mouse.y = py;
}

u32 text_input(u32* out, u32 max_count) {
  u32 n = min(max_count, g_text_count);
  memcpy(out, g_text, n * sizeof(u32));
  return n;
}

// --- Audio (ALSA) ---------------------------------------------------------------------------------

namespace {

typedef struct _snd_pcm snd_pcm_t;
struct Alsa {
  void* lib = nullptr;
  int (*snd_pcm_open)(snd_pcm_t**, const char*, int, int);
  int (*snd_pcm_set_params)(snd_pcm_t*, int, int, unsigned, unsigned, int, unsigned);
  long (*snd_pcm_writei)(snd_pcm_t*, const void*, unsigned long);
  int (*snd_pcm_recover)(snd_pcm_t*, int, int);
  int (*snd_pcm_drop)(snd_pcm_t*);
  int (*snd_pcm_close)(snd_pcm_t*);
};
constexpr int SND_PCM_STREAM_PLAYBACK = 0, SND_PCM_ACCESS_RW_INTERLEAVED = 3, SND_PCM_FORMAT_S16_LE = 2,
              SND_PCM_FORMAT_FLOAT_LE = 14;
constexpr u32 AUDIO_PERIOD = 512;  // frames per write

Alsa g_alsa;
snd_pcm_t* g_pcm = nullptr;
bool g_pcm_float = true;
pthread_t g_audio_thread;
volatile bool g_audio_running = false;
AudioCallback g_audio_cb = nullptr;
void* g_audio_user = nullptr;

void* audio_thread(void*) {
  static f32 buf[AUDIO_PERIOD * 2];
  static i16 buf16[AUDIO_PERIOD * 2];
  while (g_audio_running) {
    g_audio_cb(buf, AUDIO_PERIOD, g_audio_user);
    const void* data = buf;
    if (!g_pcm_float) {
      for (u32 i = 0; i < AUDIO_PERIOD * 2; ++i) {
        f32 v = buf[i] < -1.0f ? -1.0f : buf[i] > 1.0f ? 1.0f : buf[i];
        buf16[i] = (i16)(v * 32767.0f);
      }
      data = buf16;
    }
    long n = g_alsa.snd_pcm_writei(g_pcm, data, AUDIO_PERIOD);
    if (n < 0) g_alsa.snd_pcm_recover(g_pcm, (int)n, 1);  // underrun or suspend
  }
  return nullptr;
}

}  // namespace

bool audio_start(u32 rate, AudioCallback cb, void* user) {
  audio_stop();
  if (!g_alsa.lib) {
    g_alsa.lib = dlopen("libasound.so.2", RTLD_NOW | RTLD_LOCAL);
    if (!g_alsa.lib || !sym(g_alsa.lib, g_alsa.snd_pcm_open, "snd_pcm_open") ||
        !sym(g_alsa.lib, g_alsa.snd_pcm_set_params, "snd_pcm_set_params") ||
        !sym(g_alsa.lib, g_alsa.snd_pcm_writei, "snd_pcm_writei") ||
        !sym(g_alsa.lib, g_alsa.snd_pcm_recover, "snd_pcm_recover") ||
        !sym(g_alsa.lib, g_alsa.snd_pcm_drop, "snd_pcm_drop") ||
        !sym(g_alsa.lib, g_alsa.snd_pcm_close, "snd_pcm_close")) {
      BRAIN_LOG_WARN("ALSA (libasound.so.2) is not available");
      g_alsa.lib = nullptr;
      return false;
    }
  }
  if (g_alsa.snd_pcm_open(&g_pcm, "default", SND_PCM_STREAM_PLAYBACK, 0) < 0) return false;
  const unsigned latency_us = 50000;
  g_pcm_float = g_alsa.snd_pcm_set_params(g_pcm, SND_PCM_FORMAT_FLOAT_LE, SND_PCM_ACCESS_RW_INTERLEAVED, 2, rate, 1,
                                          latency_us) == 0;
  if (!g_pcm_float &&
      g_alsa.snd_pcm_set_params(g_pcm, SND_PCM_FORMAT_S16_LE, SND_PCM_ACCESS_RW_INTERLEAVED, 2, rate, 1, latency_us) < 0) {
    g_alsa.snd_pcm_close(g_pcm);
    g_pcm = nullptr;
    return false;
  }
  g_audio_cb = cb;
  g_audio_user = user;
  g_audio_running = true;
  if (pthread_create(&g_audio_thread, nullptr, audio_thread, nullptr) != 0) {
    g_audio_running = false;
    g_alsa.snd_pcm_close(g_pcm);
    g_pcm = nullptr;
    return false;
  }
  return true;
}

void audio_stop() {
  if (!g_pcm) return;
  g_audio_running = false;
  pthread_join(g_audio_thread, nullptr);
  g_alsa.snd_pcm_drop(g_pcm);
  g_alsa.snd_pcm_close(g_pcm);
  g_pcm = nullptr;
  g_audio_cb = nullptr;
}

// --- Files and threads ----------------------------------------------------------------------------

namespace {
void mkdir_p(const char* path) {
  char tmp[1024];
  snprintf(tmp, sizeof tmp, "%s", path);
  for (char* p = tmp + 1; *p; ++p)
    if (*p == '/') {
      *p = 0;
      mkdir(tmp, 0755);
      *p = '/';
    }
  mkdir(tmp, 0755);
}

bool dir_exists(const char* path) {
  struct stat st;
  return stat(path, &st) == 0 && S_ISDIR(st.st_mode);
}
}  // namespace

const char* user_dir() {
  if (!g_user_dir[0]) {
    const char* xdg = getenv("XDG_DATA_HOME");
    const char* home = getenv("HOME");
    if (xdg && xdg[0]) snprintf(g_user_dir, sizeof g_user_dir, "%s/Snails", xdg);
    else snprintf(g_user_dir, sizeof g_user_dir, "%s/.local/share/Snails", home ? home : ".");
    mkdir_p(g_user_dir);
  }
  return g_user_dir;
}

const char* content_dir() {
  if (!g_content_dir[0]) {
    const char* env = getenv("SNAILS_CONTENT");
    char exe[1024] = {};
    ssize_t n = readlink("/proc/self/exe", exe, sizeof exe - 1);
    char bundled[1100] = {};
    if (n > 0) {
      exe[n] = 0;
      if (char* slash = strrchr(exe, '/')) *slash = 0;
      snprintf(bundled, sizeof bundled, "%s/content", exe);  // next to the executable (Steam depot)
    }
    if (env) snprintf(g_content_dir, sizeof g_content_dir, "%s", env);
    else if (bundled[0] && dir_exists(bundled)) snprintf(g_content_dir, sizeof g_content_dir, "%s", bundled);
    else snprintf(g_content_dir, sizeof g_content_dir, "build/content");
  }
  return g_content_dir;
}

const char* preferred_language() {
  static char code[3] = {'e', 'n', 0};
  const char* vars[] = {"LANGUAGE", "LC_ALL", "LC_MESSAGES", "LANG"};
  for (const char* v : vars) {
    const char* s = getenv(v);
    if (s && s[0] >= 'a' && s[0] <= 'z' && s[1] >= 'a' && s[1] <= 'z') {  // "pt_BR.UTF-8", "de:en"
      code[0] = s[0];
      code[1] = s[1];
      break;
    }
  }
  return code;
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
