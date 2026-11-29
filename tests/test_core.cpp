#include "core/array.h"
#include "core/hash.h"
#include "core/math.h"
#include "core/str.h"
#include "test.h"

using namespace brain;

TEST(string_basics) {
  String s("abc");
  s.append("def");
  s.appendf("-%d", 42);
  CHECK_STR(s.c_str(), "abcdef-42");
  CHECK(s.view().starts_with("abc"));
  CHECK(s.view().ends_with("42"));
  CHECK(StrView("  x y \t").trim() == "x y");
  CHECK(StrView("True").equals_nocase("true"));
  String moved = move(s);
  CHECK(moved == "abcdef-42");
  CHECK(s.empty());
}

TEST(array_of_strings) {
  Array<String> a;
  for (int i = 0; i < 100; ++i) a.push(String::format("item%d", i));
  CHECK(a.size() == 100);
  CHECK(a[57] == "item57");
  Array<String> b = a;
  a.clear();
  CHECK(b[99] == "item99");
}

TEST(utf16_to_utf8) {
  const u8 le[] = {0xFF, 0xFE, 'A', 0, 0xE9, 0, 0x3D, 0xD8, 0x00, 0xDE};  // "Aé😀"
  String s = text_to_utf8(le, sizeof le);
  CHECK_STR(s.c_str(), "A\xC3\xA9\xF0\x9F\x98\x80");
  const u8 bom8[] = {0xEF, 0xBB, 0xBF, 'h', 'i'};
  CHECK(text_to_utf8(bom8, sizeof bom8) == "hi");
}

TEST(asset_id_normalizes_paths) {
  CHECK(asset_id("Stages\\ThemeA\\ThemeA_01") == asset_id("stages/themea/themea_01"));
  CHECK(asset_id("images/a") != asset_id("images/b"));
  CHECK(fnv1a32("", 0) == 2166136261u);
  CHECK(fnv1a32("a", 1) == 0xE40C292Cu);  // reference FNV-1a value
}

TEST(xna_math) {
  Vector2 v(3, 4);
  CHECK(v.length() == 5.0f);
  CHECK(Vector2::dot(v, Vector2(1, 0)) == 3.0f);
  Rectangle r(10, 10, 5, 5);
  CHECK(r.contains(10, 10) && !r.contains(15, 10));
  CHECK(r.intersects(Rectangle(14, 14, 2, 2)) && !r.intersects(Rectangle(15, 10, 2, 2)));
  Color c = Color(200, 100, 50, 255) * 0.5f;
  CHECK(c == Color(100, 50, 25, 127));
}

TEST(array_push_own_element_while_growing) {
  Array<String> a;
  a.push(String("first"));
  for (int i = 0; i < 1000; ++i) a.push(a[0]);  // reallocates while reading a[0]
  CHECK(a.size() == 1001 && a[1000] == "first");
}

TEST(cs_format_placeholders) {
  CHECK(cs_format("{0}/{1}", 3, 21) == "3/21");
  CHECK(cs_format("{0:00}:{1:00},{2:000}", 1, 5, 7) == "01:05,007");
  CHECK(cs_format("thumbs\\{0}_{1:00}.png", "ThemeA", 4) == "thumbs\\ThemeA_04.png");
  CHECK(cs_format("{{x}} {2}", 1) == "{x} {2}");  // a missing argument stays as text
}
