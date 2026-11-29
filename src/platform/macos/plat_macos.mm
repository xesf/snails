// macOS platform layer: Cocoa window with a CAMetalLayer, event pump, keyboard/mouse (XNA key codes),
// GameController pads, CoreAudio output, paths, time and mutexes. Built with ARC.

#import <AudioToolbox/AudioToolbox.h>
#import <Cocoa/Cocoa.h>
#import <GameController/GameController.h>
#import <QuartzCore/CAMetalLayer.h>

#include <mach/mach_time.h>
#include <pthread.h>
#include <stdlib.h>
#include <ctype.h>
#include <string.h>
#include <sys/stat.h>

#include "core/log.h"
#include "core/str.h"
#include "metal_device.h"
#include "platform.h"

using namespace brain;

@interface SnailsView : NSView
@end
@implementation SnailsView
- (BOOL)wantsUpdateLayer { return YES; }
- (CALayer*)makeBackingLayer { return [CAMetalLayer layer]; }
- (BOOL)acceptsFirstResponder { return YES; }
- (BOOL)acceptsFirstMouse:(NSEvent*)e { return YES; }
- (void)keyDown:(NSEvent*)e {}  // handled in poll_events; overriding stops the system beep
@end

@interface SnailsWindowDelegate : NSObject <NSWindowDelegate>
@property(nonatomic) BOOL closed;
@end
@implementation SnailsWindowDelegate
- (BOOL)windowShouldClose:(NSWindow*)w {
  self.closed = YES;
  return NO;
}
@end

namespace plat {

namespace {

NSWindow* g_window = nil;
SnailsView* g_view = nil;
SnailsWindowDelegate* g_delegate = nil;
MetalDevice* g_gfx = nullptr;
bool g_quit = false;
KeyboardState g_keyboard = {};
MouseState g_mouse;
GamePadState g_pads[4];
u32 g_text[64];
u32 g_text_count = 0;
mach_timebase_info_data_t g_timebase;
u64 g_time_start = 0;
char g_user_dir[1024];
char g_content_dir[1024];

// macOS virtual key codes (Carbon kVK_*) -> XNA Keys (Windows virtual-key codes).
u8 map_key(unsigned short code) {
  static const u8 table[128] = {
      'A', 'S', 'D', 'F', 'H', 'G', 'Z', 'X', 'C', 'V', 0, 'B', 'Q', 'W', 'E', 'R',          // 0x00
      'Y', 'T', '1', '2', '3', '4', '6', '5', 187, '9', '7', 189, '8', '0', 221, 'O',        // 0x10
      'U', 219, 'I', 'P', 13, 'L', 'J', 222, 'K', 186, 220, 188, 191, 'N', 'M', 190,         // 0x20
      9, 32, 192, 8, 0, 27, 92, 91, 160, 20, 164, 162, 161, 165, 163, 0,                      // 0x30
      0, 110, 0, 106, 0, 107, 0, 0, 0, 0, 0, 111, 13, 0, 109, 0,                              // 0x40
      0, 0, 96, 97, 98, 99, 100, 101, 102, 103, 0, 104, 105, 0, 0, 0,                         // 0x50
      116, 117, 118, 114, 119, 120, 0, 122, 0, 0, 0, 0, 0, 121, 0, 123,                       // 0x60
      0, 0, 45, 36, 33, 46, 115, 35, 113, 34, 112, 37, 39, 40, 38, 0,                         // 0x70
  };
  return code < 128 ? table[code] : 0;
}

void set_key(u8 key, bool down) {
  if (!key) return;
  if (down) g_keyboard.down[key >> 3] |= (u8)(1 << (key & 7));
  else g_keyboard.down[key >> 3] &= (u8)~(1 << (key & 7));
}

void update_modifiers(NSEventModifierFlags f) {
  // flagsChanged does not say which side changed; track the generic state on the left keys.
  set_key(keys::LeftShift, f & NSEventModifierFlagShift);
  set_key(keys::LeftControl, f & NSEventModifierFlagControl);
  set_key(keys::LeftAlt, f & NSEventModifierFlagOption);
  set_key(91, f & NSEventModifierFlagCommand);  // LeftWindows
  set_key(20, f & NSEventModifierFlagCapsLock);
}

void update_mouse_position() {
  NSPoint p = [g_window mouseLocationOutsideOfEventStream];
  NSPoint v = [g_view convertPoint:p fromView:nil];
  CGFloat scale = g_window.backingScaleFactor;
  g_mouse.x = (i32)(v.x * scale);
  g_mouse.y = (i32)((g_view.bounds.size.height - v.y) * scale);
}

void update_gamepads() {
  NSArray<GCController*>* list = [GCController controllers];
  for (u32 i = 0; i < 4; ++i) {
    GamePadState& s = g_pads[i];
    s = GamePadState();
    if (i >= list.count) continue;
    GCExtendedGamepad* g = list[i].extendedGamepad;
    if (!g) continue;
    s.connected = true;
    auto bit = [&](GCControllerButtonInput* b, u32 mask) {
      if (b && b.pressed) s.buttons |= mask;
    };
    bit(g.buttonA, buttons::A);
    bit(g.buttonB, buttons::B);
    bit(g.buttonX, buttons::X);
    bit(g.buttonY, buttons::Y);
    bit(g.leftShoulder, buttons::LeftShoulder);
    bit(g.rightShoulder, buttons::RightShoulder);
    bit(g.buttonMenu, buttons::Start);
    bit(g.buttonOptions, buttons::Back);
    bit(g.leftThumbstickButton, buttons::LeftStick);
    bit(g.rightThumbstickButton, buttons::RightStick);
    bit(g.dpad.up, buttons::DPadUp);
    bit(g.dpad.down, buttons::DPadDown);
    bit(g.dpad.left, buttons::DPadLeft);
    bit(g.dpad.right, buttons::DPadRight);
    s.left_x = g.leftThumbstick.xAxis.value;
    s.left_y = g.leftThumbstick.yAxis.value;
    s.right_x = g.rightThumbstick.xAxis.value;
    s.right_y = g.rightThumbstick.yAxis.value;
    s.left_trigger = g.leftTrigger.value;
    s.right_trigger = g.rightTrigger.value;
  }
}

void drawable_pixels(u32& w, u32& h) {
  CGFloat scale = g_window.backingScaleFactor;
  NSSize sz = g_view.bounds.size;
  w = (u32)max(1.0, sz.width * scale);
  h = (u32)max(1.0, sz.height * scale);
}

void build_menu() {
  NSMenu* bar = [[NSMenu alloc] init];
  NSMenuItem* app_item = [[NSMenuItem alloc] init];
  [bar addItem:app_item];
  NSMenu* app_menu = [[NSMenu alloc] init];
  [app_menu addItemWithTitle:@"Toggle Full Screen" action:@selector(toggleFullScreen:) keyEquivalent:@"f"];
  [app_menu addItemWithTitle:@"Quit Snails" action:@selector(terminate:) keyEquivalent:@"q"];
  app_item.submenu = app_menu;
  NSApp.mainMenu = bar;
}

}  // namespace

bool init(const Config& c) {
  mach_timebase_info(&g_timebase);
  g_time_start = mach_absolute_time();
  @autoreleasepool {
    [NSApplication sharedApplication];
    [NSApp setActivationPolicy:NSApplicationActivationPolicyRegular];
    build_menu();
    [NSApp finishLaunching];

    NSRect frame = NSMakeRect(0, 0, c.width, c.height);
    g_window = [[NSWindow alloc]
        initWithContentRect:frame
                  styleMask:NSWindowStyleMaskTitled | NSWindowStyleMaskClosable | NSWindowStyleMaskMiniaturizable |
                            NSWindowStyleMaskResizable
                    backing:NSBackingStoreBuffered
                      defer:NO];
    g_window.title = [NSString stringWithUTF8String:c.title];
    g_window.collectionBehavior = NSWindowCollectionBehaviorFullScreenPrimary;
    g_window.releasedWhenClosed = NO;
    g_delegate = [[SnailsWindowDelegate alloc] init];
    g_window.delegate = g_delegate;
    g_view = [[SnailsView alloc] initWithFrame:frame];
    g_view.wantsLayer = YES;
    g_window.contentView = g_view;
    [g_window center];
    [g_window makeKeyAndOrderFront:nil];
    [g_window makeFirstResponder:g_view];
    [NSApp activateIgnoringOtherApps:YES];

    CAMetalLayer* layer = (CAMetalLayer*)g_view.layer;
    layer.contentsScale = g_window.backingScaleFactor;
    layer.displaySyncEnabled = c.vsync;
    u32 w, h;
    drawable_pixels(w, h);
    g_gfx = new MetalDevice((__bridge void*)layer, w, h);
    if (c.fullscreen) set_fullscreen(true);
  }
  return true;
}

void shutdown() {
  audio_stop();
  delete g_gfx;
  g_gfx = nullptr;
  [g_window close];
  g_window = nil;
}

bool poll_events() {
  @autoreleasepool {
    g_text_count = 0;
    for (;;) {
      NSEvent* e = [NSApp nextEventMatchingMask:NSEventMaskAny untilDate:nil inMode:NSDefaultRunLoopMode dequeue:YES];
      if (!e) break;
      switch (e.type) {
        case NSEventTypeKeyDown:
        case NSEventTypeKeyUp: {
          bool down = e.type == NSEventTypeKeyDown;
          if (down && (e.modifierFlags & NSEventModifierFlagCommand)) break;  // menu shortcuts
          set_key(map_key(e.keyCode), down);
          if (down) {
            NSString* chars = e.characters;
            for (NSUInteger i = 0; i < chars.length && g_text_count < 64; ++i) {
              unichar ch = [chars characterAtIndex:i];
              if (ch >= 0x20 && ch != 0x7F && (ch < 0xF700 || ch > 0xF8FF)) g_text[g_text_count++] = ch;
            }
          }
          continue;  // do not forward: avoids the beep for unhandled keys
        }
        case NSEventTypeFlagsChanged: update_modifiers(e.modifierFlags); break;
        case NSEventTypeLeftMouseDown: g_mouse.left = true; g_mouse.left_presses++; break;
        case NSEventTypeLeftMouseUp: g_mouse.left = false; break;
        case NSEventTypeRightMouseDown: g_mouse.right = true; g_mouse.right_presses++; break;
        case NSEventTypeRightMouseUp: g_mouse.right = false; break;
        case NSEventTypeOtherMouseDown:
          if (e.buttonNumber == 2) {
            g_mouse.middle = true;
            g_mouse.middle_presses++;
          }
          break;
        case NSEventTypeOtherMouseUp: if (e.buttonNumber == 2) g_mouse.middle = false; break;
        case NSEventTypeScrollWheel:
          g_mouse.wheel += (i32)(e.scrollingDeltaY * (e.hasPreciseScrollingDeltas ? 12.0 : 120.0));
          break;
        default: break;
      }
      [NSApp sendEvent:e];
    }
    [NSApp updateWindows];
    if (g_delegate.closed) g_quit = true;
    if (!g_window.isKeyWindow) memset(g_keyboard.down, 0, sizeof g_keyboard.down);  // no stuck keys
    update_mouse_position();
    update_gamepads();
    u32 w, h;
    drawable_pixels(w, h);
    if (g_gfx) g_gfx->resize_backbuffer(w, h);
  }
  return !g_quit;
}

void set_fullscreen(bool fs) {
  if (is_fullscreen() != fs) [g_window toggleFullScreen:nil];
}

bool is_fullscreen() { return (g_window.styleMask & NSWindowStyleMaskFullScreen) != 0; }

f64 time_seconds() {
  u64 t = mach_absolute_time() - g_time_start;
  return (f64)t * (f64)g_timebase.numer / (f64)g_timebase.denom * 1e-9;
}

GfxDevice* gfx_device() { return g_gfx; }

void drawable_size(u32& w, u32& h) { drawable_pixels(w, h); }

const KeyboardState& keyboard() { return g_keyboard; }
const TouchState& touch() {  // no touch screen
  static TouchState none;
  return none;
}
const char* settings_platform() { return "MacOSX"; }
const MouseState& mouse() { return g_mouse; }
const GamePadState& gamepad(u32 i) { return g_pads[i < 4 ? i : 0]; }

void set_mouse_position(i32 x, i32 y) {
  // Backbuffer pixels -> view points -> window -> screen (Quartz global coordinates: origin top-left).
  CGFloat scale = g_window.backingScaleFactor;
  NSPoint in_view = NSMakePoint(x / scale, g_view.bounds.size.height - y / scale);
  NSPoint in_window = [g_view convertPoint:in_view toView:nil];
  NSRect on_screen = [g_window convertRectToScreen:NSMakeRect(in_window.x, in_window.y, 0, 0)];
  CGFloat screen_h = NSScreen.screens.firstObject.frame.size.height;
  CGWarpMouseCursorPosition(CGPointMake(on_screen.origin.x, screen_h - on_screen.origin.y));
  CGAssociateMouseAndMouseCursorPosition(true);
}

bool app_active() { return g_window.isKeyWindow; }

u32 text_input(u32* out, u32 max_count) {
  u32 n = min(max_count, g_text_count);
  memcpy(out, g_text, n * sizeof(u32));
  return n;
}

// --- Audio ----------------------------------------------------------------------------------------

namespace {
AudioComponentInstance g_unit = nullptr;
AudioCallback g_audio_cb = nullptr;
void* g_audio_user = nullptr;

OSStatus render(void*, AudioUnitRenderActionFlags*, const AudioTimeStamp*, UInt32, UInt32 frames,
                AudioBufferList* io) {
  f32* out = (f32*)io->mBuffers[0].mData;
  if (g_audio_cb) g_audio_cb(out, frames, g_audio_user);
  else memset(out, 0, frames * 2 * sizeof(f32));
  return noErr;
}
}  // namespace

bool audio_start(u32 rate, AudioCallback cb, void* user) {
  audio_stop();
  AudioComponentDescription desc = {};
  desc.componentType = kAudioUnitType_Output;
  desc.componentSubType = kAudioUnitSubType_DefaultOutput;
  desc.componentManufacturer = kAudioUnitManufacturer_Apple;
  AudioComponent comp = AudioComponentFindNext(nullptr, &desc);
  if (!comp || AudioComponentInstanceNew(comp, &g_unit) != noErr) return false;
  AudioStreamBasicDescription fmt = {};
  fmt.mSampleRate = rate;
  fmt.mFormatID = kAudioFormatLinearPCM;
  fmt.mFormatFlags = kAudioFormatFlagIsFloat | kAudioFormatFlagIsPacked;
  fmt.mChannelsPerFrame = 2;
  fmt.mBitsPerChannel = 32;
  fmt.mFramesPerPacket = 1;
  fmt.mBytesPerFrame = 8;
  fmt.mBytesPerPacket = 8;
  AudioUnitSetProperty(g_unit, kAudioUnitProperty_StreamFormat, kAudioUnitScope_Input, 0, &fmt, sizeof fmt);
  AURenderCallbackStruct rcb = {render, nullptr};
  AudioUnitSetProperty(g_unit, kAudioUnitProperty_SetRenderCallback, kAudioUnitScope_Input, 0, &rcb, sizeof rcb);
  g_audio_cb = cb;
  g_audio_user = user;
  if (AudioUnitInitialize(g_unit) != noErr || AudioOutputUnitStart(g_unit) != noErr) {
    audio_stop();
    return false;
  }
  return true;
}

void audio_stop() {
  if (!g_unit) return;
  AudioOutputUnitStop(g_unit);
  AudioUnitUninitialize(g_unit);
  AudioComponentInstanceDispose(g_unit);
  g_unit = nullptr;
  g_audio_cb = nullptr;
}

// --- Files and threads ----------------------------------------------------------------------------

const char* user_dir() {
  if (!g_user_dir[0]) {
    NSArray* dirs = NSSearchPathForDirectoriesInDomains(NSApplicationSupportDirectory, NSUserDomainMask, YES);
    NSString* base = dirs.count ? dirs[0] : NSHomeDirectory();
    snprintf(g_user_dir, sizeof g_user_dir, "%s/Snails", base.UTF8String);
    mkdir(g_user_dir, 0755);
  }
  return g_user_dir;
}

const char* content_dir() {
  if (!g_content_dir[0]) {
    const char* env = getenv("SNAILS_CONTENT");
    NSString* bundled = [[NSBundle mainBundle].resourcePath stringByAppendingPathComponent:@"content"];
    if (env) snprintf(g_content_dir, sizeof g_content_dir, "%s", env);
    else if ([[NSFileManager defaultManager] fileExistsAtPath:bundled])
      snprintf(g_content_dir, sizeof g_content_dir, "%s", bundled.UTF8String);
    else snprintf(g_content_dir, sizeof g_content_dir, "build/content");
  }
  return g_content_dir;
}

const char* preferred_language() {
  static char code[3] = {'e', 'n', 0};
  NSString* lang = [NSLocale preferredLanguages].firstObject;
  if (lang.length >= 2) {
    code[0] = (char)tolower([lang characterAtIndex:0]);
    code[1] = (char)tolower([lang characterAtIndex:1]);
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
