#pragma once
// Port of SnailsEngine/Stages/StageData.cs: the templates every stage of a theme draws from (tiles,
// objects, tools, layers, light sources, tile fragments), read from "stages/stagedata".
// Maps keep the order of the data, as the original's Dictionary enumeration did.
// Light sources are kept as records until LightSource is ported; tools not ported yet have no template.

#include "stages/background_layer.h"
#include "stages/board.h"
#include "stages/stage_object.h"


namespace snails {

class ToolObject;

class StageData {
 public:
  StageData() = default;
  ~StageData();
  StageData(const StageData&) = delete;
  StageData& operator=(const StageData&) = delete;

  void init_from_record(const Record& r);
  void load_content(ThemeType theme);

  bool contains_tile(StrView id) const { return id.len && tile_index_.find(id) != nullptr; }
  const Tile* tile(StrView id) const;  // the original threw for an unknown id
  const Tile* tile_by_style(i32 style, WalkFlags flags) const;
  const Tile* tile_matching_walk_flags(i32 style, WalkFlags flags) const;
  Ref<StageObject> object_no_initialize(StrView id) const;
  Ref<StageObject> object(StrView id) const;  // clone, LoadContent, Initialize
  const Record* tool_record(StrView id) const;
  const ToolObject* tool(StrView id) const;  // GetTool; null for tools not ported yet
  const Record* light_source_record(StrView id) const;
  Ref<SnailsBackgroundLayer> layer(StrView id) const;
  const Sprite* fragment_sprite(i32 style) const { return fragments_.fragment_sprite(style); }
  const Array<Tile*>& tiles() const { return tiles_; }
  const Array<Ref<StageObject>>& objects() const { return objects_; }  // the templates (the editor's toolbox)

 private:
  Array<Tile*> tiles_;
  StrMap<i32> tile_index_;
  Array<Ref<StageObject>> objects_;
  StrMap<i32> object_index_;
  Array<const Record*> tools_, lights_;
  StrMap<i32> tool_index_, light_index_;
  Array<ToolObject*> tool_objects_;  // parallel to tools_
  Array<Ref<SnailsBackgroundLayer>> layers_;
  StrMap<i32> layer_index_;
  TileFragments fragments_;
  Array<const Tile*> tiles_by_style_;  // [style * 256 + flags]
  i32 style_count_ = 0;
};

}  // namespace snails
