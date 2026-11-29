#include <math.h>

#include "game_services.h"
#include "gfx/soft_device.h"
#include "settings.h"
#include "test.h"
#include "ui/controls.h"
#include "ui/screen.h"

using namespace brain;

namespace {

struct FakeSource : InputSource {
  RawMouse m;
  RawMouse mouse() override { return m; }
  RawKeyboard k;
  RawKeyboard keyboard() override { return k; }
  void key(u8 code, bool down) {
    if (down) k.down[code >> 3] |= (u8)(1 << (code & 7));
    else k.down[code >> 3] &= (u8)~(1 << (code & 7));
  }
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

namespace {
struct LastFrames {
  int n = 0;
  void hit() { ++n; }
};

// A 64 x 32 pixel sprite (500 x 444.4 units on the 1280 x 720 screen) with a hot spot inset by 8 px.
Sprite make_sprite() {
  Sprite s;
  s.width = 64;
  s.height = 32;
  Frame f;
  f.rect = Rectangle(0, 0, 64, 32);
  s.frames.push(f);
  s.bounding_boxes.push(BoundingSquare(Vector2(8, 8), 48, 16));
  return s;
}

bool near(f32 a, f32 b) { return fabsf(a - b) < 1e-2f; }
}  // namespace

TEST(ui_labels_follow_the_original_construction) {
  UiEnv env;
  ScreenNavigator nav(env.src, ScreenNavigator::ScreenFactory::from(make_screen));
  TestScreen screen(&nav);
  UITextFontLabel text(&screen);
  CHECK(text.size().width == 0 && text.size().height == 0);  // autosized by the base constructor's calls
  UISpriteFontLabel sprite_label(&screen);
  CHECK(sprite_label.size().width == 1000);  // no font: the UIControl default stays
  text.set_text("one|two|");
  CHECK(text.line_count() == 3 && text.text_lines()[1] == "two" && text.text_lines()[2].empty());
  CHECK(!text.accept_controller_input() && text.autosize());
}

TEST(ui_image_autosize_hot_spot_and_double_last_frame) {
  UiEnv env;
  ScreenNavigator nav(env.src, ScreenNavigator::ScreenFactory::from(make_screen));
  TestScreen screen(&nav);
  Sprite sp = make_sprite();
  UIImage img(&screen, &sp);
  CHECK(near(img.size().width, 500) && near(img.size().height, 444.44f));
  img.use_hot_spot = true;
  img.set_size_mode(ImageSizeMode::Autosize);
  CHECK(near(img.size().width, 375) && near(img.size().height, 222.22f));

  UIImage by_name(&screen, StrView(), StrView("static"));  // Initialize runs twice
  LastFrames lf;
  by_name.on_last_frame.add(Delegate<void()>::bind<LastFrames, &LastFrames::hit>(&lf));
  by_name.animation()->on_last_frame();
  CHECK(lf.n == 2);  // the image's handler was subscribed twice
}

TEST(ui_button_press_and_enabled_sprites) {
  UiEnv env;
  ScreenNavigator nav(env.src, ScreenNavigator::ScreenFactory::from(make_screen));
  TestScreen screen(&nav);
  Sprite on = make_sprite(), off = make_sprite();
  Ref<UIButton> b = make_ref<UIButton>(&screen);
  b->set_sprite(&on);
  b->set_disabled_sprite(&off);
  CHECK(b->image->sprite() == &on);
  CHECK(near(b->size().width, 375));  // Autosize copies the hot-spot sized image
  Counter pressed;
  b->on_press.add(UIControl::UIEvent::Handler::bind<Counter, &Counter::hit>(&pressed));
  b->on_accept(b.get());
  b->on_controller_action(b.get());
  CHECK(pressed.n == 2);
  b->set_enabled(false);
  CHECK(b->image->sprite() == &off);
  b->set_enabled(true);
  CHECK(b->image->sprite() == &on);
}

TEST(ui_menu_places_items_vertically) {
  UiEnv env;
  ScreenNavigator nav(env.src, ScreenNavigator::ScreenFactory::from(make_screen));
  TestScreen screen(&nav);
  Sprite sp = make_sprite();
  Ref<UIMenu> menu = make_ref<UIMenu>(&screen);
  menu->item_spacing = 100;
  Ref<UIMenuItem> items[3];
  for (int i = 0; i < 3; ++i) {
    items[i] = make_ref<UIMenuItem>(&screen, StrView(), (const TextFont*)nullptr);
    items[i]->set_image(&sp);
    menu->items.add(items[i]);
  }
  CHECK(items[0]->parent() == menu.get() && menu->controls().count() == 3);
  CHECK(near(items[2]->position().y, 2 * (444.44f + 100)));
  CHECK(near(menu->size().width, 500) && near(menu->size().height, 1533.33f));
  menu->show_disabled_items = false;
  items[1]->set_enabled(false);
  CHECK(near(items[2]->position().y, 544.44f));
  menu->items.remove(items[0].get());
  CHECK(items[0]->parent() == nullptr && menu->controls().count() == 2);
  items[2]->on_focus(items[2].get());
  CHECK(menu->selected_item() == items[2].get());
}

TEST(ui_slider_clamps_and_places_the_knob) {
  UiEnv env;
  ScreenNavigator nav(env.src, ScreenNavigator::ScreenFactory::from(make_screen));
  TestScreen screen(&nav);
  Ref<UISlider> sl = make_ref<UISlider>(&screen, StrView(), StrView());
  Counter changed;
  sl->on_value_changed.add(UIControl::UIEvent::Handler::bind<Counter, &Counter::hit>(&changed));
  sl->set_slider_length(1000);
  sl->set_value(150);
  CHECK(sl->value() == 100 && changed.n == 1);
  sl->set_value(25);
  CHECK(sl->controls()[0]->position() == Vector2(250, 0));
  sl->set_value(25);
  CHECK(changed.n == 2);  // unchanged values raise nothing
}

TEST(ui_scrollable_panel_scroll_bounds_and_slider) {
  UiEnv env;
  ScreenNavigator nav(env.src, ScreenNavigator::ScreenFactory::from(make_screen));
  TestScreen screen(&nav);
  Ref<UIPanel> host = make_ref<UIPanel>(&screen);
  host->set_size(Size(5000, 5000));
  Ref<UIScrollablePanel> p = make_ref<UIScrollablePanel>(&screen, UIScrollablePanel::PanelOrientation::Vertical);
  p->set_size(Size(5000, 8000));
  host->controls().add(p);
  CHECK(p->at_beginning() && !p->at_end());
  Ref<UISlider> sl = make_ref<UISlider>(&screen, StrView(), StrView());
  p->connect_slider(sl);
  CHECK(sl->max_value == 3000);
  sl->set_value(3000);
  CHECK(p->position().y == -3000 && p->at_end());
  p->set_scroll(1000);
  CHECK(sl->value() == 1000);
}

TEST(ui_text_input_types_and_deletes) {
  UiEnv env;
  ScreenNavigator nav(env.src, ScreenNavigator::ScreenFactory::from(make_screen));
  TestScreen screen(&nav);
  screen.initialize(&nav);
  UITextFontLabelInput in(&screen, nullptr);
  auto press = [&](u8 code, bool shift) {
    env.src.key(xna_keys::LeftShift, shift);
    env.src.key(code, true);
    BrainGameTime t = tick();
    InputBase::update_devices(t);
    in.update(t);
    env.src.key(code, false);
    env.src.key(xna_keys::LeftShift, false);
    t = tick();
    InputBase::update_devices(t);
    in.update(t);
  };
  press('H', true);
  press('I', false);
  press('7', false);
  press(xna_keys::Space, false);
  CHECK(in.text() == "Hi7 ");
  press(xna_keys::Back, false);
  CHECK(in.text() == "Hi7" && in.has_text());
}
