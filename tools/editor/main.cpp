// snails-editor: the stage editor (docs/PLAN.md section 7), on the real engine.
//
//   snails-editor [--assets DIR] [STAGE_ID]
//   snails-editor STAGE_ID --frames N --shot FILE.png [--select UID] [--save-to FILE]
//                       [--set UID.FIELD=VALUE]... [--paint X,Y,TILE|-]... [--add ID,X,Y]...
//                       [--delete UID]... [--undo N] [--link FROM,TO]... [--play] [--mode select|tiles|objects|link]
//                       scripted: apply the edits as the property panel does, draw N frames, write a
//                       screenshot (and the stage) and quit
//
// The editor edits the stage's source record (assets/src/stages/<theme>/<id>.stage.json) and rebuilds
// the live stage from it after every change, so every object type's fields can be edited and fields the
// editor does not know survive a save untouched. Left: the stages; middle: the board (right or middle
// button pans, the wheel zooms, a click selects an object, dragging moves it); right: the selected
// object's fields (Enter applies). Ctrl or Cmd + S saves; quitting with unsaved changes writes them to
// <file>.autosave instead of overwriting the source.

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "audio/mixer.h"
#include "codec/codec.h"
#include "content/library.h"
#include "core/file.h"
#include "core/log.h"
#include "data/json.h"
#include "data/schemas.h"
#include "game_services.h"
#include "imui.h"
#include "input_source.h"
#include "platform.h"
#include "snails_game.h"
#include "stages/levels.h"
#include "resources/resource_manager.h"
#include "stages/stage.h"
#include "stages/stage_data.h"
#include "stages/stage_object.h"

using namespace brain;
using namespace snails;

namespace {

struct Editor {
  enum class Mode : u8 { Select, Tiles, Objects, Link };
  Mode mode = Mode::Select;
  String brush_tile;    // the tile to paint; empty erases
  String brush_object;  // the template to place
  i32 painted_x = -1, painted_y = -1;
  bool playing = false;
  BrainGameTime play_time;
  TimeSpan play_total;
  const char* assets = "assets/src";
  Levels* levels = nullptr;
  const LevelStage* level_stage = nullptr;
  Record doc;    // the stage's source record (root "Stage")
  Record clean;  // `doc` as of the last change: what an undo returns to
  Array<Record> undo_stack, redo_stack;
  static constexpr u32 UNDO_LIMIT = 100;
  String path;
  bool dirty = false;
  Stage* stage = nullptr;
  String selected_uid;
  bool dragging = false;
  Vector2 drag_start_world, drag_start_pos;
  Vector2 pan_last;
  bool panning = false;
  String status;

  Record* objects_record() {
    for (Record& c : doc.children)
      if (c.name == StrView("Objects")) return &c;
    return nullptr;
  }

  Record* object_record(StrView uid) {
    Record* objs = objects_record();
    if (!objs) return nullptr;
    for (Record& o : objs->children)
      if (o.get_string("uid") == uid) return &o;
    return nullptr;
  }

  // Every edit of `doc` ends here: the state before it becomes an undo step.
  void changed() {
    undo_stack.push(move(clean));
    if (undo_stack.size() > UNDO_LIMIT) undo_stack.remove_at(0);
    redo_stack.clear();
    clean = doc;
    dirty = true;
  }

  void undo() {
    if (undo_stack.empty()) return;
    redo_stack.push(move(doc));
    doc = move(undo_stack[undo_stack.size() - 1]);
    undo_stack.pop();
    clean = doc;
    dirty = true;
    rebuild(false);
    status = String("undone");
  }

  void redo() {
    if (redo_stack.empty()) return;
    undo_stack.push(move(doc));
    doc = move(redo_stack[redo_stack.size() - 1]);
    redo_stack.pop();
    clean = doc;
    dirty = true;
    rebuild(false);
    status = String("redone");
  }

  Record* child(Record& r, StrView name) {
    for (Record& c : r.children)
      if (c.name == name) return &c;
    return nullptr;
  }

  // Board > Tiles > Tile {id, boardX, boardY}, in row-major order (stage_to_json needs both).
  void paint(i32 x, i32 y) {
    Record* board = child(doc, "Board");
    Record* tiles = board ? child(*board, "Tiles") : nullptr;
    if (!tiles || x < 0 || y < 0 || x >= board->get_int("columns") || y >= board->get_int("rows")) return;
    i32 cols = board->get_int("columns"), cell = y * cols + x;
    u32 at = 0;
    for (; at < tiles->children.size(); ++at) {
      const Record& t = tiles->children[at];
      i32 c = t.get_int("boardY") * cols + t.get_int("boardX");
      if (c >= cell) break;
    }
    bool exists = at < tiles->children.size() &&
                  tiles->children[at].get_int("boardY") * cols + tiles->children[at].get_int("boardX") == cell;
    if (brush_tile.empty()) {
      if (!exists) return;
      tiles->children.remove_at(at);
    } else if (exists) {
      Record& t = tiles->children[at];
      if (t.get_string("id") == brush_tile.view()) return;
      for (Field& f : t.fields)
        if (f.name == StrView("id")) f.value = FieldValue::str(brush_tile);
    } else {
      Record t("Tile");
      t.add("id", FieldValue::str(brush_tile));
      t.add("boardX", FieldValue::int32(x));
      t.add("boardY", FieldValue::int32(y));
      tiles->children.insert(at, t);
    }
    changed();
    rebuild(false);
  }

  String new_uid(StageObjectType type) {
    const char* base = stage_object_type_name(type);
    for (i32 n = 1;; ++n) {
      String uid = String::format("%s_%02d", base, n);
      if (!object_record(uid)) return uid;
    }
  }

  void add_object(Vector2 world) {
    Record* objs = objects_record();
    const StageData& sd = stage->stage_data();
    const StageObject* tmpl = nullptr;
    for (const Ref<StageObject>& o : sd.objects())
      if (o->id == brush_object.view()) tmpl = o.get();
    if (!objs || !tmpl) return;
    // The template supplies every other field's default (StageData.GetObject, then the record).
    Record r("Object");
    String uid = new_uid(tmpl->type());
    r.add("id", FieldValue::str(brush_object));
    r.add("type", FieldValue::int32((i32)tmpl->type()));
    r.add("uid", FieldValue::str(uid));
    r.add("posX", FieldValue::int32((i32)world.x));
    r.add("posY", FieldValue::int32((i32)world.y));
    objs->children.push(r);
    selected_uid = uid;
    changed();
    rebuild(false);
    status = String::format("added %s", uid.c_str());
  }

  // Adds `target_uid` to the selected object's linkTo (";"-separated ids), or removes it when present.
  void toggle_link(StrView target_uid) {
    Record* r = object_record(selected_uid);
    if (!r || target_uid == selected_uid.view()) return;
    String cur = r->get_string("linkTo", "");
    String out;
    bool found = false;
    u32 start = 0;
    StrView v = cur.view();
    for (u32 i = 0; i <= v.len; ++i) {
      if (i < v.len && v[i] != ';') continue;
      StrView part = v.sub(start, i - start);
      start = i + 1;
      if (!part.len) continue;
      if (part == target_uid) { found = true; continue; }
      if (out.size()) out.append(";");
      out.append(part);
    }
    if (!found) {
      if (out.size()) out.append(";");
      out.append(target_uid);
    }
    bool set = false;
    for (Field& f : r->fields)
      if (f.name == StrView("linkTo")) { f.value = FieldValue::str(out); set = true; }
    if (!set) r->add("linkTo", FieldValue::str(out));
    status = String::format("%s %s -> %s", found ? "unlinked" : "linked", selected_uid.c_str(), String(target_uid).c_str());
    changed();
    rebuild(false);
  }

  void delete_selected() {
    Record* objs = objects_record();
    if (!objs || selected_uid.empty()) return;
    for (u32 i = 0; i < objs->children.size(); ++i)
      if (objs->children[i].get_string("uid") == selected_uid.view()) {
        objs->children.remove_at(i);
        status = String::format("deleted %s", selected_uid.c_str());
        selected_uid = String();
        changed();
        rebuild(false);
        return;
      }
  }

  // Play-test in place: the stage runs from its start-up phase; Stop rebuilds it from the record.
  void play() {
    if (!stage || playing) return;
    playing = true;
    play_total = TimeSpan();
    stage->startup_ended();
  }
  void stop() {
    if (!playing) return;
    playing = false;
    rebuild(false);
  }
  void step_play() {
    if (!playing || !stage) return;
    for (int i = 0; i < 2; ++i) {  // two 120 Hz ticks per 60 Hz frame
      TimeSpan dt = TimeSpan::from_ms(1000.0 / 120.0);
      play_total.ticks += dt.ticks;
      play_time.update(dt, play_total);
      stage->update(play_time);
    }
  }

  StageObject* live_object(StrView uid) {
    if (!stage) return nullptr;
    for (const Ref<StageObject>& o : stage->objects)
      if (o->unique_id == uid) return o.get();
    return nullptr;
  }

  bool open(const LevelStage& ls) {
    String p = String::format("%s/stages/%s/%s.stage.json", assets, ls.theme(), ls.stage_id.c_str());
    Array<u8> bytes;
    if (!file_read(p.c_str(), bytes)) {
      status = String::format("cannot read %s", p.c_str());
      return false;
    }
    JsonValue v;
    JsonParseResult pr = json_parse(StrView((const char*)bytes.data(), bytes.size()), v);
    Record r;
    String err;
    if (!pr.ok || !stage_from_json(v, r, &err)) {
      status = String::format("%s: %s", p.c_str(), pr.ok ? err.c_str() : pr.error.c_str());
      return false;
    }
    doc = move(r);
    clean = doc;
    undo_stack.clear();
    redo_stack.clear();
    path = p;
    level_stage = &ls;
    dirty = false;
    selected_uid = String();
    rebuild(true);
    status = String::format("opened %s", p.c_str());
    return true;
  }

  // Rebuilds the live stage from `doc`, keeping the camera.
  void rebuild(bool reset_camera) {
    Vector2 cam_pos, cam_scale(1, 1);
    if (stage && !reset_camera) {
      cam_pos = stage->camera().position;
      cam_scale = stage->camera().scale;
    }
    stage = levels->load_stage(level_stage->stage_id, false, &doc);
    if (!stage) {
      status = String("the stage did not load (see the log)");
      return;
    }
    stage->start();
    InGameCamera& cam = stage->camera();
    if (!reset_camera) {
      cam.position = cam_pos;
      cam.scale = cam_scale;
    }
    cam.update_transform();
  }

  bool save() {
    JsonValue v;
    String err;
    if (!stage_to_json(doc, v, &err)) {
      status = String::format("save failed: %s", err.c_str());
      return false;
    }
    String text;
    json_write(v, text);  // as snailsc writes the sources
    if (!file_write_atomic(path.c_str(), text.c_str(), text.size())) {
      status = String::format("cannot write %s", path.c_str());
      return false;
    }
    dirty = false;
    status = String::format("saved %s", path.c_str());
    return true;
  }

  Vector2 to_world(Vector2 canvas) const {
    const InGameCamera& cam = stage->camera();
    return Vector2((canvas.x - cam.origin.x) / cam.scale.x + cam.position.x,
                   (canvas.y - cam.origin.y) / cam.scale.y + cam.position.y);
  }

  StageObject* pick(Vector2 world) {
    StageObject* hit = nullptr;
    for (const Ref<StageObject>& o : stage->objects)  // the last one drawn is on top
      if (o->is_visible() && o->aa_bounding_box.contains(world)) hit = o.get();
    return hit;
  }

  // Writes a moved object's position back to its record (whole pixels, as the stage files store them).
  void commit_move(StageObject* o) {
    Record* r = object_record(o->unique_id);
    if (!r) return;
    for (Field& f : r->fields) {
      if (f.name == StrView("posX")) f.value = FieldValue::int32((i32)o->position().x);
      if (f.name == StrView("posY")) f.value = FieldValue::int32((i32)o->position().y);
    }
    changed();
    rebuild(false);
  }
};

// Applies an edited text to a field, keeping its type; false if the text does not parse.
bool set_field(Field& f, StrView text) {
  String s(text);
  char* end = nullptr;
  switch (f.value.type) {
    case FieldType::Int: {
      long v = strtol(s.c_str(), &end, 10);
      if (!end || *end) return false;
      f.value = FieldValue::int32((i32)v);
      return true;
    }
    case FieldType::Long: {
      long long v = strtoll(s.c_str(), &end, 10);
      if (!end || *end) return false;
      f.value = FieldValue::int64(v);
      return true;
    }
    case FieldType::Float:
    case FieldType::Double: {
      double v = strtod(s.c_str(), &end);
      if (!end || *end) return false;
      f.value = f.value.type == FieldType::Float ? FieldValue::float32((f32)v) : FieldValue::float64(v);
      return true;
    }
    case FieldType::Bool:
      if (text.equals_nocase("true")) f.value = FieldValue::boolean(true);
      else if (text.equals_nocase("false")) f.value = FieldValue::boolean(false);
      else return false;
      return true;
    case FieldType::Str: f.value = FieldValue::str(text); return true;
    case FieldType::TimeSpan: {  // "00:02:08", as the stage files write them
      i64 ticks = 0;
      if (!legacy::parse_timespan(text, ticks)) return false;
      f.value = FieldValue::time_ticks(ticks);
      return true;
    }
    default: return false;  // colours and vectors: read-only for now
  }
}

bool editable(FieldType t) {
  return t == FieldType::Int || t == FieldType::Long || t == FieldType::Float || t == FieldType::Double ||
         t == FieldType::Bool || t == FieldType::Str || t == FieldType::TimeSpan;
}

// A property grid for a record's scalar fields; edits go back into the record and rebuild the stage.
void edit_fields(editor::Ui& ui, Editor& ed, Record& r, bool stage_level) {
  for (Field& f : r.fields) {
    String value = legacy::to_string(f.value);
    // The key guards against copied stage files (Levels.LoadStage); id and format name the file.
    bool fixed = stage_level && (f.name == StrView("key") || f.name == StrView("id") || f.name == StrView("format"));
    if (!ui.field(f.name, value, fixed || !editable(f.value.type))) continue;
    if (set_field(f, value)) {
      ed.changed();
      ed.rebuild(false);
    } else {
      ed.status = String::format("'%s' is not a valid %s", value.c_str(), f.name.c_str());
    }
  }
}

Rectangle canvas_to_pixels(const Rectangle& r) {
  const Services& s = services();
  f32 sx = (f32)s.viewport.width / (f32)s.screen_width, sy = (f32)s.viewport.height / (f32)s.screen_height;
  return Rectangle(s.viewport.x + (i32)(r.x * sx), s.viewport.y + (i32)(r.y * sy), (i32)(r.width * sx),
                   (i32)(r.height * sy));
}

}  // namespace

// Owns the game, so it is destroyed (freeing its textures through the device) before main() shuts the
// platform down and with it the device.
int run_editor(int argc, char** argv) {
  Editor ed;
  const char* initial = nullptr;
  const char *shot = nullptr, *select = nullptr, *save_to = nullptr;
  Array<const char*> sets, paints, adds, deletes, links;
  i32 undos = 0;
  bool play = false;
  i32 frames = 0;
  for (int i = 1; i < argc; ++i) {
    if (!strcmp(argv[i], "--assets") && i + 1 < argc) ed.assets = argv[++i];
    else if (!strcmp(argv[i], "--frames") && i + 1 < argc) frames = atoi(argv[++i]);
    else if (!strcmp(argv[i], "--shot") && i + 1 < argc) shot = argv[++i];
    else if (!strcmp(argv[i], "--select") && i + 1 < argc) select = argv[++i];
    else if (!strcmp(argv[i], "--save-to") && i + 1 < argc) save_to = argv[++i];
    else if (!strcmp(argv[i], "--set") && i + 1 < argc) sets.push(argv[++i]);
    else if (!strcmp(argv[i], "--paint") && i + 1 < argc) paints.push(argv[++i]);
    else if (!strcmp(argv[i], "--add") && i + 1 < argc) adds.push(argv[++i]);
    else if (!strcmp(argv[i], "--delete") && i + 1 < argc) deletes.push(argv[++i]);
    else if (!strcmp(argv[i], "--link") && i + 1 < argc) links.push(argv[++i]);
    else if (!strcmp(argv[i], "--play")) play = true;
    else if (!strcmp(argv[i], "--undo") && i + 1 < argc) undos = atoi(argv[++i]);
    else if (!strcmp(argv[i], "--mode") && i + 1 < argc) {
      ++i;
      ed.mode = !strcmp(argv[i], "tiles") ? Editor::Mode::Tiles : !strcmp(argv[i], "objects") ? Editor::Mode::Objects
                  : !strcmp(argv[i], "link") ? Editor::Mode::Link
                                                                                               : Editor::Mode::Select;
    }
    else initial = argv[i];
  }
  plat::Config cfg;
  cfg.title = "Snails Editor";
  cfg.width = 1600;
  cfg.height = 900;
  if (!plat::init(cfg)) return 1;
  ContentLibrary lib;
  if (!lib.load_all(plat::content_dir())) {
    BRAIN_LOG_ERROR("no packs in %s (run 'make content')", plat::content_dir());
    return 1;
  }
  GfxDevice& dev = *plat::gfx_device();
  plat::PlatformInputSource src;
  Mixer mixer(48000);  // silent: the editor starts no audio output
  String save_dir = String::format("%s/editor", plat::user_dir());
  Array<String> no_legacy;
  SnailsGame game(save_dir, no_legacy);
  BrainGame::InitParams p;
  p.device = &dev;
  p.input = &src;
  p.content = &lib;
  p.mixer = &mixer;
  plat::drawable_size(p.backbuffer_width, p.backbuffer_height);
  p.extend_view = true;
  if (!game.initialize(p)) return 1;
  game.refresh_viewport();
  ed.levels = Levels::load();
  if (!ed.levels) return 1;
  if (initial) {
    for (const LevelStage& ls : ed.levels->stages())
      if (ls.stage_id == StrView(initial)) ed.open(ls);
  }
  if (select) ed.selected_uid = String(select);
  for (const char* s : sets) {  // UID.FIELD=VALUE
    const char* dot = strchr(s, '.');
    const char* eq = dot ? strchr(dot, '=') : nullptr;
    Record* r = dot ? ed.object_record(StrView(s, (u32)(dot - s))) : nullptr;
    if (!r && dot) {  // a stage child: NAME.FIELD (goldMedalCriteria) or NAME/N.FIELD (Layers/1, Tools/2)
      StrView name(s, (u32)(dot - s));
      const char* slash = nullptr;
      for (const char* c = s; c < dot; ++c)
        if (*c == '/') slash = c;
      for (Record& c : ed.doc.children) {
        if (slash ? c.name == StrView(s, (u32)(slash - s)) : c.name == name) {
          r = &c;
          if (slash) {
            u32 n = (u32)atoi(slash + 1);
            r = n >= 1 && n <= c.children.size() ? &c.children[n - 1] : nullptr;
          }
        }
      }
    }
    Field* f = nullptr;
    if (r && eq)
      for (Field& fl : r->fields)
        if (fl.name == StrView(dot + 1, (u32)(eq - dot - 1))) f = &fl;
    if (!f || !set_field(*f, StrView(eq + 1))) {
      BRAIN_LOG_ERROR("--set %s: no such object field, or the value does not parse", s);
      return 1;
    }
    ed.changed();
    ed.rebuild(false);
  }
  for (const char* s : paints) {  // X,Y,TILE (- erases)
    i32 x = 0, y = 0;
    char tile[64] = {};
    if (sscanf(s, "%d,%d,%63s", &x, &y, tile) != 3) return 1;
    ed.brush_tile = strcmp(tile, "-") ? String(tile) : String();
    ed.paint(x, y);
  }
  for (const char* s : adds) {  // ID,X,Y
    char id[64] = {};
    f32 x = 0, y = 0;
    if (sscanf(s, "%63[^,],%f,%f", id, &x, &y) != 3) return 1;
    ed.brush_object = String(id);
    ed.add_object(Vector2(x, y));
  }
  for (const char* s : links) {  // FROM,TO
    const char* comma = strchr(s, ',');
    if (!comma) return 1;
    ed.selected_uid = String(StrView(s, (u32)(comma - s)));
    ed.toggle_link(StrView(comma + 1));
  }
  for (const char* s : deletes) {
    ed.selected_uid = String(s);
    ed.delete_selected();
  }
  for (i32 i = 0; i < undos; ++i) ed.undo();
  if (play) ed.play();
  const SpriteFont* font = services().resources->sprite_font("fonts/dbgWindow", CACHE_STATIC);
  editor::Ui ui;
  i32 last_wheel = 0;
  u32 left_presses = 0;
  bool was_down = false;
  for (i32 frame = 0; plat::poll_events() && (frames == 0 || frame < frames); ++frame) {
    u32 bw, bh;
    plat::drawable_size(bw, bh);
    game.set_backbuffer_size(bw, bh);
    game.refresh_viewport();
    src.set_view(services().viewport, (f32)services().screen_width, (f32)services().screen_height);
    RawMouse m = src.mouse();
    editor::UiInput in;
    in.mouse = Vector2(m.x, m.y);
    in.down = m.left;
    in.pressed = m.left_presses != left_presses || (m.left && !was_down);
    in.released = !m.left && was_down;
    left_presses = m.left_presses;
    was_down = m.left;
    in.wheel = (m.wheel - last_wheel) / 120;
    last_wheel = m.wheel;
    u32 text[64];
    in.text_count = plat::text_input(text, 64);
    in.text = text;
    static plat::KeyboardState prev_keys = {};
    const plat::KeyboardState& keys = plat::keyboard();
    auto key_pressed = [&](u8 k) { return keys.is_down(k) && !prev_keys.is_down(k); };
    in.backspace = key_pressed(plat::keys::Back);
    in.enter = key_pressed(plat::keys::Enter);
    in.escape = key_pressed(plat::keys::Escape);
    bool command = keys.is_down(plat::keys::LeftControl) || keys.is_down(plat::keys::RightControl) || keys.is_down(91);
    if (command && key_pressed('S') && ed.stage) ed.save();
    bool shift = keys.is_down(plat::keys::LeftShift) || keys.is_down(plat::keys::RightShift);
    if (command && key_pressed('Z') && ed.stage && !ed.playing && !ui.editing_text()) {
      if (shift) ed.redo();
      else ed.undo();
    }
    if (!ui.editing_text() && key_pressed(46 /* Delete */) && !ed.playing) ed.delete_selected();
    ed.step_play();
    prev_keys = keys;
    if (command) in.text_count = 0;

    const f32 W = (f32)services().screen_width, H = (f32)services().screen_height;
    const Rectangle left_panel(0, 0, 240, (i32)H), right_panel((i32)W - 340, 0, 340, (i32)H);

    // Board interaction (when the pointer is not over the panels).
    bool over_ui = in.mouse.x < left_panel.right() || in.mouse.x >= right_panel.x;
    if (ed.stage && !over_ui && !ui.editing_text()) {
      InGameCamera& cam = ed.stage->camera();
      if (in.wheel) {  // zoom around the pointer
        Vector2 before = ed.to_world(in.mouse);
        f32 s = cam.scale.x * (in.wheel > 0 ? 1.15f : 1 / 1.15f);
        s = s < 0.2f ? 0.2f : s > 4.0f ? 4.0f : s;
        cam.scale = Vector2(s, s);
        Vector2 after = ed.to_world(in.mouse);
        cam.position += before - after;
      }
      bool pan_down = m.right || m.middle;
      if (pan_down && ed.panning) cam.position -= (in.mouse - ed.pan_last) / cam.scale.x;
      ed.panning = pan_down;
      ed.pan_last = in.mouse;
      Vector2 w = ed.to_world(in.mouse);
      if (ed.playing) {
        // the stage runs; the board is not edited
      } else if (ed.mode == Editor::Mode::Tiles) {
        if (in.down) {
          const Board& b = ed.stage->board();
          i32 x = (i32)(w.x / (f32)b.tile_width()), y = (i32)(w.y / (f32)b.tile_height());
          if (w.x >= 0 && w.y >= 0 && (x != ed.painted_x || y != ed.painted_y)) ed.paint(x, y);
          ed.painted_x = x;
          ed.painted_y = y;
        } else {
          ed.painted_x = ed.painted_y = -1;
        }
      } else if (ed.mode == Editor::Mode::Objects) {
        if (in.pressed && !ed.brush_object.empty()) ed.add_object(w);
      } else if (ed.mode == Editor::Mode::Link && in.pressed) {
        // Click the object to link from (selects it), then others to toggle their link; clicking empty ground deselects.
        StageObject* o = ed.pick(w);
        if (o && !ed.selected_uid.empty() && o->unique_id != ed.selected_uid.view()) ed.toggle_link(o->unique_id.view());
        else ed.selected_uid = o ? o->unique_id : String();
      } else if (in.pressed) {
        StageObject* o = ed.pick(w);
        ed.selected_uid = o ? o->unique_id : String();
        ed.dragging = o != nullptr;
        ed.drag_start_world = w;
        if (o) ed.drag_start_pos = o->position();
      }
      cam.update_transform();
    }
    if (ed.dragging && ed.stage) {
      if (StageObject* o = ed.live_object(ed.selected_uid)) {
        Vector2 d = ed.to_world(in.mouse) - ed.drag_start_world;
        o->set_position(Vector2((f32)(i32)(ed.drag_start_pos.x + d.x), (f32)(i32)(ed.drag_start_pos.y + d.y)));
        o->update_bounding_box();
        if (in.released) {
          ed.dragging = false;
          if (o->position() != ed.drag_start_pos) ed.commit_move(o);
        }
      } else {
        ed.dragging = false;
      }
    }

    dev.begin_frame();
    dev.set_render_target(BACKBUFFER);
    dev.clear(Color(18, 18, 22, 255), true, true, 0);
    dev.set_viewport(services().viewport);
    SpriteBatch& sb = *services().sprite_batch;
    if (ed.stage) {
      ed.stage->draw_board_view();
      // Links (linkTo: switches to what they switch, entrances to counters...), in world coordinates.
      {
        SpriteBatchState st;
        st.sort = SpriteSortMode::Immediate;
        st.transform = ed.stage->camera().transform * services().render_transform;
        sb.begin(st);
        f32 t = 2 / ed.stage->camera().scale.x;
        for (const Ref<StageObject>& o : ed.stage->objects) {
          bool sel = o->unique_id == ed.selected_uid.view();
          for (StageObject* l : o->linked_objects) {
            Vector2 a = o->aa_bounding_box.center(), b = l->aa_bounding_box.center(), d = b - a;
            f32 len = d.length();
            if (len < 1) continue;
            Color c = sel ? Color(255, 200, 40, 230) : Color(80, 200, 255, 160);
            sb.draw(services().rect_texture, a, nullptr, c, atan2f(d.y, d.x), Vector2(0, 0.5f), Vector2(len, t),
                    SPRITE_NONE);
          }
        }
        sb.end();
      }
      // Selection outline, in world coordinates.
      if (StageObject* o = ed.live_object(ed.selected_uid)) {
        SpriteBatchState st;
        st.sort = SpriteSortMode::Immediate;
        st.transform = ed.stage->camera().transform * services().render_transform;
        sb.begin(st);
        const BoundingSquare& b = o->aa_bounding_box;
        Rectangle r((i32)b.left(), (i32)b.top(), (i32)b.width(), (i32)b.height());
        i32 t = (i32)(2 / ed.stage->camera().scale.x) + 1;
        Color c(255, 200, 40, 255);
        sb.draw(services().rect_texture, Rectangle(r.x, r.y, r.width, t), nullptr, c);
        sb.draw(services().rect_texture, Rectangle(r.x, r.bottom() - t, r.width, t), nullptr, c);
        sb.draw(services().rect_texture, Rectangle(r.x, r.y, t, r.height), nullptr, c);
        sb.draw(services().rect_texture, Rectangle(r.right() - t, r.y, t, r.height), nullptr, c);
        sb.end();
      }
    }
    ui.begin(sb, dev, font, in, services().render_transform, canvas_to_pixels);
    ui.begin_panel("stages", left_panel, "Stages");
    for (const LevelStage& ls : ed.levels->stages()) {
      String name = String::format("%s:%d  %s", ls.theme(), ls.stage_nr, ls.stage_id.c_str());
      if (ui.selectable(name, ed.level_stage == &ls) && ed.level_stage != &ls) {
        static const LevelStage* discard_confirm = nullptr;  // a second click discards the changes
        if (ed.dirty && discard_confirm != &ls) {
          discard_confirm = &ls;
          ed.status = String("unsaved changes: save first, or click the stage again to discard them");
        } else {
          discard_confirm = nullptr;
          ed.open(ls);
        }
      }
    }
    ui.end_panel();
    String title = ed.level_stage ? String::format("%s%s", ed.level_stage->stage_id.c_str(), ed.dirty ? " *" : "")
                                  : String("Properties");
    ui.begin_panel("props", right_panel, title);
    if (ed.stage) {
      if (ui.button("Save (Ctrl/Cmd+S)")) ed.save();
      if (ui.button(ed.playing ? "Stop" : "Play")) {
        if (ed.playing) ed.stop();
        else ed.play();
      }
      ui.separator();
      if (ui.selectable("Select and move", ed.mode == Editor::Mode::Select)) ed.mode = Editor::Mode::Select;
      if (ui.selectable("Paint tiles", ed.mode == Editor::Mode::Tiles)) ed.mode = Editor::Mode::Tiles;
      if (ui.selectable("Add objects", ed.mode == Editor::Mode::Objects)) ed.mode = Editor::Mode::Objects;
      if (ui.selectable("Link objects", ed.mode == Editor::Mode::Link)) ed.mode = Editor::Mode::Link;
      ui.separator();
    }
    if (ed.stage && ed.mode == Editor::Mode::Tiles) {
      ui.label(ed.brush_tile.empty() ? String("Brush: erase") : String::format("Brush: %s", ed.brush_tile.c_str()));
      if (ui.selectable("(erase)", ed.brush_tile.empty())) ed.brush_tile = String();
      // The theme's tiles, as a grid of thumbnails.
      const i32 cell = 64, per_row = 4;
      i32 col = 0;
      Rectangle row;
      for (Tile* t : ed.stage->stage_data().tiles()) {
        if (!t->sprite() || !(t->valid_themes == ThemeType::All || t->valid_themes == Levels::current_theme)) continue;
        if (col == 0) row = ui.reserve((f32)cell);
        Rectangle r(row.x + col * (cell + 4), row.y, cell, cell);
        bool sel = ed.brush_tile == t->tile_id.view();
        if (sel || ui.hovered_rect(r)) ui.fill(r, sel ? Color(70, 110, 170, 255) : Color(60, 66, 84, 255));
        const Sprite* s = t->sprite();  // tiles share sprites: each is one frame of its set
        u32 fi = (u32)t->current_frame < s->frames.size() ? (u32)t->current_frame : 0;
        const Rectangle& fr = s->frames[fi].rect;
        f32 k = (f32)(cell - 6) / (f32)(fr.width > fr.height ? fr.width : fr.height);
        Rectangle dst(r.x + 3, r.y + 3, (i32)(fr.width * k), (i32)(fr.height * k));
        s->draw(*services().sprite_batch, fr, dst, Color::white());
        if (ui.clicked(r)) ed.brush_tile = t->tile_id;
        col = (col + 1) % per_row;
      }
    } else if (ed.stage && ed.mode == Editor::Mode::Objects) {
      ui.label("Click the board to place:");
      for (const Ref<StageObject>& o : ed.stage->stage_data().objects())
        if (ui.selectable(o->id, ed.brush_object == o->id.view())) ed.brush_object = o->id;
    } else if (ed.stage) {
      if (Record* r = ed.object_record(ed.selected_uid)) {
        ui.label(String::format("Object %s", r->get_string("id").c_str()), Color(255, 200, 40, 255));
        for (Field& f : r->fields) {
          String value = legacy::to_string(f.value);
          if (ui.field(f.name, value, !editable(f.value.type))) {
            if (set_field(f, value)) {
              ed.changed();
              ed.rebuild(false);
            } else {
              ed.status = String::format("'%s' is not a valid %s", value.c_str(), f.name.c_str());
            }
          }
        }
        if (ui.button("Delete object (Del)")) ed.delete_selected();
      } else {
        // The stage's own fields: goal, snails, times, light, start-up camera...
        ui.label("Stage (click an object to edit it)", Color(255, 200, 40, 255));
        edit_fields(ui, ed, ed.doc, true);
        // Medal criteria, layers and tools: the stage's child records.
        for (Record& c : ed.doc.children) {
          if (c.name == StrView("Objects") || c.name == StrView("Board")) continue;
          ui.separator();
          ui.label(c.name, Color(255, 200, 40, 255));
          edit_fields(ui, ed, c, false);
          for (u32 i = 0; i < c.children.size(); ++i) {
            ui.label(String::format("%s %u", c.children[i].name.c_str(), i + 1), Color(170, 180, 200, 255));
            edit_fields(ui, ed, c.children[i], false);
          }
        }
      }
    } else {
      ui.label("Open a stage from the list.");
    }
    ui.end_panel();
    if (!ed.status.empty()) {
      Rectangle bar(left_panel.right(), (i32)H - 26, right_panel.x - left_panel.right(), 26);
      ui.fill(bar, Color(0, 0, 0, 170));
      ui.text(ed.status, Vector2((f32)bar.x + 6, (f32)bar.y + 1), Color(220, 220, 220, 255));
    }
    ui.end();
    if (shot && frame == frames - 1) {
      Array<u8> px;
      u32 w = 0, h = 0;
      Image img;
      if (dev.read_pixels(px, w, h)) {
        img.width = w;
        img.height = h;
        img.rgba = move(px);
        Array<u8> png;
        png_encode(img, png);
        file_write_atomic(shot, png.data(), png.size());
      }
    }
    dev.end_frame();
  }
  if (save_to && ed.stage) {
    ed.path = String(save_to);
    ed.save();
    ed.dirty = false;
  }
  if (ed.dirty) {  // never overwrite the source unasked: keep the work next to it
    String keep = ed.path;
    ed.path = String::format("%s.autosave", keep.c_str());
    if (ed.save()) printf("unsaved changes written to %s\n", ed.path.c_str());
  }
  return 0;
}

int main(int argc, char** argv) {
  int rc = run_editor(argc, argv);
  plat::shutdown();
  return rc;
}
