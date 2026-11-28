#include "data/schemas.h"

#include "core/hashmap.h"
#include "data/record_io.h"

using namespace brain;

namespace snails {

namespace {

bool fail(String* error, const String& msg) {
  if (error && error->empty()) *error = msg;
  return false;
}

// Child records of the legacy Stage, in the order every legacy stage uses.
const char* const kMedals[3][2] = {
    {"gold", "goldMedalCriteria"}, {"silver", "silverMedalCriteria"}, {"bronze", "bronzeMedalCriteria"}};
const char* const kStructuralKeys[] = {"format", "medals", "layers", "tools", "objects", "board"};

bool fields_to(const Record& r, JsonValue& obj, String* error) {
  for (const Field& f : r.fields)
    if (!field_to_json(f, obj, r.name, error)) return false;
  return true;
}

// Reads every member of obj as a field of out, except the listed keys.
bool fields_from(const JsonValue& obj, Record& out, String* error, const char* const* skip = nullptr, u32 nskip = 0) {
  if (!obj.is_object()) return fail(error, String::format("%s: expected an object", out.name.c_str()));
  for (const JsonValue::Member& m : obj.members()) {
    bool skipped = false;
    for (u32 i = 0; i < nskip; ++i)
      if (m.key == skip[i]) skipped = true;
    if (!skipped && !field_from_json(m.key, m.value, out, error)) return false;
  }
  return true;
}

// A container record (Layers, Tools, Objects) whose children all have the same name and no grandchildren.
bool list_to(const Record& container, const char* item, JsonValue& arr, String* error) {
  if (!container.fields.empty()) return fail(error, String::format("%s: unexpected fields", container.name.c_str()));
  arr = JsonValue::make_array();
  for (const Record& c : container.children) {
    if (c.name != StrView(item) || !c.children.empty())
      return fail(error, String::format("%s: unexpected child '%s'", container.name.c_str(), c.name.c_str()));
    JsonValue o = JsonValue::make_object();
    if (!fields_to(c, o, error)) return false;
    arr.push(move(o));
  }
  return true;
}

bool list_from(const JsonValue* arr, const char* container, const char* item, Record& stage, String* error) {
  if (!arr || !arr->is_array()) return fail(error, String::format("stage: \"%s\" must be an array", container));
  Record& c = stage.add_child(container);
  for (u32 i = 0; i < arr->size(); ++i)
    if (!fields_from((*arr)[i], c.add_child(item), error)) return false;
  return true;
}

bool board_to(const Record& board, JsonValue& out, String* error) {
  out = JsonValue::make_object();
  if (!fields_to(board, out, error)) return false;
  if (out.find("tiles")) return fail(error, String("Board: field 'tiles' clashes with the tile grid"));
  if (board.children.size() != 1 || board.children[0].name != StrView("Tiles"))
    return fail(error, String("Board: expected exactly one Tiles child"));
  const Record& tiles = board.children[0];
  bool ok = true;
  i32 cols = board.get_int("columns", 0, &ok), rows = board.get_int("rows", 0, &ok);
  if (!ok || cols <= 0 || rows <= 0 || cols > 1000 || rows > 1000) return fail(error, String("Board: bad columns/rows"));

  JsonValue t = JsonValue::make_object();
  if (!fields_to(tiles, t, error)) return false;
  if (t.find("palette") || t.find("grid")) return fail(error, String("Tiles: field clashes with palette/grid"));

  // Palette entry key: id plus the drawUnderWater state (absent / false / true).
  struct Entry { String id; i32 under_water; };  // -1 absent, 0 false, 1 true
  Array<Entry> palette;
  Array<u32> grid;
  grid.resize((u32)(cols * rows));
  for (u32 i = 0; i < grid.size(); ++i) grid[i] = 0;
  i32 last = -1;
  for (const Record& tile : tiles.children) {
    if (tile.name != StrView("Tile") || !tile.children.empty()) return fail(error, String("Tiles: unexpected child"));
    i32 x = -1, y = -1, uw = -1;
    String id;
    for (const Field& f : tile.fields) {
      if (f.name == StrView("id") && f.value.type == FieldType::Str) id = f.value.s;
      else if (f.name == StrView("boardX") && f.value.type == FieldType::Int) x = (i32)f.value.i;
      else if (f.name == StrView("boardY") && f.value.type == FieldType::Int) y = (i32)f.value.i;
      else if (f.name == StrView("drawUnderWater") && f.value.type == FieldType::Bool) uw = f.value.b ? 1 : 0;
      else return fail(error, String::format("Tile: field '%s' cannot be stored in the grid", f.name.c_str()));
    }
    if (id.empty() || x < 0 || y < 0 || x >= cols || y >= rows)
      return fail(error, String::format("Tile '%s' at %d,%d: missing id or outside the board", id.c_str(), x, y));
    i32 cell = y * cols + x;
    if (cell <= last) return fail(error, String("Tiles: not in row-major order (or a cell is used twice)"));
    last = cell;
    u32 index = 0;
    for (u32 i = 0; i < palette.size(); ++i)
      if (palette[i].id == id.view() && palette[i].under_water == uw) index = i + 1;
    if (!index) {
      palette.push(Entry{id, uw});
      index = palette.size();
    }
    grid[(u32)cell] = index;
  }
  // Field order inside each Tile must be id, boardX, boardY[, drawUnderWater] to rebuild it exactly.
  for (const Record& tile : tiles.children) {
    static const char* const order[] = {"id", "boardX", "boardY", "drawUnderWater"};
    for (u32 i = 0; i < tile.fields.size(); ++i)
      if (tile.fields[i].name != StrView(order[i])) return fail(error, String("Tile: unexpected field order"));
  }

  JsonValue pal = JsonValue::make_array();
  for (const Entry& e : palette) {
    if (e.under_water < 0) {
      pal.push(JsonValue::make_string(e.id));
    } else {
      JsonValue o = JsonValue::make_object();
      o.set("id", JsonValue::make_string(e.id));
      o.set("drawUnderWater", JsonValue::make_bool(e.under_water == 1));
      pal.push(move(o));
    }
  }
  JsonValue rows_json = JsonValue::make_array();
  for (i32 y = 0; y < rows; ++y) {
    JsonValue row = JsonValue::make_array();
    for (i32 x = 0; x < cols; ++x) row.push(JsonValue::make_int(grid[(u32)(y * cols + x)]));
    rows_json.push(move(row));
  }
  t.set("palette", move(pal));
  t.set("grid", move(rows_json));
  out.set("tiles", move(t));
  return true;
}

bool board_from(const JsonValue* b, Record& stage, String* error) {
  if (!b || !b->is_object()) return fail(error, String("stage: \"board\" must be an object"));
  Record& board = stage.add_child("Board");
  static const char* const skip_board[] = {"tiles"};
  if (!fields_from(*b, board, error, skip_board, 1)) return false;
  const JsonValue* t = b->find("tiles");
  if (!t || !t->is_object()) return fail(error, String("board: \"tiles\" must be an object"));
  Record& tiles = board.add_child("Tiles");
  static const char* const skip_tiles[] = {"palette", "grid"};
  if (!fields_from(*t, tiles, error, skip_tiles, 2)) return false;
  const JsonValue* pal = t->find("palette");
  const JsonValue* grid = t->find("grid");
  if (!pal || !pal->is_array() || !grid || !grid->is_array())
    return fail(error, String("board.tiles: needs \"palette\" and \"grid\" arrays"));
  bool ok = true;
  i32 cols = board.get_int("columns", 0, &ok), rows = board.get_int("rows", 0, &ok);
  if (!ok || (i32)grid->size() != rows) return fail(error, String("board.tiles.grid: row count must equal rows"));
  for (i32 y = 0; y < rows; ++y) {
    const JsonValue& row = (*grid)[(u32)y];
    if (!row.is_array() || (i32)row.size() != cols)
      return fail(error, String::format("board.tiles.grid: row %d must have %d cells", y, cols));
    for (i32 x = 0; x < cols; ++x) {
      if (!row[(u32)x].is_int()) return fail(error, String("board.tiles.grid: cells must be integers"));
      i64 v = row[(u32)x].as_int();
      if (v == 0) continue;
      if (v < 0 || v > (i64)pal->size())
        return fail(error, String::format("board.tiles.grid: palette index %lld out of range", (long long)v));
      const JsonValue& e = (*pal)[(u32)(v - 1)];
      Record& tile = tiles.add_child("Tile");
      if (e.is_string()) {
        tile.add("id", FieldValue::str(e.as_string()));
      } else if (e.is_object() && e.find("id") && e.find("id")->is_string()) {
        tile.add("id", FieldValue::str(e.find("id")->as_string()));
      } else {
        return fail(error, String("board.tiles.palette: entries are an id or {\"id\", \"drawUnderWater\"}"));
      }
      tile.add("boardX", FieldValue::int32(x));
      tile.add("boardY", FieldValue::int32(y));
      if (e.is_object()) {
        const JsonValue* uw = e.find("drawUnderWater");
        if (!uw || !uw->is_bool() || e.size() != 2)
          return fail(error, String("board.tiles.palette: object entries need exactly id and drawUnderWater"));
        tile.add("drawUnderWater", FieldValue::boolean(uw->as_bool()));
      }
    }
  }
  return true;
}

}  // namespace

bool stage_to_json(const Record& stage, JsonValue& out, String* error) {
  if (stage.name != StrView("Stage")) return fail(error, String("not a Stage record"));
  static const char* const expected[] = {"goldMedalCriteria", "silverMedalCriteria", "bronzeMedalCriteria",
                                         "Layers", "Tools", "Objects", "Board"};
  if (stage.children.size() != countof(expected)) return fail(error, String("Stage: unexpected children"));
  for (u32 i = 0; i < countof(expected); ++i)
    if (stage.children[i].name != StrView(expected[i]))
      return fail(error, String::format("Stage: expected child '%s' at position %u", expected[i], i));

  out = JsonValue::make_object();
  out.set("format", JsonValue::make_string(STAGE_FORMAT));
  for (const Field& f : stage.fields) {
    for (const char* k : kStructuralKeys)
      if (f.name == StrView(k)) return fail(error, String::format("Stage: field '%s' clashes with the layout", k));
    if (!field_to_json(f, out, stage.name, error)) return false;
  }
  JsonValue medals = JsonValue::make_object();
  for (u32 i = 0; i < 3; ++i) {
    const Record& c = stage.children[i];
    if (!c.children.empty()) return fail(error, String::format("%s: unexpected children", c.name.c_str()));
    JsonValue o = JsonValue::make_object();
    if (!fields_to(c, o, error)) return false;
    medals.set(kMedals[i][0], move(o));
  }
  out.set("medals", move(medals));
  JsonValue arr;
  if (!list_to(stage.children[3], "Layer", arr, error)) return false;
  out.set("layers", move(arr));
  if (!list_to(stage.children[4], "Tool", arr, error)) return false;
  out.set("tools", move(arr));
  if (!list_to(stage.children[5], "Object", arr, error)) return false;
  out.set("objects", move(arr));
  JsonValue board;
  if (!board_to(stage.children[6], board, error)) return false;
  out.set("board", move(board));
  return true;
}

bool stage_from_json(const JsonValue& v, Record& out, String* error) {
  out = Record("Stage");
  if (!v.is_object()) return fail(error, String("stage: expected an object"));
  const JsonValue* fmt = v.find("format");
  if (!fmt || fmt->as_string() != StrView(STAGE_FORMAT))
    return fail(error, String::format("stage: \"format\" must be \"%s\"", STAGE_FORMAT));
  if (!fields_from(v, out, error, kStructuralKeys, countof(kStructuralKeys))) return false;
  const JsonValue* medals = v.find("medals");
  if (!medals || !medals->is_object()) return fail(error, String("stage: \"medals\" must be an object"));
  for (u32 i = 0; i < 3; ++i) {
    const JsonValue* m = medals->find(kMedals[i][0]);
    if (!m) return fail(error, String::format("stage: medals.%s is missing", kMedals[i][0]));
    if (!fields_from(*m, out.add_child(kMedals[i][1]), error)) return false;
  }
  if (medals->size() != 3) return fail(error, String("stage: medals has unknown entries"));
  if (!list_from(v.find("layers"), "Layers", "Layer", out, error)) return false;
  if (!list_from(v.find("tools"), "Tools", "Tool", out, error)) return false;
  if (!list_from(v.find("objects"), "Objects", "Object", out, error)) return false;
  return board_from(v.find("board"), out, error);
}

bool loc_to_json(const Record& loc, JsonValue& out, String* error) {
  if (loc.name != StrView("localization") || !loc.fields.empty())
    return fail(error, String("not a localization record"));
  JsonValue strings = JsonValue::make_object();
  for (const Record& t : loc.children) {
    const Field* id = t.field("id");
    const Field* val = t.field("value");
    if (t.name != StrView("text") || t.fields.size() != 2 || !t.children.empty() || !id || !val ||
        id->value.type != FieldType::Str || val->value.type != FieldType::Str || t.fields[0].name != StrView("id"))
      return fail(error, String("localization: entries must be <text id value>"));
    if (strings.find(id->value.s)) return fail(error, String::format("localization: duplicate id '%s'", id->value.s.c_str()));
    String text;
    for (u32 i = 0; i < val->value.s.size(); ++i) {
      char c = val->value.s[i];
      if (c == '\n') return fail(error, String::format("localization: '%s' contains a raw line break", id->value.s.c_str()));
      text.push(c == '|' ? '\n' : c);
    }
    strings.set(id->value.s, JsonValue::make_string(text));
  }
  out = JsonValue::make_object();
  out.set("format", JsonValue::make_string(LOC_FORMAT));
  out.set("strings", move(strings));
  return true;
}

bool loc_from_json(const JsonValue& v, Record& out, String* error) {
  out = Record("localization");
  const JsonValue* fmt = v.is_object() ? v.find("format") : nullptr;
  if (!fmt || fmt->as_string() != StrView(LOC_FORMAT))
    return fail(error, String::format("loc: \"format\" must be \"%s\"", LOC_FORMAT));
  const JsonValue* strings = v.find("strings");
  if (!strings || !strings->is_object()) return fail(error, String("loc: \"strings\" must be an object"));
  for (const JsonValue::Member& m : strings->members()) {
    if (!m.value.is_string()) return fail(error, String::format("loc: '%s' must be a string", m.key.c_str()));
    String text;
    StrView s = m.value.as_string();
    for (u32 i = 0; i < s.len; ++i) {
      if (s[i] == '|') return fail(error, String::format("loc: '%s' uses '|'; write \\n for a line break", m.key.c_str()));
      text.push(s[i] == '\n' ? '|' : s[i]);
    }
    Record& t = out.add_child("text");
    t.add("id", FieldValue::str(m.key));
    t.add("value", FieldValue::str(text));
  }
  return true;
}

}  // namespace snails
