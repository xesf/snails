// snails: the game.
//
//   snails                         windowed game (Metal)
//   snails --headless --frames N [--shot-every K] [--out DIR] [--click F,X,Y]...
//                                  software renderer, no window or audio, fixed 1/60 s frames; writes
//                                  DIR/frame_NNNNN.png every K frames (and the last one). --click
//                                  presses the left mouse button at frame F on (X, Y) in 1280 x 720
//                                  coordinates, for scripted checks; --move F,X,Y only moves it.
//                                  --stage THEME:N starts that stage (also without --headless).
//                                  --screen NAME[@GROUP] opens that screen (group MainMenu by default).

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "audio/mixer.h"
#include "codec/codec.h"
#include "content/library.h"
#include "core/file.h"
#include "core/log.h"
#include "gfx/soft_device.h"
#include "input_source.h"
#include "localization/language_manager.h"
#include "platform.h"
#include "snails_game.h"
#include "stages/levels.h"
#include "stages/stage.h"
#include "consts.h"
#include "ui/screen.h"

using namespace brain;
using namespace snails;

namespace {

void audio_callback(f32* out, u32 frames, void* user) { ((Mixer*)user)->mix(out, frames); }

struct Click {
  i32 frame;
  f32 x, y;
  bool press = true;  // false: only move the mouse (--move)
};

// Input for headless runs: the mouse follows the scripted clicks.
struct ScriptedSource : InputSource {
  RawMouse m;
  RawMouse mouse() override { return m; }
  RawKeyboard keyboard() override { return RawKeyboard(); }
  RawGamePad gamepad(i32) override { return RawGamePad(); }
  RawTouch touch() override { return RawTouch(); }
  void set_mouse_position(i32 x, i32 y) override { m.x = (f32)x; m.y = (f32)y; }
  void set_vibration(i32, f32, f32) override {}
  bool app_active() override { return true; }
};

bool write_png(const char* path, const u8* rgba, u32 w, u32 h) {
  Image img;
  img.width = w;
  img.height = h;
  img.rgba.resize(w * h * 4);
  for (u32 i = 0; i < w * h; ++i) {
    memcpy(&img.rgba[i * 4], rgba + i * 4, 3);
    img.rgba[i * 4 + 3] = 255;
  }
  Array<u8> png;
  png_encode(img, png);
  return file_write_atomic(path, png.data(), png.size());
}

Array<String> legacy_save_dirs(const char* user_dir) {
  Array<String> dirs;
  dirs.push(String(user_dir));
  if (const char* home = getenv("HOME")) {
    // GameUserFolderName on macOS (MONOMAC), before the original discarded it and used the working dir.
    dirs.push(String::format("%s/Library/Application Support/2BrainsGames/Snails", home));
  }
  dirs.push(String("."));
  return dirs;
}

LanguageCode system_language() {
  return language_manager::default_system_language(plat::preferred_language());
}

// --stage THEME:N: straight to that stage, through StageStart and Gameplay as the stage panel does.
bool start_stage(const char* spec) {
  char theme_name[16] = {};
  i32 nr = 1;
  Levels* levels = sscanf(spec, "%15[^:]:%d", theme_name, &nr) >= 1 ? Levels::load() : nullptr;
  const LevelStage* ls = levels ? levels->find_stage_info(parse_theme_type(theme_name, ThemeType::ThemeA), nr) : nullptr;
  if (!ls) {
    BRAIN_LOG_ERROR("could not find stage %s", spec);
    return false;
  }
  Levels::current_level_stage = ls;
  ScreenNavigator* nav = services().navigator;
  nav->global_cache.set_bool(global_cache_keys::SHOW_TIP_ON_LOADING, false);
  nav->global_cache.set_bool(global_cache_keys::STAGE_START_SHOW_STAGE_INFO, false);
  nav->navigate_to("InGame", "StageStart");
  return true;
}

// --screen NAME[@GROUP]: straight to a screen, for checking it.
void start_screen(const char* spec) {
  String name(spec), group("MainMenu");
  for (u32 i = 0; i < name.size(); ++i)
    if (name[i] == '@') {
      group = String(name.view().sub(i + 1));
      name = String(name.view().sub(0, i));
      break;
    }
  services().navigator->navigate_to(group, name);
}

int run_headless(const ContentLibrary& lib, i32 frames, i32 shot_every, const char* out_dir, const Array<Click>& clicks,
                 const char* stage_spec, const char* screen_spec) {
  const u32 W = 1280, H = 720;
  SoftDevice dev(W, H);
  ScriptedSource src;
  Mixer mixer(48000);
  String save_dir(out_dir);
  save_dir.append("/save");
  Array<String> no_legacy;
  SnailsGame game(save_dir, no_legacy);
  BrainGame::InitParams p;
  p.device = &dev;
  p.input = &src;
  p.content = &lib;
  p.mixer = &mixer;
  p.backbuffer_width = W;
  p.backbuffer_height = H;
  p.rand_seed = 1;
  p.language = LanguageCode::en;
  if (!game.initialize(p)) return 1;
  dir_create_all(out_dir);
  FixedTicker ticker;
  for (i32 f = 0; f < frames; ++f) {
    src.m.left = false;
    for (const Click& c : clicks)
      if (c.frame == f) {
        src.m.x = c.x;
        src.m.y = c.y;
        src.m.left = c.press;
      }
    u32 n = ticker.advance(1.0 / 60);
    for (u32 i = 0; i < n; ++i) game.tick(ticker.next_tick_length());
    if (f == 0 && stage_spec && !start_stage(stage_spec)) return 1;  // after the startup navigation
    if (f == 0 && screen_spec) start_screen(screen_spec);
    dev.set_render_target(BACKBUFFER);
    game.draw();
    if ((shot_every > 0 && f % shot_every == 0) || f == frames - 1) {
      String path = String::format("%s/frame_%05d.png", out_dir, f);
      if (!write_png(path.c_str(), dev.backbuffer_pixels(), W, H)) BRAIN_LOG_ERROR("could not write %s", path.c_str());
    }
  }
  return 0;
}

int run_window(const ContentLibrary& lib, const char* stage_spec, const char* screen_spec) {
  GfxDevice& dev = *plat::gfx_device();
  plat::PlatformInputSource src;
  Mixer mixer(48000);
  if (!plat::audio_start(48000, audio_callback, &mixer)) BRAIN_LOG_WARN("no audio output");
  SnailsGame game(plat::user_dir(), legacy_save_dirs(plat::user_dir()));
  BrainGame::InitParams p;
  p.device = &dev;
  p.input = &src;
  p.content = &lib;
  p.mixer = &mixer;
  plat::drawable_size(p.backbuffer_width, p.backbuffer_height);
  p.rand_seed = (i32)((u64)(plat::time_seconds() * 1000) % 1000);  // DateTime.Now.Millisecond
  p.language = system_language();
  if (!game.initialize(p)) {
    plat::audio_stop();
    return 1;
  }
  game.set_fullscreen = Delegate<void(bool)>::from(plat::set_fullscreen);

  FixedTicker ticker;
  f64 last = plat::time_seconds();
  while (plat::poll_events() && !game.exiting()) {
    f64 now = plat::time_seconds();
    u32 bw, bh;
    plat::drawable_size(bw, bh);
    game.set_backbuffer_size(bw, bh);
    game.set_active(plat::app_active());
    game.set_full_screen_state(plat::is_fullscreen());
    src.set_view(services().viewport, (f32)services().screen_width, (f32)services().screen_height);
    u32 n = ticker.advance(now - last);
    last = now;
    for (u32 i = 0; i < n; ++i) game.tick(ticker.next_tick_length());
    if (stage_spec && n > 0) {  // after the startup navigation
      if (!start_stage(stage_spec)) break;
      stage_spec = nullptr;
    }
    if (screen_spec && n > 0) {
      start_screen(screen_spec);
      screen_spec = nullptr;
    }
    dev.begin_frame();
    dev.set_render_target(BACKBUFFER);
    dev.clear(Color::black(), true, true, 0);  // the bars around the viewport
    dev.set_viewport(services().viewport);
    game.draw();
    dev.end_frame();
  }
  plat::audio_stop();
  return 0;
}

}  // namespace

int main(int argc, char** argv) {
  bool headless = false;
  i32 frames = 300, shot_every = 0;
  const char* out_dir = "build/shots";
  Array<Click> clicks;
  const char* stage_spec = nullptr;
  const char* screen_spec = nullptr;
  for (int i = 1; i < argc; ++i) {
    if (!strcmp(argv[i], "--headless")) headless = true;
    else if (!strcmp(argv[i], "--frames") && i + 1 < argc) frames = atoi(argv[++i]);
    else if (!strcmp(argv[i], "--shot-every") && i + 1 < argc) shot_every = atoi(argv[++i]);
    else if (!strcmp(argv[i], "--out") && i + 1 < argc) out_dir = argv[++i];
    else if (!strcmp(argv[i], "--stage") && i + 1 < argc) stage_spec = argv[++i];
    else if (!strcmp(argv[i], "--screen") && i + 1 < argc) screen_spec = argv[++i];
    else if (!strcmp(argv[i], "--click") && i + 1 < argc) {
      Click c;
      if (sscanf(argv[++i], "%d,%f,%f", &c.frame, &c.x, &c.y) == 3) clicks.push(c);
    } else if (!strcmp(argv[i], "--move") && i + 1 < argc) {
      Click c;
      c.press = false;
      if (sscanf(argv[++i], "%d,%f,%f", &c.frame, &c.x, &c.y) == 3) clicks.push(c);
    } else {
      fprintf(stderr, "usage: snails [--headless --frames N [--shot-every K] [--out DIR] [--click F,X,Y]... [--move F,X,Y]...]\n");
      return 2;
    }
  }
  if (!headless) {
    plat::Config cfg;
    cfg.title = "Snails";
    if (!plat::init(cfg)) return 1;
  }
  ContentLibrary lib;
  if (!lib.load_all(plat::content_dir())) {
    BRAIN_LOG_ERROR("no packs in %s (run 'make content' or set SNAILS_CONTENT)", plat::content_dir());
    if (!headless) plat::shutdown();
    return 1;
  }
  int rc = headless ? run_headless(lib, frames, shot_every, out_dir, clicks, stage_spec, screen_spec) : run_window(lib, stage_spec, screen_spec);
  if (!headless) plat::shutdown();
  return rc;
}
