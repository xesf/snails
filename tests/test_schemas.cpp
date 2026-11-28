#include "data/record_io.h"
#include "data/schemas.h"
#include "test.h"

using namespace brain;

static Record sample_stage() {
  Record s("Stage");
  s.add("id", FieldValue::str("ThemeA_01"));
  s.add("targetTime", FieldValue::time_ticks(120000 * TICKS_PER_MS));
  s.add("lightColor", FieldValue::rgba(Color(0, 0, 0, 255)));
  const char* medals[] = {"goldMedalCriteria", "silverMedalCriteria", "bronzeMedalCriteria"};
  for (const char* m : medals) s.add_child(m).add("snailsNeeded", FieldValue::int32(3));
  s.add_child("Layers").add_child("Layer").add("id", FieldValue::str("CLOUDS_1"));
  s.add_child("Tools").add_child("Tool").add("quantity", FieldValue::int32(10));
  Record& obj = s.add_child("Objects").add_child("Object");
  obj.add("uid", FieldValue::str("StageExit_01"));
  obj.add("posX", FieldValue::int32(780));
  Record& board = s.add_child("Board");
  board.add("columns", FieldValue::int32(3));
  board.add("rows", FieldValue::int32(2));
  Record& tiles = board.add_child("Tiles");
  tiles.add("width", FieldValue::str("60"));
  struct { const char* id; int x, y, uw; } t[] = {
      {"TILE_001", 0, 0, -1}, {"TILE_002", 2, 0, 0}, {"TILE_001", 1, 1, -1}, {"TILE_001", 2, 1, 1}};
  for (auto& e : t) {
    Record& tile = tiles.add_child("Tile");
    tile.add("id", FieldValue::str(e.id));
    tile.add("boardX", FieldValue::int32(e.x));
    tile.add("boardY", FieldValue::int32(e.y));
    if (e.uw >= 0) tile.add("drawUnderWater", FieldValue::boolean(e.uw == 1));
  }
  return s;
}

static bool same(const Record& a, const Record& b) {
  if (a.name != b.name.view() || a.fields.size() != b.fields.size() || a.children.size() != b.children.size())
    return false;
  for (u32 i = 0; i < a.fields.size(); ++i)
    if (a.fields[i].name != b.fields[i].name.view() || a.fields[i].value.type != b.fields[i].value.type ||
        legacy::to_string(a.fields[i].value) != legacy::to_string(b.fields[i].value).view())
      return false;
  for (u32 i = 0; i < a.children.size(); ++i)
    if (!same(a.children[i], b.children[i])) return false;
  return true;
}

TEST(stage_json_round_trip) {
  Record stage = sample_stage();
  JsonValue j;
  String err;
  CHECK(snails::stage_to_json(stage, j, &err));
  const JsonValue* tiles = j.find("board")->find("tiles");
  CHECK(tiles->find("palette")->size() == 3);  // TILE_001, TILE_002+false, TILE_001+true
  CHECK((*tiles->find("grid"))[0][1].as_int() == 0 && (*tiles->find("grid"))[1][1].as_int() == 1);
  String text;
  json_write(j, text);
  JsonValue j2;
  CHECK(json_parse(text, j2).ok);
  Record back;
  CHECK(snails::stage_from_json(j2, back, &err));
  CHECK(same(stage, back));
}

TEST(stage_json_rejects_bad_grids) {
  Record stage = sample_stage();
  JsonValue j;
  CHECK(snails::stage_to_json(stage, j));
  String text;
  json_write(j, text);
  // Palette index 9 does not exist.
  String bad(text);
  JsonValue v;
  CHECK(json_parse(bad, v).ok);
  Record out;
  JsonValue& grid_row = const_cast<JsonValue&>((*j.find("board")->find("tiles")->find("grid"))[0]);
  grid_row[0] = JsonValue::make_int(9);
  String err;
  CHECK(!snails::stage_from_json(j, out, &err));
  CHECK(err.view().ends_with("out of range"));
}

TEST(loc_json_line_breaks) {
  Record loc("localization");
  Record& t = loc.add_child("text");
  t.add("id", FieldValue::str("BTN_MAIN_MENU"));
  t.add("value", FieldValue::str("Main|Menu"));
  JsonValue j;
  CHECK(snails::loc_to_json(loc, j));
  CHECK(j.find("strings")->find("BTN_MAIN_MENU")->as_string() == "Main\nMenu");
  Record back;
  CHECK(snails::loc_from_json(j, back));
  CHECK(same(loc, back));
}
