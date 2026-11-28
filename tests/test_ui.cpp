#include <math.h>

#include "game_services.h"
#include "gfx/soft_device.h"
#include "settings.h"
#include "test.h"
#include "ui/screen.h"

using namespace brain;

namespace {

struct FakeSource : InputSource {
  RawMouse m;
  RawMouse mouse() override { return m; }
  RawKeyboard keyboard() override { return RawKeyboard(); }
  RawGamePad gamepad(i32) override { return RawGamePad(); }
  RawTouch touch() override { return RawTouch(); }
  void set_mouse_position(i32 x, i32 y) override { m.x = (f32)x; m.y = (f32)y; }
  void set_vibration(i32, f32, f32) override {}
  bool app_active() override { return true; }
};

// Services the UI reads through BrainGame statics, on a 1280 x 720 software device.
struct UiEnv {
  SoftDevice dev{1280, 720};
  SpriteBatch sb{dev};
  BrainSettings settings;
  Cursor cursor;
  FakeSource src;
  Services saved = services();
  UiEnv() {
    Services& s = services();
    s.device = &dev;
    s.sprite_batch = &sb;
    s.screen_width = 1280;
    s.screen_height = 720;
    s.render_transform = Matrix::orthographic_off_center(0, 1280, 720, 0, -1, 1);
    const u8 white[4] = {255, 255, 255, 255};
    s.rect_texture = dev.create_texture(1, 1, white);
    settings.use_mouse = true;
    settings.use_keyboard = true;
    settings.use_gamepad = settings.use_touch = false;
    settings.use_achievements = false;
    settings.presentation_mode = "HD";
    s.brain_settings = &settings;
    s.cursor = &cursor;
    InputBase::destroy_devices();
  }
  ~UiEnv() {
    InputBase::destroy_devices();
    Services& s = services();
    s.device = saved.device;
    s.sprite_batch = saved.sprite_batch;
    s.brain_settings = saved.brain_settings;
    s.cursor = saved.cursor;
    s.navigator = saved.navigator;
  }
};

BrainGameTime tick(f64 ms = 16) {
  BrainGameTime t;
  t.update(TimeSpan::from_ms(ms), TimeSpan::from_ms(ms));
  return t;
}

struct Counter {
  int n = 0;
  void hit(UIControl*) { ++n; }
};

struct TestScreen : UIScreen {
  Ref<UIControl> button;
  Counter accepted;
  int starts = 0, closes = 0, popup_closed = 0;
  explicit TestScreen(ScreenNavigator* nav) : UIScreen(nav) {}
  void on_start() override { ++starts; }
  void on_close() override { ++closes; }
  void close_popup() { close(); }
  void on_load() override {
    button = make_ref<UIControl>(this);
    button->set_size(Size(2000, 2000));  // 256 x 144 pixels
    button->set_parent_alignment(align::HorizontalyVertically);
    button->on_accept.add(UIControl::UIEvent::Handler::bind<Counter, &Counter::hit>(&accepted));
    controls().add(button);
  }
};

Screen* make_screen(ScreenNavigator* nav, StrView id) {
  if (id == "Main" || id == "Popup") return new TestScreen(nav);
  return nullptr;
}

}  // namespace

TEST(ui_layout_alignment_and_units) {
  UiEnv env;
  ScreenNavigator nav(env.src, ScreenNavigator::ScreenFactory::from(make_screen));
  TestScreen screen(&nav);
  screen.initialize(&nav);
  screen.load();
  UIControl& b = *screen.button;
  b.update_layout();
  CHECK(b.position() == Vector2(4000, 4000));  // centred in the 10000 x 10000 screen
  BoundingSquare bb = b.bounding_box();
  CHECK(fabsf(bb.left() - 512) < 1e-3f && fabsf(bb.top() - 288) < 1e-3f && fabsf(bb.width() - 256) < 1e-3f);
  CHECK(b.center_in_pixels() == Vector2(640, 360));
}

TEST(ui_focus_and_accept_from_mouse) {
  UiEnv env;
  ScreenNavigator nav(env.src, ScreenNavigator::ScreenFactory::from(make_screen));
  services().navigator = &nav;
  TestScreen screen(&nav);
  screen.initialize(&nav);
  screen.load();
  screen.start();
  env.src.m.x = 640;
  env.src.m.y = 360;
  BrainGameTime t = tick();
  InputBase::update_devices(t);
  nav.input().update(t);
  env.cursor.position = Vector2(640, 360);  // Cursor.Update follows the mouse only for the navigator's screen
  screen.input()->update(t);
  screen.update(t);
  CHECK(screen.button->cursor_inside() && screen.focus_control() == screen.button.get());
  env.src.m.left = true;  // click: press, then release
  t = tick();
  InputBase::update_devices(t);
  screen.input()->update(t);
  screen.update(t);
  env.src.m.left = false;
  t = tick();
  InputBase::update_devices(t);
  screen.input()->update(t);
  screen.update(t);
  CHECK(screen.accepted.n == 1);
  env.src.m.x = 10;  // leave
  env.cursor.position = Vector2(10, 360);
  t = tick();
  InputBase::update_devices(t);
  nav.input().update(t);
  screen.input()->update(t);
  screen.update(t);
  CHECK(!screen.button->cursor_inside());
}

TEST(ui_timer_and_global_cache) {
  UiEnv env;
  ScreenNavigator nav(env.src, ScreenNavigator::ScreenFactory::from(make_screen));
  TestScreen screen(&nav);
  Ref<UITimer> timer = make_ref<UITimer>(&screen, 100.0, true);
  Counter fired;
  timer->on_timer.add(UIControl::UIEvent::Handler::bind<Counter, &Counter::hit>(&fired));
  timer->enabled = true;
  for (int i = 0; i < 25; ++i) timer->update(tick(10));  // 250 ms with a 100 ms snooze timer
  CHECK(fired.n == 2);
  ScreenGlobalCache& c = nav.global_cache;
  c.set_bool("AUTO_SELECT_STAGE", true);
  c.set_int("CURRENT_SCREEN", 7);
  c.set_string("NEW_GAME_BACK_SCREEN", "MainMenu");
  CHECK(c.get_bool("AUTO_SELECT_STAGE") && c.get_int("CURRENT_SCREEN") == 7);
  CHECK(c.get_string("NEW_GAME_BACK_SCREEN") == "MainMenu" && c.get_int("MISSING", -1) == -1);
  c.remove("CURRENT_SCREEN");
  CHECK(!c.contains("CURRENT_SCREEN"));
}

TEST(ui_navigator_navigate_popup_and_fade) {
  UiEnv env;
  ScreenNavigator nav(env.src, ScreenNavigator::ScreenFactory::from(make_screen));
  services().navigator = &nav;
  // Groups normally come from ScreensData content; set one up directly.
  Record data("ScreensData");
  data.add("StartupGroup", FieldValue::str("Menu"));
  data.add("StartupScreen", FieldValue::str("Main"));
  Record& g = data.add_child("ScreenGroup");
  g.add("Id", FieldValue::str("Menu"));
  const char* ids[2] = {"Main", "Popup"};
  for (const char* id : ids) g.add_child("Screen").add("Type", FieldValue::str(id));
  ScreensData sd;
  sd.init_from_record(data);
  CHECK(sd.group("Menu") && sd.group("Menu")->screens.size() == 2 && sd.startup_screen == "Main");
  nav.set_screens_data(sd);

  // NavigateTo with an open transition: GroupLoad, NavigateTo, OpenTransition, then RemoveTransition.
  nav.navigate_to("Menu", "Main", Ref<Transition>(), make_ref<FadeInTransition>(0.01f));
  BrainGameTime t;
  for (int i = 0; i < 5; ++i) {
    t = tick();
    nav.update(t);
  }
  TestScreen* main = (TestScreen*)nav.active_screen();
  CHECK(main && main->id == "Main" && main->starts == 1 && main->is_active());
  for (int i = 0; i < 20; ++i) {  // the fade takes 100 ms at 0.01 per ms
    t = tick(10);
    nav.update(t);
  }
  nav.draw();  // draws without a transition now
  nav.pop_up("Popup");
  t = tick();
  nav.update(t);
  TestScreen* pop = (TestScreen*)nav.active_screen();
  CHECK(pop && pop->id == "Popup" && !main->is_active() && pop->is_active());
  pop->close_popup();
  t = tick();
  nav.update(t);
  CHECK(nav.active_screen() == main && main->is_active() && pop->closes == 1);
  services().navigator = nullptr;
}
