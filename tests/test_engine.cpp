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
