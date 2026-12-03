// Windows platform layer: a Win32 window with a WGL OpenGL 3.3 core context (the GL device shared with Linux), keyboard
// and mouse (XNA key codes are Windows virtual-key codes), XInput gamepads, WASAPI audio, %APPDATA% paths, time and
// mutexes.
//
// Only kernel32, user32, gdi32, opengl32 and ole32 are linked. XInput is loaded at runtime (xinput1_4.dll, then 1.3 and
// 9.1.0), so the game starts on a system without it. The window is per-monitor DPI aware: sizes are in physical pixels.

#define WIN32_LEAN_AND_MEAN
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <windowsx.h>

#include <audioclient.h>
#include <mmdeviceapi.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <wchar.h>

#include "core/log.h"
#include "gl_device.h"
#include "platform.h"

using namespace brain;

namespace plat {

namespace {

// --- State ----------------------------------------------------------------------------------------

HWND g_hwnd = nullptr;
HDC g_dc = nullptr;
HGLRC g_rc = nullptr;
HMODULE g_gl_lib = nullptr;
GLDevice* g_gfx = nullptr;
u32 g_width = 1280, g_height = 720;
bool g_quit = false, g_focused = true, g_fullscreen = false;
LARGE_INTEGER g_freq, g_time_start;
KeyboardState g_keyboard = {};
MouseState g_mouse;
GamePadState g_pads[4];
u32 g_text[64];
u32 g_text_count = 0;
u32 g_high_surrogate = 0;
int g_buttons_down = 0;
WINDOWPLACEMENT g_windowed_placement = {};
LONG_PTR g_windowed_style = 0;

// Older SDK headers only declare these for later Windows versions; the values are part of the stable ABI.
#ifndef AUDCLNT_STREAMFLAGS_AUTOCONVERTPCM
#define AUDCLNT_STREAMFLAGS_AUTOCONVERTPCM 0x80000000
#endif

constexpr const wchar_t* WINDOW_CLASS = L"SnailsWindow";

// --- UTF-8 and UTF-16 -----------------------------------------------------------------------------

void to_wide(const char* utf8, wchar_t* out, int max) {
  if (MultiByteToWideChar(CP_UTF8, 0, utf8, -1, out, max) <= 0) out[0] = 0;
}

void to_utf8(const wchar_t* wide, char* out, int max) {
  if (WideCharToMultiByte(CP_UTF8, 0, wide, -1, out, max, nullptr, nullptr) <= 0) out[0] = 0;
  for (char* p = out; *p; ++p)
    if (*p == '\\') *p = '/';  // the port's paths use '/'; Windows accepts it
}

// --- Keyboard -------------------------------------------------------------------------------------

void set_key(u32 vk, bool down) {
  if (vk >= 256) return;
  if (down) g_keyboard.down[vk >> 3] |= (u8)(1u << (vk & 7));
  else g_keyboard.down[vk >> 3] &= (u8)~(1u << (vk & 7));
}

// VK_SHIFT, VK_CONTROL and VK_MENU arrive without a side; XNA has Left and Right variants.
u32 map_key(WPARAM wp, LPARAM lp) {
  switch (wp) {
    case VK_SHIFT: return MapVirtualKeyW((UINT)((lp >> 16) & 0xFF), MAPVK_VSC_TO_VK_EX) == VK_RSHIFT ? VK_RSHIFT : VK_LSHIFT;
    case VK_CONTROL: return (lp & (1 << 24)) ? VK_RCONTROL : VK_LCONTROL;
    case VK_MENU: return (lp & (1 << 24)) ? VK_RMENU : VK_LMENU;
    default: return (u32)wp;
  }
}

// --- Window procedure -----------------------------------------------------------------------------

void mouse_button(int which, bool down, LPARAM lp) {
  g_mouse.x = GET_X_LPARAM(lp);
  g_mouse.y = GET_Y_LPARAM(lp);
  bool* state = which == 0 ? &g_mouse.left : which == 1 ? &g_mouse.middle : &g_mouse.right;
  u32* presses = which == 0 ? &g_mouse.left_presses : which == 1 ? &g_mouse.middle_presses : &g_mouse.right_presses;
  *state = down;
  if (down) {
    ++*presses;
    if (g_buttons_down++ == 0) SetCapture(g_hwnd);  // keep the drag when the pointer leaves the window
  } else if (g_buttons_down > 0 && --g_buttons_down == 0) {
    ReleaseCapture();
  }
}

LRESULT CALLBACK wnd_proc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp) {
  switch (msg) {
    case WM_CLOSE: g_quit = true; return 0;
    case WM_SIZE:
      if (wp != SIZE_MINIMIZED) {
        g_width = LOWORD(lp) > 0 ? LOWORD(lp) : 1;
        g_height = HIWORD(lp) > 0 ? HIWORD(lp) : 1;
      }
      return 0;
    case WM_SETFOCUS: g_focused = true; return 0;
    case WM_KILLFOCUS:
      g_focused = false;
      memset(g_keyboard.down, 0, sizeof g_keyboard.down);  // no stuck keys
      g_mouse.left = g_mouse.middle = g_mouse.right = false;
      g_buttons_down = 0;
      return 0;
    case WM_KEYDOWN:
    case WM_SYSKEYDOWN:
      set_key(map_key(wp, lp), true);
      if (msg == WM_SYSKEYDOWN && wp != VK_F4) return 0;  // Alt alone must not open the (absent) system menu
      break;
    case WM_KEYUP:
    case WM_SYSKEYUP:
      set_key(map_key(wp, lp), false);
      // Shift: both sides can be down and Windows sends one release; clear both when neither is held.
      if (wp == VK_SHIFT) {
        if (!(GetKeyState(VK_LSHIFT) & 0x8000)) set_key(VK_LSHIFT, false);
        if (!(GetKeyState(VK_RSHIFT) & 0x8000)) set_key(VK_RSHIFT, false);
      }
      if (msg == WM_SYSKEYUP && wp != VK_F4) return 0;
      break;
    case WM_CHAR:
    case WM_SYSCHAR: {
      u32 ch = (u32)wp;
      if (ch >= 0xD800 && ch < 0xDC00) {
        g_high_surrogate = ch;
        return 0;
      }
      if (ch >= 0xDC00 && ch < 0xE000) {
        ch = g_high_surrogate ? 0x10000 + ((g_high_surrogate - 0xD800) << 10) + (ch - 0xDC00) : 0;
        g_high_surrogate = 0;
      }
      if (ch >= 0x20 && ch != 0x7F && g_text_count < 64) g_text[g_text_count++] = ch;
      return 0;
    }
    case WM_MOUSEMOVE:
      g_mouse.x = GET_X_LPARAM(lp);
      g_mouse.y = GET_Y_LPARAM(lp);
      return 0;
    case WM_LBUTTONDOWN: mouse_button(0, true, lp); return 0;
    case WM_LBUTTONUP: mouse_button(0, false, lp); return 0;
    case WM_MBUTTONDOWN: mouse_button(1, true, lp); return 0;
    case WM_MBUTTONUP: mouse_button(1, false, lp); return 0;
    case WM_RBUTTONDOWN: mouse_button(2, true, lp); return 0;
    case WM_RBUTTONUP: mouse_button(2, false, lp); return 0;
    case WM_MOUSEWHEEL: g_mouse.wheel += GET_WHEEL_DELTA_WPARAM(wp); return 0;  // 120 per notch, as XNA
    case WM_ERASEBKGND: return 1;
    default: break;
  }
  return DefWindowProcW(hwnd, msg, wp, lp);
}

// --- OpenGL (WGL) ---------------------------------------------------------------------------------

void* gl_proc(const char* name) {
  void* p = (void*)wglGetProcAddress(name);
  if (!p || p == (void*)1 || p == (void*)2 || p == (void*)3 || p == (void*)-1) p = (void*)GetProcAddress(g_gl_lib, name);
  return p;
}

void present(void*) { SwapBuffers(g_dc); }

bool create_gl_context(bool vsync) {
  g_dc = GetDC(g_hwnd);
  PIXELFORMATDESCRIPTOR pfd = {};
  pfd.nSize = sizeof pfd;
  pfd.nVersion = 1;
  pfd.dwFlags = PFD_DRAW_TO_WINDOW | PFD_SUPPORT_OPENGL | PFD_DOUBLEBUFFER;
  pfd.iPixelType = PFD_TYPE_RGBA;
  pfd.cColorBits = 32;
  pfd.cAlphaBits = 8;  // the backbuffer is an offscreen target: the window's own buffer needs no depth or stencil
  int format = ChoosePixelFormat(g_dc, &pfd);
  if (!format || !SetPixelFormat(g_dc, format, &pfd)) {
    BRAIN_LOG_ERROR("no usable pixel format (error %lu)", GetLastError());
    return false;
  }
  g_gl_lib = GetModuleHandleA("opengl32.dll");
  BRAIN_LOG_INFO("pixel format %d", format);
  HGLRC legacy = wglCreateContext(g_dc);  // a 1.x context, only to reach wglCreateContextAttribsARB
  if (!legacy || !wglMakeCurrent(g_dc, legacy)) {
    BRAIN_LOG_ERROR("cannot create an OpenGL context (error %lu)", GetLastError());
    return false;
  }
  typedef HGLRC(WINAPI * CreateContextAttribs)(HDC, HGLRC, const int*);
  CreateContextAttribs create = (CreateContextAttribs)(void*)wglGetProcAddress("wglCreateContextAttribsARB");
  // 3.3 core is what the renderer needs. A higher core version is a superset of it; some stacks (Wine on macOS) only
  // offer 4.1 or 3.2.
  const int versions[][2] = {{3, 3}, {4, 1}, {3, 2}};
  g_rc = nullptr;
  for (const auto& v : versions) {
    const int attribs[] = {0x2091 /* MAJOR */, v[0], 0x2092 /* MINOR */, v[1], 0x9126 /* PROFILE_MASK */, 1 /* CORE */, 0};
    g_rc = create ? create(g_dc, nullptr, attribs) : nullptr;
    if (g_rc) {
      BRAIN_LOG_INFO("OpenGL core context %d.%d", v[0], v[1]);
      break;
    }
  }
  wglMakeCurrent(nullptr, nullptr);
  wglDeleteContext(legacy);
  if (!g_rc || !wglMakeCurrent(g_dc, g_rc)) {
    BRAIN_LOG_ERROR("cannot create an OpenGL 3.3 (or later) core context (error %lu): the graphics driver is too old", GetLastError());
    return false;
  }
  typedef BOOL(WINAPI * SwapIntervalEXT)(int);
  if (SwapIntervalEXT swap = (SwapIntervalEXT)(void*)wglGetProcAddress("wglSwapIntervalEXT")) swap(vsync ? 1 : 0);
  return true;
}

// --- Gamepads (XInput) ----------------------------------------------------------------------------

struct XInputGamepad {
  WORD buttons;
  BYTE left_trigger, right_trigger;
  SHORT lx, ly, rx, ry;
};
struct XInputState {
  DWORD packet;
  XInputGamepad pad;
};
typedef DWORD(WINAPI* XInputGetStateFn)(DWORD, XInputState*);
XInputGetStateFn g_xinput_get = nullptr;
f64 g_next_scan[4] = {};

void load_xinput() {
  const wchar_t* dlls[] = {L"xinput1_4.dll", L"xinput1_3.dll", L"xinput9_1_0.dll"};
  for (const wchar_t* name : dlls)
    if (HMODULE m = LoadLibraryW(name)) {
      g_xinput_get = (XInputGetStateFn)(void*)GetProcAddress(m, "XInputGetState");
      if (g_xinput_get) return;
    }
  BRAIN_LOG_WARN("XInput is not available: no gamepad support");
}

f32 norm_stick(SHORT v) { return v < -32767 ? -1.0f : (f32)v / 32767.0f; }

void update_gamepads() {
  if (!g_xinput_get) return;
  for (DWORD i = 0; i < 4; ++i) {
    // Polling an empty slot is slow on older XInput: look for new pads once a second.
    if (!g_pads[i].connected && time_seconds() < g_next_scan[i]) continue;
    XInputState st;
    memset(&st, 0, sizeof st);
    GamePadState& s = g_pads[i];
    if (g_xinput_get(i, &st) != ERROR_SUCCESS) {
      if (s.connected) BRAIN_LOG_INFO("gamepad %lu disconnected", (unsigned long)i);
      s = GamePadState();
      g_next_scan[i] = time_seconds() + 1.0;
      continue;
    }
    if (!s.connected) BRAIN_LOG_INFO("gamepad %lu connected", (unsigned long)i);
    s.connected = true;
    s.buttons = st.pad.buttons & 0xF3FFu;  // XInput's button bits are XNA's (the Guide button, 0x400, is not reported)
    s.left_x = norm_stick(st.pad.lx);
    s.left_y = norm_stick(st.pad.ly);  // already y up
    s.right_x = norm_stick(st.pad.rx);
    s.right_y = norm_stick(st.pad.ry);
    s.left_trigger = (f32)st.pad.left_trigger / 255.0f;
    s.right_trigger = (f32)st.pad.right_trigger / 255.0f;
  }
}

}  // namespace

// --- Window and loop ------------------------------------------------------------------------------

bool init(const Config& c) {
  QueryPerformanceFrequency(&g_freq);
  QueryPerformanceCounter(&g_time_start);
  // No console (the release build is a GUI program): keep the log in the user's folder, where it can be asked for.
  if (!GetConsoleWindow()) {
    char path[1100];
    snprintf(path, sizeof path, "%s/log.txt", user_dir());
    wchar_t wpath[1100];
    to_wide(path, wpath, 1100);
    _wfreopen(wpath, L"w", stdout);
    _wfreopen(wpath, L"w", stderr);
    setvbuf(stdout, nullptr, _IONBF, 0);
    setvbuf(stderr, nullptr, _IONBF, 0);
  }
  SetProcessDPIAware();

  HINSTANCE inst = GetModuleHandleW(nullptr);
  WNDCLASSEXW wc = {};
  wc.cbSize = sizeof wc;
  wc.style = CS_OWNDC | CS_HREDRAW | CS_VREDRAW;
  wc.lpfnWndProc = wnd_proc;
  wc.hInstance = inst;
  wc.hCursor = LoadCursorW(nullptr, MAKEINTRESOURCEW(32512) /* IDC_ARROW */);
  wc.hIcon = LoadIconW(inst, MAKEINTRESOURCEW(1));  // the executable's icon, when it has one
  wc.lpszClassName = WINDOW_CLASS;
  if (!RegisterClassExW(&wc)) {
    BRAIN_LOG_ERROR("cannot register the window class (error %lu)", GetLastError());
    return false;
  }
  RECT r = {0, 0, (LONG)c.width, (LONG)c.height};
  AdjustWindowRect(&r, WS_OVERLAPPEDWINDOW, FALSE);  // c.width x c.height is the client area
  wchar_t title[256];
  to_wide(c.title, title, 256);
  g_hwnd = CreateWindowExW(0, WINDOW_CLASS, title, WS_OVERLAPPEDWINDOW, CW_USEDEFAULT, CW_USEDEFAULT, r.right - r.left,
                           r.bottom - r.top, nullptr, nullptr, inst, nullptr);
  if (!g_hwnd) {
    BRAIN_LOG_ERROR("cannot create the window (error %lu)", GetLastError());
    return false;
  }
  RECT client;
  GetClientRect(g_hwnd, &client);
  g_width = (u32)(client.right > 0 ? client.right : 1);
  g_height = (u32)(client.bottom > 0 ? client.bottom : 1);
  BRAIN_LOG_INFO("window %ux%u created", g_width, g_height);
  if (!create_gl_context(c.vsync)) return false;
  BRAIN_LOG_INFO("OpenGL 3.3 core context created");
  ShowWindow(g_hwnd, SW_SHOW);
  SetForegroundWindow(g_hwnd);
  SetFocus(g_hwnd);

  g_gfx = new GLDevice(gl_proc, g_width, g_height);
  if (!g_gfx->ok()) return false;
  g_gfx->set_present(present, nullptr);
  BRAIN_LOG_INFO("graphics device ready");
  load_xinput();
  update_gamepads();
  if (c.fullscreen) set_fullscreen(true);
  return true;
}

void shutdown() {
  audio_stop();
  delete g_gfx;
  g_gfx = nullptr;
  if (g_rc) {
    wglMakeCurrent(nullptr, nullptr);
    wglDeleteContext(g_rc);
    g_rc = nullptr;
  }
  if (g_hwnd) {
    if (g_dc) ReleaseDC(g_hwnd, g_dc);
    DestroyWindow(g_hwnd);
  }
  g_dc = nullptr;
  g_hwnd = nullptr;
}

bool poll_events() {
  g_text_count = 0;
  MSG m;
  while (PeekMessageW(&m, nullptr, 0, 0, PM_REMOVE)) {
    if (m.message == WM_QUIT) g_quit = true;
    TranslateMessage(&m);  // WM_KEYDOWN -> WM_CHAR, for the text input
    DispatchMessageW(&m);
  }
  update_gamepads();
  if (g_gfx) {
    g_gfx->resize_backbuffer(g_width, g_height);
    g_gfx->set_window_size(g_width, g_height);
  }
  return !g_quit;
}

// A borderless window over the whole monitor: it keeps the OpenGL context and switches instantly.
void set_fullscreen(bool fs) {
  if (!g_hwnd || g_fullscreen == fs) return;
  if (fs) {
    g_windowed_style = GetWindowLongPtrW(g_hwnd, GWL_STYLE);
    g_windowed_placement.length = sizeof g_windowed_placement;
    GetWindowPlacement(g_hwnd, &g_windowed_placement);
    MONITORINFO mi = {};
    mi.cbSize = sizeof mi;
    GetMonitorInfoW(MonitorFromWindow(g_hwnd, MONITOR_DEFAULTTONEAREST), &mi);
    SetWindowLongPtrW(g_hwnd, GWL_STYLE, WS_POPUP | WS_VISIBLE);
    SetWindowPos(g_hwnd, HWND_TOP, mi.rcMonitor.left, mi.rcMonitor.top, mi.rcMonitor.right - mi.rcMonitor.left,
                 mi.rcMonitor.bottom - mi.rcMonitor.top, SWP_FRAMECHANGED | SWP_NOOWNERZORDER);
  } else {
    SetWindowLongPtrW(g_hwnd, GWL_STYLE, g_windowed_style);
    SetWindowPlacement(g_hwnd, &g_windowed_placement);
    SetWindowPos(g_hwnd, nullptr, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOZORDER | SWP_FRAMECHANGED | SWP_NOOWNERZORDER);
  }
  g_fullscreen = fs;
}

bool is_fullscreen() { return g_fullscreen; }
bool app_active() { return g_focused; }

f64 time_seconds() {
  LARGE_INTEGER now;
  QueryPerformanceCounter(&now);
  return (f64)(now.QuadPart - g_time_start.QuadPart) / (f64)g_freq.QuadPart;
}

GfxDevice* gfx_device() { return g_gfx; }

void drawable_size(u32& w, u32& h) {
  w = g_width;
  h = g_height;
}

const KeyboardState& keyboard() { return g_keyboard; }
const TouchState& touch() {  // Windows delivers touch as mouse messages
  static TouchState none;
  return none;
}
const char* settings_platform() { return "MacOSX"; }  // as on every desktop (the FNA build's branch)
const MouseState& mouse() { return g_mouse; }
const GamePadState& gamepad(u32 i) { return g_pads[i < 4 ? i : 0]; }

void set_mouse_position(i32 px, i32 py) {
  if (!g_hwnd) return;
  POINT p = {px, py};
  ClientToScreen(g_hwnd, &p);
  SetCursorPos(p.x, p.y);
  g_mouse.x = px;
  g_mouse.y = py;
}

u32 text_input(u32* out, u32 max_count) {
  u32 n = min(max_count, g_text_count);
  memcpy(out, g_text, n * sizeof(u32));
  return n;
}

// --- Audio (WASAPI, shared mode, event driven) ------------------------------------------------------

namespace {

const GUID kClsidEnumerator = {0xBCDE0395, 0xE52F, 0x467C, {0x8E, 0x3D, 0xC4, 0x57, 0x92, 0x91, 0x69, 0x2E}};
const GUID kIidEnumerator = {0xA95664D2, 0x9614, 0x4F35, {0xA7, 0x46, 0xDE, 0x8D, 0xB6, 0x36, 0x17, 0xE6}};
const GUID kIidAudioClient = {0x1CB9AD4C, 0xDBFA, 0x4C32, {0xB1, 0x78, 0xC2, 0xF5, 0x68, 0xA7, 0x03, 0xB2}};
const GUID kIidRenderClient = {0xF294ACFC, 0x3146, 0x4483, {0xA7, 0xBF, 0xAD, 0xDC, 0xA7, 0xC2, 0x60, 0xE2}};

IAudioClient* g_client = nullptr;
IAudioRenderClient* g_render = nullptr;
HANDLE g_audio_event = nullptr;
HANDLE g_audio_thread = nullptr;
volatile bool g_audio_running = false;
AudioCallback g_audio_cb = nullptr;
void* g_audio_user = nullptr;
UINT32 g_buffer_frames = 0;

void fill(UINT32 frames) {
  BYTE* data = nullptr;
  if (frames == 0 || FAILED(g_render->GetBuffer(frames, &data))) return;
  f32* out = (f32*)data;
  UINT32 done = 0;
  while (done < frames) {  // the mixer takes modest blocks
    UINT32 n = frames - done < 1024 ? frames - done : 1024;
    g_audio_cb(out + done * 2, n, g_audio_user);
    done += n;
  }
  g_render->ReleaseBuffer(frames, 0);
}

DWORD WINAPI audio_thread(void*) {
  CoInitializeEx(nullptr, COINIT_MULTITHREADED);
  SetThreadPriority(GetCurrentThread(), THREAD_PRIORITY_HIGHEST);
  while (g_audio_running) {
    if (WaitForSingleObject(g_audio_event, 200) != WAIT_OBJECT_0) continue;
    UINT32 padding = 0;
    if (FAILED(g_client->GetCurrentPadding(&padding))) continue;
    fill(g_buffer_frames - padding);
  }
  CoUninitialize();
  return 0;
}

void release_audio() {
  if (g_render) g_render->Release();
  if (g_client) g_client->Release();
  if (g_audio_event) CloseHandle(g_audio_event);
  g_render = nullptr;
  g_client = nullptr;
  g_audio_event = nullptr;
}

}  // namespace

bool audio_start(u32 rate, AudioCallback cb, void* user) {
  audio_stop();
  HRESULT hr = CoInitializeEx(nullptr, COINIT_MULTITHREADED);
  (void)hr;  // S_FALSE or RPC_E_CHANGED_MODE: COM is usable either way
  IMMDeviceEnumerator* enumerator = nullptr;
  IMMDevice* device = nullptr;
  bool ok = false;
  do {
    if (FAILED(CoCreateInstance(kClsidEnumerator, nullptr, CLSCTX_ALL, kIidEnumerator, (void**)&enumerator))) break;
    if (FAILED(enumerator->GetDefaultAudioEndpoint(eRender, eConsole, &device))) break;
    if (FAILED(device->Activate(kIidAudioClient, CLSCTX_ALL, nullptr, (void**)&g_client))) break;
    WAVEFORMATEX wf = {};
    wf.wFormatTag = WAVE_FORMAT_IEEE_FLOAT;
    wf.nChannels = 2;
    wf.nSamplesPerSec = rate;
    wf.wBitsPerSample = 32;
    wf.nBlockAlign = 8;
    wf.nAvgBytesPerSec = rate * 8;
    // Shared mode takes any rate and converts it (Windows 7 and later).
    const DWORD flags = AUDCLNT_STREAMFLAGS_EVENTCALLBACK | AUDCLNT_STREAMFLAGS_AUTOCONVERTPCM | 0x08000000 /* SRC_DEFAULT_QUALITY */;
    if (FAILED(g_client->Initialize(AUDCLNT_SHAREMODE_SHARED, flags, 500000 /* 50 ms */, 0, &wf, nullptr))) break;
    g_audio_event = CreateEventW(nullptr, FALSE, FALSE, nullptr);
    if (!g_audio_event || FAILED(g_client->SetEventHandle(g_audio_event))) break;
    if (FAILED(g_client->GetBufferSize(&g_buffer_frames))) break;
    if (FAILED(g_client->GetService(kIidRenderClient, (void**)&g_render))) break;
    g_audio_cb = cb;
    g_audio_user = user;
    fill(g_buffer_frames);  // start with a full buffer
    if (FAILED(g_client->Start())) break;
    g_audio_running = true;
    g_audio_thread = CreateThread(nullptr, 0, audio_thread, nullptr, 0, nullptr);
    ok = g_audio_thread != nullptr;
  } while (false);
  if (device) device->Release();
  if (enumerator) enumerator->Release();
  if (!ok) {
    BRAIN_LOG_WARN("WASAPI audio is not available");
    g_audio_running = false;
    if (g_client) g_client->Stop();
    release_audio();
  }
  return ok;
}

void audio_stop() {
  if (!g_client) return;
  g_audio_running = false;
  if (g_audio_event) SetEvent(g_audio_event);
  if (g_audio_thread) {
    WaitForSingleObject(g_audio_thread, 2000);
    CloseHandle(g_audio_thread);
    g_audio_thread = nullptr;
  }
  g_client->Stop();
  release_audio();
  g_audio_cb = nullptr;
}

// --- Files and threads ----------------------------------------------------------------------------

namespace {

bool dir_exists(const char* utf8) {
  wchar_t w[1100];
  to_wide(utf8, w, 1100);
  DWORD a = GetFileAttributesW(w);
  return a != INVALID_FILE_ATTRIBUTES && (a & FILE_ATTRIBUTE_DIRECTORY);
}

char g_user_dir[1024] = {};
char g_content_dir[1100] = {};

}  // namespace

const char* user_dir() {
  if (!g_user_dir[0]) {
    wchar_t base[1000];
    DWORD n = GetEnvironmentVariableW(L"APPDATA", base, 1000);
    char utf8[1000] = ".";
    if (n > 0 && n < 1000) to_utf8(base, utf8, sizeof utf8);
    snprintf(g_user_dir, sizeof g_user_dir, "%s/Snails", utf8);
    wchar_t w[1100];
    to_wide(g_user_dir, w, 1100);
    CreateDirectoryW(w, nullptr);  // the parent (%APPDATA%) exists
  }
  return g_user_dir;
}

const char* content_dir() {
  if (!g_content_dir[0]) {
    wchar_t env[1000];
    DWORD n = GetEnvironmentVariableW(L"SNAILS_CONTENT", env, 1000);
    if (n > 0 && n < 1000) {
      to_utf8(env, g_content_dir, sizeof g_content_dir);
    } else {
      wchar_t exe[1000];
      DWORD len = GetModuleFileNameW(nullptr, exe, 1000);
      char path[1100] = {};
      if (len > 0 && len < 1000) {
        to_utf8(exe, path, sizeof path);
        if (char* slash = strrchr(path, '/')) *slash = 0;
        strncat(path, "/content", sizeof path - strlen(path) - 1);  // next to the executable
      }
      if (path[0] && dir_exists(path)) snprintf(g_content_dir, sizeof g_content_dir, "%s", path);
      else snprintf(g_content_dir, sizeof g_content_dir, "build/content");
    }
  }
  return g_content_dir;
}

const char* preferred_language() {
  static char code[3] = {'e', 'n', 0};
  wchar_t name[LOCALE_NAME_MAX_LENGTH];
  if (GetUserDefaultLocaleName(name, LOCALE_NAME_MAX_LENGTH) > 2 && name[0] < 128 && name[1] < 128) {  // "pt-BR"
    code[0] = (char)(name[0] >= L'A' && name[0] <= L'Z' ? name[0] + 32 : name[0]);
    code[1] = (char)(name[1] >= L'A' && name[1] <= L'Z' ? name[1] + 32 : name[1]);
  }
  return code;
}

struct Mutex {
  CRITICAL_SECTION cs;
};
Mutex* mutex_create() {
  Mutex* m = new Mutex;
  InitializeCriticalSection(&m->cs);
  return m;
}
void mutex_destroy(Mutex* m) {
  DeleteCriticalSection(&m->cs);
  delete m;
}
void mutex_lock(Mutex* m) { EnterCriticalSection(&m->cs); }
void mutex_unlock(Mutex* m) { LeaveCriticalSection(&m->cs); }

}  // namespace plat
