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
//   --size WxH (headless back buffer, default 1280x720) and --letterbox (keep the original's
//   letterboxed 1280 x 720 instead of extending the view) apply to every mode. --platform NAME runs
//   headless with another platform's settings, e.g. --platform PSMobile --size 960x544 for the Vita.
//   snails --frames N [--shot-every K] [--out DIR] [--stage THEME:N]
//                                  the window on the platform's GPU renderer, but stepped like
//                                  --headless (fixed 1/60 s frames, seed 1) and closed after N frames,
//                                  writing the same PNGs: diffing them against --headless checks the
//                                  GPU backend on real game frames.
//   snails --replay FILE.SGD [--out DIR] [--shot-every K] [--max-minutes M] [--record FILE.SGD]
//                                  plays an original gameplay recording headless at the original's
//                                  60 Hz and prints whether the stage was completed and the medal won;
//                                  exits 0 when the stage was completed with at least the recorded
//                                  medal. Frames are drawn only with --shot-every.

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
#include "stages/gameplay_recorder.h"
#include "stages/stage.h"
#include "screens/how_to_play_screen.h"
#include "tutorials/tutorial.h"
#include "consts.h"
#include "ui/screen.h"

using namespace brain;
using namespace snails;

namespace {

void audio_callback(f32* out, u32 frames, void* user) { ((Mixer*)user)->mix(out, frames); }

struct PadPress {  // --pad FRAME,HEXBUTTONS: held for 3 frames
  i32 frame;
  u32 buttons;
};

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
  RawGamePad pad;  // --pad: pad 0 is connected, with the scripted buttons
  RawGamePad gamepad(i32 i) override { return i == 0 ? pad : RawGamePad(); }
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

// The boot navigates to the startup screens on its second tick; --stage, --screen and --replay
// navigate after that, or the boot's navigation would replace theirs.
constexpr u32 BOOT_NAVIGATION_TICKS = 2;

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

bool g_howto = false;                          // --howto: the How to Play pages, all unlocked (the Vita manual)
u32 g_headless_w = 1280, g_headless_h = 720;  // --size
bool g_extend_view = true;                     // --letterbox turns it off
const char* g_settings_platform = nullptr;     // --platform (headless): another platform's settings

int run_headless(const ContentLibrary& lib, i32 frames, i32 shot_every, const char* out_dir, const Array<Click>& clicks,
                 const Array<PadPress>& pads,
                 const char* stage_spec, const char* screen_spec) {
  const u32 W = g_headless_w, H = g_headless_h;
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
  p.extend_view = g_extend_view;
  if (g_settings_platform) p.settings_platform = g_settings_platform;
  p.rand_seed = 1;
  p.language = LanguageCode::en;
  if (!game.initialize(p)) return 1;
  dir_create_all(out_dir);
  FixedTicker ticker;
  u32 ticks = 0;
  for (i32 f = 0; f < frames; ++f) {
    src.m.left = false;
    src.pad.connected = true;
    src.pad.buttons = 0;
    for (const PadPress& pp : pads)
      if (f >= pp.frame && f < pp.frame + 3) src.pad.buttons |= pp.buttons;
    for (const Click& c : clicks)
      if (c.frame == f) {
        src.m.x = c.x;
        src.m.y = c.y;
        src.m.left = c.press;
      }
    u32 n = ticker.advance(1.0 / 60);
    for (u32 i = 0; i < n; ++i) game.tick(ticker.next_tick_length());
    ticks += n;
    if (ticks >= BOOT_NAVIGATION_TICKS) {
      if (stage_spec && !start_stage(stage_spec)) return 1;
      stage_spec = nullptr;
      if (g_howto && ticks >= 600) {  // once the boot screens are up
        if (Tutorial* t = Tutorial::instance()) {
          for (TutorialTopic* topic : t->topics()) topic->always_unlocked_in_help = true;
          UIHowToPlayWindow::capture_mode = true;
          HowToPlayScreen::pop_up(t->topics(), false);
        }
        g_howto = false;
      }
      if (screen_spec) start_screen(screen_spec);
      screen_spec = nullptr;
    }
    dev.set_render_target(BACKBUFFER);
    game.draw();
    if ((shot_every > 0 && f % shot_every == 0) || f == frames - 1) {
      String path = String::format("%s/frame_%05d.png", out_dir, f);
      if (!write_png(path.c_str(), dev.backbuffer_pixels(), W, H)) BRAIN_LOG_ERROR("could not write %s", path.c_str());
    }
  }
  return 0;
}

const char* MEDAL_NAMES[] = {"None", "Bronze", "Silver", "Gold"};

const char* medal_name(i32 m) { return m >= 0 && m < 4 ? MEDAL_NAMES[m] : "?"; }

// The medal a recording reached: its header (V1.2) or, for older files, the file name ("_Gold").
i32 recorded_medal(const GameplayRecorder::Record& rec) {
  if (rec.medal_won >= 0) return rec.medal_won;
  String lower(rec.filename);  // strcasestr is not in every libc (newlib)
  char* s = (char*)lower.c_str();
  for (; *s; ++s)
    if (*s >= 'A' && *s <= 'Z') *s = (char)(*s + 32);
  const char* name = lower.c_str();
  if (strstr(name, "gold")) return 3;
  if (strstr(name, "silver")) return 2;
  if (strstr(name, "bronze")) return 1;
  return 0;
}

int run_replay(const ContentLibrary& lib, const char* file, const char* out_dir, i32 shot_every, i32 max_minutes,
               const char* record_to) {
  GameplayRecorder::Record rec;
  if (!GameplayRecorder::read(file, rec, nullptr)) return 1;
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
  FixedTicker ticker(60);  // the original's fixed time step
  const i32 max_frames = max_minutes * 60 * 60;
  const LevelStage* ls = nullptr;
  bool started = false;
  u32 ticks = 0;
  for (i32 f = 0; f < max_frames; ++f) {
    u32 n = ticker.advance(1.0 / 60);
    for (u32 i = 0; i < n; ++i) game.tick(ticker.next_tick_length());
    ticks += n;
    if (!started && ticks >= BOOT_NAVIGATION_TICKS) {
      started = true;
      Levels* levels = Levels::load();
      if (levels)
        for (const LevelStage& s : levels->stages())
          if (s.stage_key == rec.stage_key) ls = &s;
      if (!ls) {
        BRAIN_LOG_ERROR("no stage with key %s", rec.stage_key.c_str());
        return 1;
      }
      Levels::current_level_stage = ls;
      GameplayRecorder::pending_playback = String(file);
      if (record_to) GameplayRecorder::pending_recording = String(record_to);
      ScreenNavigator* nav = services().navigator;
      nav->global_cache.set_bool(global_cache_keys::SHOW_TIP_ON_LOADING, false);
      nav->global_cache.set_bool(global_cache_keys::STAGE_START_SHOW_STAGE_INFO, false);
      nav->navigate_to("InGame", "StageStart");
    }
    bool shot = shot_every > 0 && f % shot_every == 0;
    // StageStart loads the stage only after drawing its leaves: draw until the replay is running.
    bool loading = !Stage::current() || !Stage::current()->gameplay_recorder.enabled;
    if (shot || loading) {
      dev.set_render_target(BACKBUFFER);
      game.draw();
    }
    if (shot) {
      String path = String::format("%s/frame_%06d.png", out_dir, f);
      if (!write_png(path.c_str(), dev.backbuffer_pixels(), W, H)) BRAIN_LOG_ERROR("could not write %s", path.c_str());
    }
    if (GameplayRecorder::last_result.ended) break;
  }
  const GameplayRecorder::Result& r = GameplayRecorder::last_result;
  i32 expected = recorded_medal(rec);
  bool pass = r.ended && r.completed && r.medal_won >= expected;
  f64 rec_s = rec.time_taken.total_seconds(), got_s = r.time_taken.total_seconds();
  printf("%s %s %s stage=Theme%c:%d recorded=%s got=%s completed=%d score=%d/%d time=%.3f/%.3f\n", pass ? "PASS" : "FAIL", file,
         rec.description.c_str(), ls ? (char)('A' + (i32)ls->theme_id) : '?', ls ? ls->stage_nr : 0, medal_name(expected),
         r.ended ? medal_name(r.medal_won) : "(not ended)", r.completed ? 1 : 0, r.total_score, rec.total_score, got_s, rec_s);
  if (r.ended)
    printf("  build %d/%d snails safe=%d dead=%d coins g/s/b=%d/%d/%d points snails=%d time=%d coins=%d\n", r.build_nr,
           rec.build_nr, r.snails_safe, r.snails_dead, r.gold_coins, r.silver_coins, r.bronze_coins, r.snails_points,
           r.time_points, r.coin_points);
  return pass ? 0 : 3;
}

// frames > 0: scripted (fixed step, seed 1, screenshots), for comparing with --headless.
int run_window(const ContentLibrary& lib, const char* stage_spec, const char* screen_spec, i32 frames, i32 shot_every,
               const char* out_dir) {
  const bool scripted = frames > 0;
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
  p.extend_view = g_extend_view;
  p.settings_platform = plat::settings_platform();
  p.rand_seed = (i32)((u64)(plat::time_seconds() * 1000) % 1000);  // DateTime.Now.Millisecond
  p.language = system_language();
  if (scripted) {
    p.rand_seed = 1;
    p.language = LanguageCode::en;
    dir_create_all(out_dir);
  }
  BRAIN_LOG_INFO("game initialize");
  if (!game.initialize(p)) {
    BRAIN_LOG_ERROR("game initialize failed");
    plat::audio_stop();
    return 1;
  }
  BRAIN_LOG_INFO("game initialized");
  game.set_fullscreen = Delegate<void(bool)>::from(plat::set_fullscreen);

  FixedTicker ticker;
  f64 last = plat::time_seconds();
  u32 ticks = 0;
  for (i32 f = 0; plat::poll_events() && !game.exiting() && (!scripted || f < frames); ++f) {
    f64 now = plat::time_seconds();
    u32 bw, bh;
    plat::drawable_size(bw, bh);
    game.set_backbuffer_size(bw, bh);
    game.set_active(plat::app_active());
    game.set_full_screen_state(plat::is_fullscreen());
    src.set_view(services().viewport, (f32)services().screen_width, (f32)services().screen_height);
    u32 n = ticker.advance(scripted ? 1.0 / 60 : now - last);  // scripted: exactly one frame, as --headless
    last = now;
    for (u32 i = 0; i < n; ++i) game.tick(ticker.next_tick_length());
    ticks += n;
    if (ticks >= BOOT_NAVIGATION_TICKS) {
      if (stage_spec && !start_stage(stage_spec)) break;
      stage_spec = nullptr;
      if (screen_spec) start_screen(screen_spec);
      screen_spec = nullptr;
    }
    dev.begin_frame();
    dev.set_render_target(BACKBUFFER);
    dev.clear(Color::black(), true, true, 0);  // the bars around the viewport
    dev.set_viewport(services().viewport);
    game.draw();
    if (scripted && ((shot_every > 0 && f % shot_every == 0) || f == frames - 1)) {
      Array<u8> px;
      u32 w = 0, h = 0;
      if (dev.read_pixels(px, w, h)) {
        String path = String::format("%s/frame_%05d.png", out_dir, f);
        if (!write_png(path.c_str(), px.data(), w, h)) BRAIN_LOG_ERROR("could not write %s", path.c_str());
      }
    }
    dev.end_frame();
    if (f == 0) BRAIN_LOG_INFO("first frame drawn");
  }
  BRAIN_LOG_INFO("main loop ended (exiting=%d)", (int)game.exiting());
  plat::audio_stop();
  return 0;
}

}  // namespace

int main(int argc, char** argv) {
  bool headless = false;
  i32 frames = 0, shot_every = 0;  // frames: 300 with --headless
  const char* out_dir = "build/shots";
  Array<Click> clicks;
  Array<PadPress> pads;
  const char* stage_spec = nullptr;
  const char* screen_spec = nullptr;
  const char* replay_file = nullptr;
  const char* record_to = nullptr;
  i32 max_minutes = 20;
  for (int i = 1; i < argc; ++i) {
    if (!strcmp(argv[i], "--headless")) headless = true;
    else if (!strcmp(argv[i], "--frames") && i + 1 < argc) frames = atoi(argv[++i]);
    else if (!strcmp(argv[i], "--shot-every") && i + 1 < argc) shot_every = atoi(argv[++i]);
    else if (!strcmp(argv[i], "--out") && i + 1 < argc) out_dir = argv[++i];
    else if (!strcmp(argv[i], "--stage") && i + 1 < argc) stage_spec = argv[++i];
    else if (!strcmp(argv[i], "--screen") && i + 1 < argc) screen_spec = argv[++i];
    else if (!strcmp(argv[i], "--replay") && i + 1 < argc) replay_file = argv[++i];
    else if (!strcmp(argv[i], "--record") && i + 1 < argc) record_to = argv[++i];
    else if (!strcmp(argv[i], "--max-minutes") && i + 1 < argc) max_minutes = atoi(argv[++i]);
    else if (!strcmp(argv[i], "--size") && i + 1 < argc) sscanf(argv[++i], "%ux%u", &g_headless_w, &g_headless_h);
    else if (!strcmp(argv[i], "--letterbox")) g_extend_view = false;
    else if (!strcmp(argv[i], "--howto")) g_howto = true;
    else if (!strcmp(argv[i], "--platform") && i + 1 < argc) g_settings_platform = argv[++i];
    else if (!strcmp(argv[i], "--pad") && i + 1 < argc) {
      PadPress pp = {};
      unsigned b = 0;
      if (sscanf(argv[++i], "%d,%x", &pp.frame, &b) == 2) {
        pp.buttons = b;
        pads.push(pp);
      }
    } else if (!strcmp(argv[i], "--click") && i + 1 < argc) {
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
  if (replay_file) headless = true;
  if (headless && frames == 0) frames = 300;
  if (!headless) {
    plat::Config cfg;
    cfg.title = "Snails";
    BRAIN_LOG_INFO("platform init");
    if (!plat::init(cfg)) return 1;
    BRAIN_LOG_INFO("platform ready");
  }
  ContentLibrary lib;
  if (!lib.load_all(plat::content_dir())) {
    BRAIN_LOG_ERROR("no packs in %s (run 'make content' or set SNAILS_CONTENT)", plat::content_dir());
    if (!headless) plat::shutdown();
    return 1;
  }
  BRAIN_LOG_INFO("content loaded from %s", plat::content_dir());
  if (replay_file) return run_replay(lib, replay_file, out_dir, shot_every, max_minutes, record_to);
  int rc = headless ? run_headless(lib, frames, shot_every, out_dir, clicks, pads, stage_spec, screen_spec) : run_window(lib, stage_spec, screen_spec, frames, shot_every, out_dir);
  if (!headless) plat::shutdown();
  return rc;
}
