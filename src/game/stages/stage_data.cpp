#include "stages/stage_data.h"

#include "tool_objects/tool_object.h"

#include "core/log.h"
#include "resources/resource_manager.h"
#include "stage_objects/stage_object_factory.h"
#include "stages/levels.h"

namespace snails {

StageData::~StageData() {
  for (Tile* t : tiles_) delete t;
  for (ToolObject* t : tool_objects_) delete t;
}

template <typename T>
static void index_set(StrMap<i32>& index, Array<T>& items, StrView key, T item) {
  if (i32* i = index.find(key)) {
    items[(u32)*i] = item;  // Dictionary[key] = value replaces in place
  } else {
    index.set(key, (i32)items.size());
    items.push(item);
  }
}

void StageData::init_from_record(const Record& r) {
  Array<const Record*> list;
  r.select("Layers\\Layer", list);
  for (const Record* lr : list) {
    Ref<SnailsBackgroundLayer> l = make_ref<SnailsBackgroundLayer>();
    l->init_from_record(*lr);
    if (layer_index_.find(l->layer_id)) BRAIN_LOG_ERROR("duplicate layer '%s'", l->layer_id.c_str());  // Add threw
    else index_set(layer_index_, layers_, l->layer_id, l);
  }
  i32 max_style = 0;
  r.select("Tiles\\Tile", list);
  for (const Record* tr : list) {
    Tile* t = new Tile();
    t->init_from_record(*tr);
    if (i32* i = tile_index_.find(t->id)) {
      delete tiles_[(u32)*i];
      tiles_[(u32)*i] = t;
    } else {
      tile_index_.set(t->id, (i32)tiles_.size());
      tiles_.push(t);
    }
    if (t->style_group_id > max_style) max_style = t->style_group_id;
  }
  r.select("Objects\\Object", list);
  for (const Record* orec : list) {
    StageObjectType type = parse_stage_object_type(orec->get_string("type"));
    Ref<StageObject> o = stage_object_factory::create(type);
    o->init_from_record(*orec);
    index_set(object_index_, objects_, o->id, o);
  }
  r.select("Tools\\Tool", list);
  for (const Record* tr : list) {
    ToolObject* tool = ToolObject::create(parse_tool_object_type(tr->get_string("type")));
    if (tool) tool->init_from_record(*tr);
    if (i32* i = tool_index_.find(tr->get_string("id"))) {
      delete tool_objects_[(u32)*i];
      tool_objects_[(u32)*i] = tool;
    } else {
      tool_objects_.push(tool);
    }
    index_set(tool_index_, tools_, tr->get_string("id"), tr);
  }
  r.select("LightSources\\LightSource", list);
  for (const Record* lr : list) index_set(light_index_, lights_, lr->get_string("id"), lr);
  if (const Record* frag = r.select_record("TileFragments")) fragments_.init_from_record(*frag);
  style_count_ = max_style + 1;
  tiles_by_style_.clear();
  tiles_by_style_.resize((u32)(style_count_ * 256));
  for (u32 i = 0; i < tiles_by_style_.size(); ++i) tiles_by_style_[i] = nullptr;
  for (Tile* t : tiles_)
    if ((t->walk_flags & 0xFF) == t->walk_flags) tiles_by_style_[(u32)(t->style_group_id * 256) + t->walk_flags] = t;
}

static bool contains(StrView s, StrView token) {
  for (u32 i = 0; i + token.len <= s.len; ++i)
    if (s.sub(i, token.len) == token) return true;
  return false;
}

static String replace_theme(StrView s, ThemeType theme) {
  String out;
  StrView token("%THEME%");
  for (u32 i = 0; i < s.len;) {
    if (i + token.len <= s.len && s.sub(i, token.len) == token) {
      out.append(theme_type_name(theme));
      i += token.len;
    } else {
      out.append(s.sub(i, 1));
      ++i;
    }
  }
  return out;
}

void StageData::load_content(ThemeType theme) {
  for (Tile* t : tiles_) {
    if (t->valid_themes == ThemeType::All || t->valid_themes == theme) {
      if (contains(t->resource_id, "%THEME%")) {
        t->resource_id = replace_theme(t->resource_id, theme);
        t->content_manager_id = resource_manager_ids::STAGE_THEME_RESOURCES;
      }
      t->load_content();
    }
  }
  for (const Ref<StageObject>& o : objects_) {
    StrView res = o->resource_id;
    if (contains(res, "%THEME%") || contains(res, "ThemeA") || contains(res, "ThemeB") || contains(res, "ThemeC") ||
        contains(res, "ThemeD")) {
      o->resource_id = replace_theme(o->resource_id, theme);
      o->content_manager_id = resource_manager_ids::STAGE_THEME_RESOURCES;
    }
    if (o->preload()) o->load_content();
  }
  for (ToolObject* t : tool_objects_)
    if (t) t->load_content();
  fragments_.load_content();
}

const Tile* StageData::tile(StrView id) const {
  const i32* i = id.len ? tile_index_.find(id) : nullptr;
  if (!i) {
    BRAIN_LOG_ERROR("Tile cannot be retrieved. Tile with id [%.*s] does not exist.", (int)id.len, id.ptr);
    return nullptr;
  }
  return tiles_[(u32)*i];
}

const Tile* StageData::tile_by_style(i32 style, WalkFlags flags) const {
  if (style < 0 || style >= style_count_ || flags > 0xFF) return nullptr;
  return tiles_by_style_[(u32)(style * 256) + flags];
}

const Tile* StageData::tile_matching_walk_flags(i32 style, WalkFlags flags) const {
  if (const Tile* t = tile_by_style(style, flags)) return t;
  return tile_by_style(style, walk_flags::All);
}

Ref<StageObject> StageData::object_no_initialize(StrView id) const {
  const i32* i = object_index_.find(id);
  if (!i) {
    BRAIN_LOG_ERROR("Object with id [%.*s] not found on StageData", (int)id.len, id.ptr);
    return Ref<StageObject>();
  }
  return objects_[(u32)*i]->clone();
}

Ref<StageObject> StageData::object(StrView id) const {
  Ref<StageObject> o = object_no_initialize(id);
  if (o) {
    o->load_content();  // new resource instances for each object
    o->initialize();
  }
  return o;
}

const ToolObject* StageData::tool(StrView id) const {
  const i32* i = tool_index_.find(id);
  return i ? tool_objects_[(u32)*i] : nullptr;
}

const Record* StageData::tool_record(StrView id) const {
  const i32* i = tool_index_.find(id);
  return i ? tools_[(u32)*i] : nullptr;
}

const Record* StageData::light_source_record(StrView id) const {
  const i32* i = light_index_.find(id);
  return i ? lights_[(u32)*i] : nullptr;
}

Ref<SnailsBackgroundLayer> StageData::layer(StrView id) const {
  const i32* i = layer_index_.find(id);
  return i ? layers_[(u32)*i]->clone() : Ref<SnailsBackgroundLayer>();
}

}  // namespace snails
