#include <stdlib.h>
#include <unistd.h>
#include "audio/mixer.h"
#include "brain_game.h"
#include "content/library.h"
#include "gfx/soft_device.h"
#include "resources/resource_manager.h"
#include "test.h"

using namespace brain;

TEST(fixed_ticker_splits_time_into_exact_ticks) {
  FixedTicker t(120);
  CHECK(t.advance(1.0 / 60) == 2);
  i64 sum = 0;
  for (int i = 0; i < 120; ++i) sum += t.next_tick_length().ticks;
  CHECK(sum == TimeSpan::TICKS_PER_SECOND);  // 83333 and 83334 tick steps add up to one second
  CHECK(t.advance(0.004) == 0 && t.alpha() > 0.47 && t.alpha() < 0.49);
  CHECK(t.advance(10.0) == 8);  // a stall drops the backlog
  CHECK(t.advance(0) == 0);
}

namespace {

struct NullSource : InputSource {
  RawMouse mouse() override { return RawMouse(); }
  RawKeyboard keyboard() override { return RawKeyboard(); }
  RawGamePad gamepad(i32) override { return RawGamePad(); }
  RawTouch touch() override { return RawTouch(); }
  void set_mouse_position(i32, i32) override {}
  void set_vibration(i32, f32, f32) override {}
  bool app_active() override { return true; }
};

struct ProbeScreen : UIScreen {
  String id;
  int updates = 0;
  ProbeScreen(ScreenNavigator* nav, StrView sid) : UIScreen(nav), id(sid) {}
  void on_update(const BrainGameTime&) override { ++updates; }
};

// The engine half of SnailsGame: settings from game-settings, a probe screen for every id.
struct TestGame : BrainGame {
  BrainSettings st;
  Array<ProbeScreen*> created;
  Screen* create_screen(ScreenNavigator* nav, StrView id) override {
    ProbeScreen* s = new ProbeScreen(nav, id);
    created.push(s);
    return s;
  }
  void load_settings() override {
    const Record* r = resources().record("game-settings", CACHE_STATIC);
    if (r && st.load(*r, "MacOSX")) settings_ = &st;
    st.use_achievements = false;
  }
};

}  // namespace

TEST(brain_game_boots_the_startup_screen) {
  ContentLibrary lib;
  if (!lib.load_all(SNAILS_CONTENT_DIR)) {
    printf("  (skipped: no packs in %s)\n", SNAILS_CONTENT_DIR);
    return;
  }
  Services saved = services();
  {
    SoftDevice dev(1280, 720);
    NullSource src;
    Mixer mixer(48000);
    Cursor cursor;
    services().cursor = &cursor;
    TestGame game;
    BrainGame::InitParams p;
    p.device = &dev;
    p.input = &src;
    p.content = &lib;
    p.mixer = &mixer;
    p.backbuffer_width = 1920;  // 16:10: bars top and bottom
    p.backbuffer_height = 1200;
    CHECK(game.initialize(p));
    CHECK(services().viewport.y == 60 && services().viewport.height == 1080);
    game.navigator().navigate_to_startup();
    FixedTicker ticker;
    for (int frame = 0; frame < 10; ++frame) {
      u32 n = ticker.advance(1.0 / 60);
      for (u32 i = 0; i < n; ++i) game.tick(ticker.next_tick_length());
      game.draw();
    }
    CHECK(!game.created.empty());
    Screen* active = game.navigator().active_screen();
    CHECK(active != nullptr);
    i32 updates = 0;
    for (ProbeScreen* s : game.created) updates += s->updates;
    CHECK(updates > 0);
    game.set_current_language(LanguageCode::pt);
    CHECK(services().current_language == LanguageCode::pt);
    InputBase::destroy_devices();
  }
  Services& s = services();
  s.cursor = saved.cursor;
  s.device = saved.device;
  s.brain_settings = saved.brain_settings;
  s.current_language = saved.current_language;
  s.viewport = saved.viewport;
  s.render_transform = saved.render_transform;
}

#include "player/achievements.h"
#include "player/achievements_type.h"
#include "snails_game.h"

TEST(achievements_are_earned_queued_and_saved) {
  ContentLibrary lib;
  if (!lib.load_all(SNAILS_CONTENT_DIR)) {
    printf("  (skipped: no packs in %s)\n", SNAILS_CONTENT_DIR);
    return;
  }
  char tmpl[] = "/tmp/snails_ach_XXXXXX";
  const char* dir = mkdtemp(tmpl);
  CHECK(dir != nullptr);
  Services saved = services();
  {
    SoftDevice dev(1280, 720);
    NullSource src;
    Mixer mixer(48000);
    Array<String> no_legacy;
    snails::SnailsGame game(dir, no_legacy);
    BrainGame::InitParams p;
    p.device = &dev;
    p.input = &src;
    p.content = &lib;
    p.mixer = &mixer;
    p.backbuffer_width = 1280;
    p.backbuffer_height = 720;
    CHECK(game.initialize(p));
    AchievementsManager* am = services().achievements;
    CHECK(am != nullptr);
    snails::PlayerProfile* prof = game.profiles().current_profile();
    CHECK(prof != nullptr);
    i32 first = snails::achievements_type::SuccessfullyCompleteFirstLevel;
    CHECK(!prof->is_achievement_earned(first));
    am->notify(first);
    CHECK(prof->is_achievement_earned(first));
    CHECK(am->has_achievements_in_queue());
    // A counted one: progress below the quantity, earned at it.
    i32 escort = snails::achievements_type::SafelyEscort100Snails;
    prof->player_stats.set_total_snails_safe(50);
    CHECK(am->verify(escort) == 50);
    CHECK(!prof->is_achievement_earned(escort));
    prof->player_stats.set_total_snails_safe(100);
    CHECK(prof->is_achievement_earned(escort));
    // The award balloon is drawn over the screens.
    game.navigator().navigate_to_startup();
    FixedTicker ticker;
    for (int frame = 0; frame < 30; ++frame) {
      u32 n = ticker.advance(1.0 / 60);
      for (u32 i = 0; i < n; ++i) game.tick(ticker.next_tick_length());
      dev.set_render_target(BACKBUFFER);
      game.draw();
    }
    const u8* px = dev.backbuffer_pixels();
    const u8* at = px + (14 * 1280 + 360) * 4;  // the balloon's grey background, right of the text
    CHECK(at[0] == 60 && at[1] == 60 && at[2] == 60);
    InputBase::destroy_devices();
  }
  Services& s = services();
  s.cursor = saved.cursor;
  s.device = saved.device;
  s.brain_settings = saved.brain_settings;
  s.current_language = saved.current_language;
  s.viewport = saved.viewport;
  s.render_transform = saved.render_transform;
  s.achievements = saved.achievements;
}

#include "data/record.h"
#include "stages/stage_object.h"

TEST(stage_object_flags_add_pipe_separated_numbers) {
  // DataFileRecord.GetFlagsTypeValue: "1|2|4" is split on '|' and the parts are added. TRAMPOLINE's
  // "64|131|1024" carries CanCollide (2), without which it never tests the snails.
  Record r("Object");
  r.add("staticFlags", FieldValue::str("64|131|1024"));
  r.add("dynamicFlags", FieldValue::str("1"));
  snails::StageObject o(snails::StageObjectType::Trampoline);
  o.init_from_record(r);
  CHECK(o.static_flags == 64 + 131 + 1024);
  CHECK(o.can_collide());
  CHECK(o.dynamic_flags == 1);
}

namespace {
struct PadSource : InputSource {  // a connected pad and a mouse, driven by the test
  RawMouse m;
  RawGamePad g;
  RawMouse mouse() override { return m; }
  RawKeyboard keyboard() override { return RawKeyboard(); }
  RawGamePad gamepad(i32 i) override { return i == 0 ? g : RawGamePad(); }
  RawTouch touch() override { return RawTouch(); }
  void set_mouse_position(i32 x, i32 y) override { m.x = (f32)x; m.y = (f32)y; }
  void set_vibration(i32, f32, f32) override {}
  bool app_active() override { return true; }
};
}  // namespace

TEST(input_mode_follows_the_last_device_used) {
  // LiveInputSwitching (on for desktops): the gamepad's Xbox mode (snapping menu cursor) when the pad
  // is used, the PC's free mouse cursor when the mouse is.
  ContentLibrary lib;
  if (!lib.load_all(SNAILS_CONTENT_DIR)) {
    printf("  (skipped: no packs in %s)\n", SNAILS_CONTENT_DIR);
    return;
  }
  Services saved = services();
  {
    SoftDevice dev(1280, 720);
    PadSource src;
    src.g.connected = true;
    Mixer mixer(48000);
    Cursor cursor;
    services().cursor = &cursor;
    TestGame game;
    BrainGame::InitParams p;
    p.device = &dev;
    p.input = &src;
    p.content = &lib;
    p.mixer = &mixer;
    CHECK(game.initialize(p));
    BrainSettings& st = game.settings();
    CHECK(st.live_input_switching);
    CHECK(!st.gamepad_mode() && st.menu_cursor_mode == CursorMode::Free);
    game.navigator().navigate_to_startup();
    FixedTicker ticker;
    auto frames = [&](int count) {
      for (int f = 0; f < count; ++f) {
        u32 n = ticker.advance(1.0 / 60);
        for (u32 i = 0; i < n; ++i) game.tick(ticker.next_tick_length());
      }
    };
    frames(5);
    src.g.buttons = 0x1000;  // A
    frames(1);
    CHECK(st.gamepad_mode() && st.menu_cursor_mode == CursorMode::SnapToControl);
    CHECK(services().settings.use_gamepad && !services().settings.use_mouse);
    UIScreen* ui = game.navigator().active_screen() ? game.navigator().active_screen()->as_ui_screen() : nullptr;
    CHECK(ui && ui->cursor_mode == CursorMode::SnapToControl);
    src.g.buttons = 0;
    frames(2);
    CHECK(st.gamepad_mode());  // an idle pad keeps the mode
    src.m.x = 300;
    src.m.y = 200;
    frames(1);
    CHECK(!st.gamepad_mode() && st.menu_cursor_mode == CursorMode::Free && services().settings.use_mouse);
    CHECK(ui->cursor_mode == CursorMode::Free);
    InputBase::destroy_devices();
  }
  Services& s = services();
  s.cursor = saved.cursor;
  s.device = saved.device;
  s.brain_settings = saved.brain_settings;
  s.settings = saved.settings;
  s.viewport = saved.viewport;
  s.render_transform = saved.render_transform;
}
