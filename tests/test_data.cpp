#include "core/file.h"
#include "data/json.h"
#include "data/record_io.h"
#include "data/xml.h"
#include "test.h"

using namespace brain;

// --- JSON ----------------------------------------------------------------------------------------

TEST(json_round_trip) {
  const char* src =
      "{\"a\": 1, \"b\": [1, 2.5, -3e2], \"c\": {\"s\": \"x\\n\\u00e9\\ud83d\\ude00\"}, \"d\": null, \"e\": true}";
  JsonValue v;
  JsonParseResult r = json_parse(src, v);
  CHECK(r.ok);
  CHECK(v.find("a")->is_int() && v.find("a")->as_int() == 1);
  CHECK((*v.find("b"))[1].as_number() == 2.5);
  CHECK((*v.find("b"))[2].as_number() == -300.0);
  CHECK(v.find("c")->find("s")->as_string() == "x\n\xC3\xA9\xF0\x9F\x98\x80");
  String out;
  json_write(v, out);
  JsonValue v2;
  CHECK(json_parse(out, v2).ok);
  String out2;
  json_write(v2, out2);
  CHECK(out == out2.view());
  CHECK(v2.members()[0].key == "a");  // key order kept
}

TEST(json_rejects_invalid) {
  JsonValue v;
  CHECK(!json_parse("{\"a\": 1,}", v).ok);
  CHECK(!json_parse("[01]", v).ok);
  CHECK(!json_parse("{\"a\": 1, \"a\": 2}", v).ok);
  CHECK(!json_parse("'x'", v).ok);
  JsonParseResult r = json_parse("{\n  \"a\": tru\n}", v);
  CHECK(!r.ok && r.error.view().starts_with("line 2"));
}

TEST(json_number_formatting) {
  String out;
  json_write(JsonValue::make_number(0.87), out);
  CHECK(out == "0.87\n");
  out.clear();
  json_write(JsonValue::make_number(2.0), out);
  CHECK(out == "2\n");
}

// --- XML -----------------------------------------------------------------------------------------

TEST(xml_elements_attributes_entities) {
  const char* src =
      "<?xml version=\"1.0\"?>\n<!-- c -->\n<Root a=\"1 &amp; 2\" b='&lt;x&gt;&#65;&#x42;'>\n"
      "  text is ignored <Child id=\"c1\"/>\n  <![CDATA[ <ignored/> ]]>\n  <Child id=\"c2\"></Child>\n</Root>\n";
  XmlElement root;
  XmlResult r = xml_parse(src, root);
  CHECK(r.ok);
  CHECK(root.name == "Root");
  CHECK(root.attributes[0].value == "1 & 2");
  CHECK(root.attributes[1].value == "<x>AB");
  CHECK(root.children.size() == 2);
  CHECK(root.children[1].attributes[0].value == "c2");
  XmlElement bad;
  CHECK(!xml_parse("<a><b></a>", bad).ok);
}

// --- Record conversions (C# DataFileRecord semantics) --------------------------------------------

static Record one_field(const char* value) {
  Record r("R");
  r.add("f", FieldValue::str(value));
  return r;
}

TEST(record_float_accepts_comma_and_dot) {
  CHECK(one_field("1,2").get_float("f") == 1.2f);
  CHECK(one_field("1.2").get_float("f") == 1.2f);
  CHECK(one_field("-0,5").get_double("f") == -0.5);
  bool ok = true;
  one_field("abc").get_float("f", 0, &ok);
  CHECK(!ok);
}

TEST(record_int_and_bool) {
  CHECK(one_field(" 42 ").get_int("f") == 42);
  bool ok = true;
  one_field("4.5").get_int("f", 0, &ok);  // Convert.ToInt32("4.5") throws
  CHECK(!ok);
  Record r("R");
  r.add("d", FieldValue::float64(2.5));
  r.add("e", FieldValue::float64(3.5));
  CHECK(r.get_int("d") == 2 && r.get_int("e") == 4);  // banker's rounding
  CHECK(one_field("True").get_bool("f") && one_field(" true ").get_bool("f"));
  CHECK(!one_field("yes").get_bool("f"));  // bool.TryParse fails -> false
  CHECK(one_field("x").get_int("missing", 7) == 7);
}

TEST(record_timespan) {
  CHECK(one_field("00:02:00").get_time_ms("f") == 120000);
  CHECK(one_field("00:00:30.5").get_time_ms("f") == 30500);
  CHECK(one_field("1.02:03:04").get_time_ms("f") == ((((24 + 2) * 60 + 3) * 60) + 4) * 1000LL);
  CHECK(one_field("2").get_time_ms("f") == 2LL * 86400 * 1000);
  CHECK(legacy::format_timespan(30 * 10000000LL) == "00:00:30");
  bool ok = true;
  one_field("00:61:00").get_time_ms("f", 0, &ok);
  CHECK(!ok);
}

TEST(record_color_vector_flags) {
  CHECK(one_field("{R:1 G:2 B:3 A:180}").get_color("f") == Color(1, 2, 3, 180));
  CHECK(one_field("#010203B4").get_color("f") == Color(1, 2, 3, 180));
  Vector2 v = one_field("0.87, 0.75").get_vector2("f");
  CHECK(v.x == 0.87f && v.y == 0.75f);
  CHECK(one_field("1|2|8").get_flags("f") == 11);
  Record r("R");
  r.add("c", FieldValue::rgba(Color(1, 2, 3, 4)));
  CHECK(r.get_string("c") == "{R:1 G:2 B:3 A:4}");
  r.add("b", FieldValue::boolean(true));
  CHECK(r.get_string("b") == "True");
}

// --- Record serialization ------------------------------------------------------------------------

static bool same_tree(const Record& a, const Record& b) {
  if (a.name != b.name.view() || a.fields.size() != b.fields.size() || a.children.size() != b.children.size())
    return false;
  for (u32 i = 0; i < a.fields.size(); ++i)
    if (a.fields[i].name != b.fields[i].name.view() ||
        legacy::to_string(a.fields[i].value) != legacy::to_string(b.fields[i].value).view())
      return false;
  for (u32 i = 0; i < a.children.size(); ++i)
    if (!same_tree(a.children[i], b.children[i])) return false;
  return true;
}

static Record sample_tree() {
  Record root("Stage");
  root.add("id", FieldValue::str("ThemeA_01"));
  root.add("snails", FieldValue::int32(3));
  root.add("speed", FieldValue::float64(1.2));
  root.add("on", FieldValue::boolean(true));
  root.add("lightColor", FieldValue::rgba(Color(0, 0, 0, 255)));
  root.add("targetTime", FieldValue::time_ticks(120000 * TICKS_PER_MS));
  root.add("scale", FieldValue::vector2(Vector2(0.5f, 2.0f)));
  Record& c = root.add_child("Objects");
  c.add_child("Object").add("uid", FieldValue::str("StageExit_01"));
  return root;
}

TEST(record_json_round_trip) {
  Record root = sample_tree();
  JsonValue j;
  String err;
  CHECK(record_to_json(root, j, &err));
  CHECK(j.find("targetTimeMs") && j.find("targetTimeMs")->as_int() == 120000);
  CHECK(j.find("lightColor")->as_string() == "#000000FF");
  String text;
  json_write(j, text);
  JsonValue j2;
  CHECK(json_parse(text, j2).ok);
  Record back;
  CHECK(record_from_json(j2, back, &err));
  CHECK(same_tree(root, back));
  CHECK(back.field("targetTime")->value.type == FieldType::TimeSpan);
  CHECK(back.field("lightColor")->value.type == FieldType::Color);
}

TEST(record_json_rejects_ambiguous_names) {
  Record r("R");
  r.add("delayMs", FieldValue::int32(5));
  JsonValue j;
  CHECK(!record_to_json(r, j));
  Record s("R");
  s.add("text", FieldValue::str("#00112233"));
  CHECK(!record_to_json(s, j));
}

TEST(record_bdf_round_trip) {
  Record root = sample_tree();
  root.fields.pop();  // Vector2: the legacy writer stores no payload (and the reader reads none)
  root.fields.pop();  // TimeSpan: same
  Array<u8> bytes;
  record_save_bdf(root, bytes);
  Record back;
  String err;
  CHECK(record_load_bdf(bytes.data(), bytes.size(), back, &err));
  CHECK(same_tree(root, back));
}

TEST(record_bdf_legacy_player_profile) {
  Array<u8> bytes;
  if (!file_read(SNAILS_SOURCE_DIR "/tests/data/legacy/PlayerProfile.bdf", bytes)) {
    printf("  (skipped: tests/data/legacy/PlayerProfile.bdf not present)\n");
    return;
  }
  Record profile;
  String err;
  CHECK(record_load_bdf(bytes.data(), bytes.size(), profile, &err));
  CHECK(!profile.name.empty());
  // Re-encoding must give the original bytes exactly.
  Array<u8> again;
  record_save_bdf(profile, again);
  CHECK(again.size() == bytes.size() && memcmp(again.data(), bytes.data(), bytes.size()) == 0);
}

TEST(record_select_record_ignores_leading_segments) {
  // DataFileRecordList.SelectRecord only matches the last segment, at the path's depth.
  Record root;
  root.name = "GameSettings";
  Record& engine = root.add_child("Engine");
  engine.add_child("UseMouse").add("value", FieldValue::str("true"));
  root.add_child("Game").add_child("ShowCursor").add("value", FieldValue::str("true"));
  root.children[1].add_child("UseMouse").add("value", FieldValue::str("false"));
  root.add_child("Debug").add_child("ShowTheInstructionBar").add("value", FieldValue::str("false"));
  const Record* r = root.select_record("Game\\ShowTheInstructionBar");
  CHECK(r && r->name == "ShowTheInstructionBar");       // found under Debug
  r = root.select_record("Game\\UseMouse");
  CHECK(r && r->get_string("value") == "true");        // the first section in file order wins
  CHECK(root.select_record("Game") != nullptr && root.select_record("Missing\\X") == nullptr);
  CHECK(root.select_first("Game\\ShowTheInstructionBar") == nullptr);  // SelectRecords checks every segment
}
