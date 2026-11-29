#include <math.h>

#include "collision/collision.h"
#include "core/random.h"
#include "test.h"

using namespace brain;

TEST(dotnet_random_matches_framework) {
  // First values of new System.Random(seed).Next() in the .NET Framework and Mono.
  DotNetRandom r0(0), r1(1);
  CHECK(r0.next() == 1559595546 && r0.next() == 1755192844 && r0.next() == 1649316166);
  CHECK(r1.next() == 534011718 && r1.next() == 237820880 && r1.next() == 1002897798);
  DotNetRandom a(42), b(42);
  for (int i = 0; i < 100; ++i) CHECK(a.next(10) == b.next(10));
  DotNetRandom c(7);
  for (int i = 0; i < 1000; ++i) {
    i32 v = c.next(3, 9);
    CHECK(v >= 3 && v < 9);
  }
}

TEST(record_select_paths) {
  Record s("Sprite");
  Record& frames = s.add_child("Frames");
  frames.add_child("Frame").add("Left", FieldValue::int32(1));
  frames.add_child("Other");
  frames.add_child("Frame").add("Left", FieldValue::int32(2));
  s.add_child("Frames").add_child("Frame").add("Left", FieldValue::int32(3));
  Array<const Record*> out;
  s.select("Frames\\Frame", out);
  CHECK(out.size() == 3 && out[2]->get_int("Left") == 3);
  s.select("Frames/Frame", out);
  CHECK(out.size() == 3);
  CHECK(s.select_first("Missing\\Frame") == nullptr);
  CHECK(s.select_first("Frames")->children.size() == 3);
}

TEST(collision_bounding_square) {
  BoundingSquare a(Vector2(0, 0), 10, 10), b(Vector2(10, 5), 4, 4), c(Vector2(2, 2), 3, 3);
  CHECK(a.intersects(b));  // touching counts, like XNA BoundingBox
  CHECK(a.contains(c) && !c.contains(a));
  CHECK(a.contains(Vector2(10, 10)) && !a.contains(Vector2(10.01f, 0)));
  CHECK(a.center() == Vector2(5, 5));
  OOBoundingBox rotated = a.transform(90.0f, Vector2(100, 0));
  CHECK(fabsf(rotated.p1.x - 100) < 1e-4f && fabsf(rotated.p1.y - 10) < 1e-4f);  // (10,0) -> (0,10) -> +100
  Vector2 hit;
  CHECK(a.intersects_line(Vector2(-5, 5), Vector2(15, 5), hit) && hit == Vector2(0, 5));
  CHECK(!a.intersects_line(Vector2(-5, -5), Vector2(-1, -1), hit));
}

TEST(collision_circle_and_oobb) {
  BoundingCircle circ(Vector2(0, 0), 5);
  CHECK(circ.contains(Vector2(3, 4)) && !circ.contains(Vector2(4, 4)));
  CHECK(circ.collides(BoundingSquare(Vector2(4, -1), 2, 2)) && !circ.collides(BoundingSquare(Vector2(4, 4), 2, 2)));
  Vector2 hit;
  CHECK(circ.intersects_line(Vector2(-10, 0), Vector2(10, 0), hit) && fabsf(hit.x + 5) < 1e-4f);
  OOBoundingBox box(Vector2(0, 0), Vector2(4, 2));
  CHECK(box.center() == Vector2(2, 1));
  // Quirk kept from the original: with a rotation the translation is applied twice.
  OOBoundingBox q = box;
  q.transform_in_place(90.0f, Vector2(10, 0));
  CHECK(fabsf(q.p0.x - 20) < 1e-4f);
  OOBoundingBox t = box;
  t.transform_in_place(0.0f, Vector2(10, 0));
  CHECK(t.p0 == Vector2(10, 0));
  CHECK(box.to_bounding_square().width() == 4 && box.to_rect() == Rectangle(0, 0, 4, 2));
}

#include "content/library.h"
#include "core/file.h"
#include "gfx/soft_device.h"
#include "resources/resource_manager.h"

// Loads every sprite set and text font of the built packs (skipped without `make packs`).
TEST(resources_load_all_content) {
  ContentLibrary lib;
  if (!lib.load_all(SNAILS_CONTENT_DIR)) {
    printf("  (skipped: no packs in %s)\n", SNAILS_CONTENT_DIR);
    return;
  }
  SoftDevice dev(8, 8);
  ResourceManager rm(dev, lib);
  Array<String> files;
  CHECK(dir_list_files(SNAILS_SOURCE_DIR "/assets/src", files));
  u32 sets = 0, sprites = 0, fonts = 0, missing_images = 0;
  for (const String& f : files) {
    StrView v = f;
    if (v.ends_with(".ss.json")) {
      String path(v.sub(0, v.len - 8));
      SpriteSet* s = rm.sprite_set(path, CACHE_TEMPORARY);
      CHECK(s != nullptr);
      if (!s) continue;
      ++sets;
      sprites += s->count();
      if (!s->texture) ++missing_images;  // two legacy sets point at images that never existed
    } else if (v.ends_with(".fnt.json")) {
      String path(v.sub(0, v.len - 9));
      TextFont* t = rm.text_font(path, CACHE_TEMPORARY);
      CHECK(t && t->measure("0123456789 Snails") > 0);  // counter fonts are digits only; tools-menu-font has LineHeight 0
      ++fonts;
    }
  }
  printf("  %u sprite sets (%u sprites), %u text fonts\n", sets, sprites, fonts);
  CHECK(sets == 80 && fonts == 12 && missing_images == 2);  // images/debug, images/tools (see verify)
  const Sprite* walk = rm.sprite("spriteset/anim-snails/SnailWalk", CACHE_STATIC);
  CHECK(walk && walk->frame_count() > 1 && walk->offset == Vector2(25, 50) && walk->texture != 0);
  CHECK(rm.sprite("spriteset/anim-snails/NoSuchSprite") == nullptr);
  rm.unload(CACHE_TEMPORARY);
  CHECK(rm.sprite_set("spriteset/acid", CACHE_TEMPORARY) != nullptr);  // reloads after unload
}

#include "graphics/object2d.h"
#include "graphics/sprite_animation.h"

static BrainGameTime step(f64 ms) {
  BrainGameTime t;
  t.update(TimeSpan::from_ms(ms), TimeSpan::from_ms(ms));
  return t;
}

TEST(game_time_milliseconds_component) {
  BrainGameTime t = step(16.6667);
  CHECK(t.elapsed_game().milliseconds() == 16);
  CHECK(fabs(t.elapsed_game().total_ms() - 16.6667) < 1e-9);
  t.set_multiplier(4);
  CHECK(t.elapsed_game().milliseconds() == 66);
  BrainGameTime big = step(1500);
  CHECK(big.elapsed_game().milliseconds() == 500);  // the component, not the total
}

TEST(effects_blender_sums_and_removes) {
  TransformBlender b;
  b.add(make_ref<LinearMoveEffect>(10.0f, 0.0f), 1);    // +x
  b.add(make_ref<RotationEffect>(20.0f), 2);
  b.update(step(16.6667));
  // LinearMove: speed * Milliseconds(16) / 10 = 16 px; Rotation: 20 * 16 / 100 = 3.2 degrees.
  CHECK(fabsf(b.position_v2().x - 16.0f) < 1e-4f && fabsf(b.rotation - 3.2f) < 1e-4f);
  b.delete_effects(EffectType::Rotation);
  b.update(step(10));
  CHECK(b.count() == 1 && b.rotation == 0);
  CHECK(b.find_effect(2) == nullptr && b.contains(1));
}

struct EndCounter {
  int n = 0;
  void on_end(void*) { ++n; }
};

TEST(color_effect_ends_and_fires_once) {
  EndCounter counter;
  Ref<ColorEffect> fx = make_ref<ColorEffect>(Color(0, 0, 0, 0), Color::white(), 0.1f, false);
  fx->on_end = Delegate<void(void*)>::bind<EndCounter, &EndCounter::on_end>(&counter);
  TransformBlender b;
  b.add(fx);
  for (int i = 0; i < 20; ++i) b.update(step(20));  // 0.1 * 20 / 10 = 0.2 per update -> 5 updates
  CHECK(counter.n == 1 && fx->ended() && b.count() == 0);  // auto-deleted on end
  CHECK(fx->color() == Color::white());
}

TEST(scale_effect_keeps_min_x_quirk) {
  // Scaling y down below min x clamps to min x (the original compares y with _minX).
  Ref<ScaleEffect> fx = make_ref<ScaleEffect>(Vector2(2, 1), 1000.0f, Vector2(3, 0.5f), false);
  fx->update(step(100));
  CHECK(fx->scale.y == 2.0f);  // clamped to min x (2), not min y (0.5)
}

struct CountingObject : Object2D {
  int first = 0, middle = 0, last = 0;
  void on_first_frame() override { ++first; }
  void on_middle_frames() override { ++middle; }
  void on_last_frame() override { ++last; }
};

TEST(object2d_frame_catch_up_fires_callbacks) {
  Sprite s;
  s.fps = 10;  // 100 ms per frame
  for (int i = 0; i < 4; ++i) {
    Frame f;
    f.rect = Rectangle(i * 10, 0, 10, 10);
    s.frames.push(f);
  }
  s.bounding_boxes.push(BoundingSquare(Vector2(), 10, 10));
  CountingObject o;
  o.set_sprite(&s);
  o.update(step(350));  // 3 frames in one update
  CHECK(o.current_frame == 3 && o.middle == 3 && o.first == 1 && o.last == 0);
  o.update(step(100));  // wraps: last frame callback, back to 0
  CHECK(o.current_frame == 0 && o.last == 1);
  o.set_rotation(-90);
  CHECK(o.rotation() == 270);
}

TEST(sprite_animation_queue_sequence) {
  Sprite s;
  s.fps = 10;
  for (int i = 0; i < 2; ++i) {
    Frame f;
    f.rect = Rectangle(i * 10, 0, 10, 10);
    s.frames.push(f);
  }
  Ref<SpriteAnimation> a = make_ref<SpriteAnimation>(&s), b = make_ref<SpriteAnimation>(&s);
  SpriteAnimationQueue q(false, false);
  q.add_item(a, Vector2(), false, true);
  q.add_item(b, Vector2(), false, true);
  q.reset();
  q.activate();
  int guard = 0;
  while (q.active() && guard++ < 100) q.update(step(60));
  CHECK(!q.active() && guard < 100);
  CHECK(a->current_frame == 0 && b->current_frame == 0);
}

#include "game_services.h"
#include "graphics/camera.h"

TEST(camera2d_transform) {
  Camera2D cam;
  cam.initialize();  // origin at (640, 360)
  cam.position = Vector2(100.7f, 50.2f);
  cam.update_transform();
  // The camera position maps to the screen centre (positions truncated to whole pixels).
  Vector2 p = cam.transform.transform(Vector2(100, 50));
  CHECK(p == Vector2(640, 360));
  cam.zoom(2);
  cam.update_transform();
  CHECK(cam.transform.transform(Vector2(110, 50)) == Vector2(660, 360));
  cam.effects_blender.add(make_ref<ShakeEffect>(100, 10));
  services().rand.reseed(5);
  cam.update(step(16));
  CHECK(cam.position == Vector2(100.7f, 50.2f));  // shake moves the virtual offset, never the position
}

TEST(render_mask_limits_drawing) {
  SoftDevice dev(8, 8);
  u8 shape[4 * 4];  // 2x2 sprite: left column opaque, right column transparent
  const u8 px_on[4] = {255, 255, 255, 255}, px_off[4] = {0, 0, 0, 0};
  for (int i = 0; i < 4; ++i) memcpy(&shape[i * 4], (i % 2 == 0) ? px_on : px_off, 4);
  Sprite s;
  s.texture = dev.create_texture(2, 2, shape);
  Frame f;
  f.rect = Rectangle(0, 0, 2, 2);
  s.frames.push(f);
  Matrix proj = Matrix::orthographic_off_center(0, 8, 8, 0, -1, 1);
  RenderMask* mask = RenderMask::create_from_sprite(&s, proj);
  mask->position = Vector2(2, 2);
  dev.clear(Color(0, 0, 0, 255), true, true, 0);
  mask->render(dev);
  const u8 green[4] = {0, 255, 0, 255};
  TextureId g = dev.create_texture(1, 1, green);
  SpriteBatch sb(dev);
  SpriteBatchState st;
  st.transform = proj;
  st.stencil = mask->state_mode();
  st.stencil_ref = mask->state_ref();
  sb.begin(st);
  sb.draw(g, Rectangle(0, 0, 8, 8), nullptr, Color::white());
  sb.end();
  Array<u8> out;
  u32 w, h;
  dev.read_pixels(out, w, h);
  u32 lit = 0;
  for (u32 i = 0; i < 64; ++i) lit += out[i * 4 + 1] == 255;
  // The shape lands at (1.5, 1.5)-(3.5, 3.5) after the extra half pixel: pixels 1-2 on each axis. The
  // second column samples halfway between the opaque and the transparent texel (alpha 0.5), which passes
  // the alpha test, as it did in the original. Nothing outside the shape is drawn.
  CHECK(lit == 4);
  CHECK(out[(1 * 8 + 1) * 4 + 1] == 255 && out[(3 * 8 + 3) * 4 + 1] == 0 && out[(0 * 8 + 0) * 4 + 1] == 0);
  delete mask;
}

#include "space/quadtree.h"

struct Box : QuadtreeContainable {
  BoundingSquare bb;
  int hits = 0;
  explicit Box(Vector2 p) : bb(p, 10, 10) {}
  bool should_test_collisions() const override { return true; }
  bool collides(const QuadtreeContainable& o) const override { return bb.intersects(((const Box&)o).bb); }
  bool collides(const BoundingSquare& b) const override { return bb.intersects(b); }
  bool collides(Vector2, Vector2) const override { return false; }
  bool is_contained(const QuadtreeNode& n) const override { return n.bounding_box.contains(bb); }
  void on_collide(QuadtreeContainable&, i32) override { ++hits; }
  bool contains(Vector2 p) const override { return bb.contains(p); }
};

TEST(quadtree_insert_split_query_move) {
  Quadtree qt(BoundingSquare(Vector2(0, 0), 1000, 1000), 2, 50, 50, 2);
  Array<Box*> boxes;
  for (int i = 0; i < 40; ++i) {
    Box* b = new Box(Vector2((f32)(i * 23 % 900), (f32)(i * 57 % 900)));
    boxes.push(b);
    qt.add_object(b, i % 2);
  }
  CHECK(qt.check_integrity());
  for (Box* b : boxes) CHECK(qt.find(b));
  // A query returns exactly the brute-force answer for its list.
  BoundingSquare probe(Vector2(100, 100), 300, 300);
  Array<QuadtreeContainable*> found;
  qt.colliding_objects(probe, 0, found);
  u32 expected = 0;
  for (int i = 0; i < 40; i += 2) expected += boxes[(u32)i]->bb.intersects(probe);
  CHECK(found.size() == expected);
  // Moving an object keeps the tree consistent.
  boxes[0]->bb = BoundingSquare(Vector2(950, 950), 10, 10);
  qt.object_moved(boxes[0]);
  CHECK(qt.check_integrity() && qt.find(boxes[0]));
  // Overlapping pair in the same list collides.
  Box* a = new Box(Vector2(500, 20)), *c = new Box(Vector2(505, 25));
  qt.add_object(a, 1);
  qt.add_object(c, 1);
  qt.do_collisions(a, 1);
  CHECK(a->hits >= 1);
  qt.remove_object(a);
  CHECK(!qt.find(a) && a->quadtree == nullptr);
  for (Box* b : boxes) delete b;
  delete a;
  delete c;
}

#include "localization/language_manager.h"

TEST(localization_strings_and_input_variants) {
  ContentLibrary lib;
  if (!lib.load_all(SNAILS_CONTENT_DIR)) {
    printf("  (skipped: no packs in %s)\n", SNAILS_CONTENT_DIR);
    return;
  }
  SoftDevice dev(8, 8);
  ResourceManager rm(dev, lib);
  Services& sv = services();
  ResourceManager* saved = sv.resources;
  sv.resources = &rm;
  sv.current_language = LanguageCode::en;
  sv.settings.use_mouse = true;
  sv.settings.use_touch = sv.settings.use_gamepad = false;
  language_manager::language_changed();
  CHECK(language_manager::get_string("BTN_BACK") == "Back");
  CHECK(language_manager::get_string("NO_SUCH_ID") == "NO_SUCH_ID");
  CHECK(language_manager::get_string("LBL_PRESS_ANY_BUTTON") == "Press mouse button to start");
  Array<String> lines;
  language_manager::get_multi_string("BTN_MAIN_MENU", lines);
  CHECK(lines.size() == 2 && lines[0] == "Main" && lines[1] == "Menu");
  sv.settings.use_gamepad = true;  // gamepad wins over mouse, as in the original
  CHECK(language_manager::get_string("LBL_PRESS_ANY_BUTTON") == "Press start");
  CHECK(language_manager::get_string("MSG_CLOSE_TUTORIAL") == "MSG_CLOSE_TUTORIAL");  // empty variant -> the id
  sv.current_language = LanguageCode::pt;
  language_manager::language_changed();
  CHECK(language_manager::get_string("BTN_BACK") != "Back");
  CHECK(language_manager::default_system_language("PT") == LanguageCode::pt &&
        language_manager::default_system_language("ja") == LanguageCode::en);
  sv.settings.use_gamepad = false;
  sv.current_language = LanguageCode::en;
  language_manager::language_changed();
  sv.resources = saved;
}

#include "input/input.h"

struct FakeInput : InputSource {
  RawMouse m;
  RawKeyboard k;
  RawGamePad g;
  RawTouch t;
  RawMouse mouse() override { return m; }
  RawKeyboard keyboard() override { return k; }
  RawGamePad gamepad(i32 i) override { return i == 0 ? g : RawGamePad(); }
  RawTouch touch() override { return t; }
  void set_mouse_position(i32 x, i32 y) override { m.x = (f32)x; m.y = (f32)y; }
  void set_vibration(i32, f32, f32) override {}
  bool app_active() override { return true; }
  void key(u8 c, bool down) {
    if (down) k.down[c >> 3] |= (u8)(1 << (c & 7));
    else k.down[c >> 3] &= (u8)~(1 << (c & 7));
  }
};

static void frame(InputBase& in, f64 ms = 16) {
  BrainGameTime t = step(ms);
  InputBase::update_devices(t);
  in.update(t);
}

TEST(input_mouse_keyboard_actions) {
  InputBase::destroy_devices();
  FakeInput src;
  InputBase in(src);
  InputBase::Config c;
  in.initialize(c);
  src.m.left = true;
  frame(in);
  CHECK(in.has(InputBase::AcceptDown) && in.has(InputBase::Start) && !in.has(InputBase::Accept));
  src.m.left = false;
  frame(in);
  CHECK(in.has(InputBase::Accept) && in.has(InputBase::AcceptUp));  // a click is the release
  src.m.x = 100.7f;
  frame(in);
  CHECK(in.has(InputBase::CursorMotion) && in.motion_position == Vector2(100, 0));
  src.key(xna_keys::Escape, true);
  frame(in);
  CHECK(in.has(InputBase::Cancel) && in.has(InputBase::Back));
  frame(in);  // still held: pressed only fires once
  CHECK(!in.has(InputBase::Cancel));
  src.key(xna_keys::Escape, false);
  frame(in, 100);
  frame(in, 100);
  CHECK(in.none() && in.time_idle_ms() >= 199.0);
}

TEST(input_click_between_samples_is_not_lost) {
  // A press and its release both arrive between two samples (trackpad tap-to-click): the platform
  // counts the press, and the click must still register.
  InputBase::destroy_devices();
  FakeInput src;
  InputBase in(src);
  InputBase::Config c;
  in.initialize(c);
  frame(in);
  src.m.left_presses++;  // down and up since the last sample: the level is up again
  frame(in);
  CHECK(in.has(InputBase::AcceptDown));
  frame(in);
  CHECK(in.has(InputBase::Accept) && in.has(InputBase::AcceptUp));
  frame(in);
  CHECK(!in.has(InputBase::AcceptDown) && !in.has(InputBase::Accept));  // reported once
}

TEST(input_tap_between_samples_is_not_lost) {
  FakeInput src;
  InputBase in(src);
  InputBase::Config c;
  c.use_mouse = c.use_keyboard = false;
  c.use_touch = true;
  InputBase::destroy_devices();
  in.initialize(c);
  frame(in);
  src.t.presses++;
  src.t.press_position = Vector2(300, 200);
  frame(in);
  CHECK(in.has(InputBase::AcceptDown));
  frame(in);
  CHECK(in.has(InputBase::Accept) && in.has(InputBase::AcceptUp));
}

TEST(input_gamepad_dead_zones_and_buttons) {
  RawGamePad raw;
  raw.connected = true;
  raw.left_x = 0.2f;   // inside the left dead zone (0.2395)
  raw.left_y = 1.0f;
  raw.right_trigger = 0.2f;
  GamePadState s = gamepad_state_from_raw(raw);
  CHECK(s.left_stick.x == 0 && fabsf(s.left_stick.y - 1.0f) < 1e-6f);
  CHECK(s.is_down(xna_buttons::RightTrigger) && s.is_down(xna_buttons::LeftThumbstickUp));
  FakeInput src;
  InputBase in(src);
  InputBase::Config c;
  c.use_mouse = c.use_keyboard = false;
  c.use_gamepad = true;
  InputBase::destroy_devices();
  in.initialize(c);
  src.g.connected = true;
  src.g.buttons = xna_buttons::A | xna_buttons::DPadLeft;
  frame(in);
  CHECK(in.has(InputBase::Accept) && in.has(InputBase::CursorLeft) && in.has(InputBase::CursorLeftClicked));
  src.g.buttons = 0;
  src.g.right_trigger = 1.0f;
  frame(in);
  CHECK(in.has(InputBase::CursorLeftReleased) && !in.has(InputBase::Next));
  src.g.right_trigger = 0;
  frame(in);
  CHECK(in.has(InputBase::Next));  // shoulder/trigger act on release
}

TEST(input_touch_gestures) {
  FakeInput src;
  InputBase in(src);
  InputBase::Config c;
  c.use_mouse = c.use_keyboard = false;
  c.use_touch = true;
  InputBase::destroy_devices();
  in.initialize(c);
  src.t.active = true;
  src.t.position = Vector2(200, 200);
  frame(in);
  CHECK(in.has(InputBase::AcceptDown));
  src.t.active = false;
  frame(in);
  CHECK(in.has(InputBase::Accept) && in.has(InputBase::AcceptUp));  // tap
  src.t.active = true;
  frame(in);
  src.t.active = false;
  frame(in);
  CHECK(in.has(InputBase::DoubleTap));
  src.t.active = true;  // drag to the right
  src.t.position = Vector2(100, 300);
  frame(in, 300);
  for (int i = 1; i <= 5; ++i) {
    src.t.position = Vector2(100.0f + i * 40.0f, 300);
    frame(in);
  }
  CHECK(in.has(InputBase::FreeDrag) && in.has(InputBase::HorizontalDrag));
  src.t.active = false;
  frame(in);
  CHECK(in.has(InputBase::DragComplete) && in.has(InputBase::Flick) && in.flick_delta.x > 0);
}

TEST(input_devices_are_shared) {
  InputBase::destroy_devices();
  FakeInput src;
  InputBase a(src), b(src);
  InputBase::Config c;
  a.initialize(c);
  b.initialize(c);
  CHECK(InputBase::current() == &b && a.mouse() == b.mouse());
  src.m.left = true;
  frame(a);
  src.m.left = false;
  BrainGameTime t = step(16);
  InputBase::update_devices(t);  // one device update per frame, read by both screens
  a.update(t);
  b.update(t);
  CHECK(a.has(InputBase::Accept) && b.has(InputBase::Accept));
  InputBase::destroy_devices();
}

TEST(input_recorder_dedupes_and_plays_back) {
  InputRecorder rec;
  rec.start_recording();
  for (int i = 0; i < 5; ++i) rec.update(step(10), i < 3 ? 1 : 2, Vector2());
  CHECK(rec.stream().count() == 2 && rec.stream()[1].ms == 40);
  rec.play_back();
  rec.update(step(15), 0, Vector2());
  CHECK(rec.current_item() && rec.current_item()->action == 2);
  rec.update(step(30), 0, Vector2());
  CHECK(!rec.is_active());
}

#include "audio/audio_managers.h"

static Sound beep(u32 frames) {
  Sound s;
  s.sample_rate = 1000;
  s.channels = 1;
  s.samples.resize(frames);
  for (u32 i = 0; i < frames; ++i) s.samples[i] = 10000;
  return s;
}

TEST(sample_manager_retrigger_limit_and_slots) {
  Mixer mixer(1000);
  SampleManager sm(mixer);
  Services& sv = services();
  sv.samples = &sm;
  sv.real_time_ms = 1000;
  Sound s = beep(100);
  Ref<Sample> a = make_ref<Sample>(&s), b = make_ref<Sample>(&s);
  a->play();
  CHECK(a->is_playing());
  b->play();
  CHECK(b->state() == Sample::State::Invalid);  // same sound within 20 ms: not played
  sv.real_time_ms += 25;
  b->play();
  CHECK(b->is_playing());
  a->stop();
  sm.update(step(16));
  CHECK(a->is_stopped());
  sm.stop_all();
  sv.samples = nullptr;
}

TEST(sample_3d_attenuation_and_pan) {
  Mixer mixer(1000);
  SampleManager sm(mixer);
  services().samples = &sm;
  services().real_time_ms += 100;
  Sound s = beep(1000);
  Object2D emitter;
  emitter.set_position(Vector2(1000, 0));  // 4 units to the right of a listener at the origin
  sm.set_audio_listener_position(Vector2());
  Ref<Sample> sample = make_ref<Sample>(&s, &emitter);
  sample->play();
  f32 out[2 * 4];
  mixer.mix(out, 4);
  // Gain 1/4, full right: left silent.
  CHECK(out[0] == 0.0f && fabsf(out[1] - 10000.0f / 32768.0f * 0.25f) < 1e-4f);
  sm.stop_all();
  services().samples = nullptr;
}

TEST(music_manager_fades_then_stops) {
  Mixer mixer(1000);
  MusicManager mm(mixer);
  Array<u8> song;  // not a valid stream: the manager logic is what is tested
  song.resize(16);
  int ended = 0;
  struct Counter {
    int* n;
    void hit() { ++*n; }
  } counter{&ended};
  mm.on_fade_out.add(Delegate<void()>::bind<Counter, &Counter::hit>(&counter));
  mm.play_music(&song);
  CHECK(mm.is_music_active());
  mm.fade_music(1.0f, 100);  // even a fade towards full volume stops the music at its end (original)
  for (int i = 0; i < 10; ++i) mm.update(step(20));
  CHECK(!mm.is_music_active() && ended == 1 && mm.current_song() == nullptr);
  mm.disable_music();
  mm.play_music(&song);
  // Disabled music starts in the Paused state, yet IsMusicPaused stays false (as in the original).
  CHECK(mm.is_music_active() && !mm.is_music_paused());
}

#include "settings.h"

TEST(settings_conditions_from_real_game_settings) {
  ContentLibrary lib;
  if (!lib.load_all(SNAILS_CONTENT_DIR)) {
    printf("  (skipped: no packs in %s)\n", SNAILS_CONTENT_DIR);
    return;
  }
  SoftDevice dev(8, 8);
  ResourceManager rm(dev, lib);
  const Record* root = rm.record("game-settings");
  CHECK(root != nullptr);
  if (!root) return;
  BrainSettings mac, psm, iphone;
  mac.load(*root, "MacOSX");
  psm.load(*root, "PSMobile");
  iphone.load(*root, "iPhone");
  CHECK(mac.native_screen_width == 1280 && mac.native_screen_height == 720);
  CHECK(mac.use_mouse && mac.use_keyboard && !mac.use_touch);
  CHECK(psm.screen_width == 960 && psm.screen_height == 544 && psm.use_touch && psm.use_gamepad);
  CHECK(iphone.screen_width == 960 && iphone.use_touch);
  CHECK(mac.presentation_mode == "HD");
  CHECK(!mac.startup_screen_group.empty() && !mac.navigator_content_folder.empty());
}

#include "player/achievements.h"

TEST(achievements_load_queue_and_callbacks) {
  ContentLibrary lib;
  if (!lib.load_all(SNAILS_CONTENT_DIR)) {
    printf("  (skipped: no packs in %s)\n", SNAILS_CONTENT_DIR);
    return;
  }
  SoftDevice dev(8, 8);
  ResourceManager rm(dev, lib);
  Services& sv = services();
  ResourceManager* saved = sv.resources;
  sv.resources = &rm;
  language_manager::language_changed();
  AchievementsManager am;
  CHECK(am.load(rm, "achievements"));
  CHECK(am.achievements().size() > 10);
  BrainAchievement* first = am.achievements()[0];
  CHECK(!first->description().empty() && first->trophy() != nullptr);
  struct Counter {
    i32 n = 0;
    i32 hit() { return ++n; }
  } counter;
  i32 ev = first->event_type;
  am.register_callback(ev, AchievementsManager::Callback::bind<Counter, &Counter::hit>(&counter));
  CHECK(am.verify(ev) == 1 && counter.n == 1);
  am.queue_achievement(ev);
  am.queue_achievement(ev);  // not queued twice (SnailsiOS fix)
  CHECK(am.verify(ev) == -1);  // queueing unregisters its callbacks
  am.update(step(100));
  CHECK(am.has_achievements_in_queue());
  BrainGameTime long_step;
  long_step.update(TimeSpan::from_ms(5001), TimeSpan::from_ms(5001));
  am.update(long_step);
  CHECK(!am.has_achievements_in_queue());
  language_manager::language_changed();
  sv.resources = saved;
}
