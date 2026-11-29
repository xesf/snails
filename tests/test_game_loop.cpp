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
