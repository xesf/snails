#pragma once
// Port of SnailsEngine/StageObjects: TileObject, Box and Copper. A box drops into a board cell; on its
// last frame it turns into the cell's tile and leaves the stage.

#include "stages/stage_object.h"

namespace snails {

class TileObject : public StageObject {
 public:
  explicit TileObject(StageObjectType type) : StageObject(type) {}
  TileObject* as_tile_object() override { return this; }
  void copy(const StageObject& other) override;
  void initialize() override;
  void init_from_record(const Record& r) override;

 protected:
  String tile_id_;
  const Tile* tile_ = nullptr;
};

class Box : public TileObject {
 public:
  enum class BoxType : u8 { WoodBox, MetalBox, DynamiteBox, DynamiteBoxTriggered };
  static constexpr const char* ID = "BOX";

  Box() : Box(StageObjectType::Box) {}
  explicit Box(StageObjectType type) : TileObject(type) {}
  static Box* create_and_deploy(BoxType type, Vector2 position);
  virtual Box* as_box() { return this; }
  void box_deployed();  // BoxDeployed(): the drop sound
  void add_switchable_object(StageObject* obj) { objects_to_switch_.push(obj); }  // ISwitchable; the stage keeps it alive
  void copy(const StageObject& other) override;
  void load_content() override;
  void initialize() override;
  void on_collide(QuadtreeContainable& obj, i32 list_idx) override;
  void on_last_frame() override;
  void init_from_record(const Record& r) override;

 protected:
  enum class BoxDeployStatus : u8 { Deploying, Deployed };
  virtual void box_deployed(bool add_tile, bool add_paths, bool check_collisions);
  void add_tile_with_paths();
  void set_sprite_when_idle();
  void switch_objects();
  BoxDeployStatus deploy_status_ = BoxDeployStatus::Deploying;
  TileCell* tile_cell_ = nullptr;

 private:
  bool autodeploy_on_last_frame_ = true;
  Array<StageObject*> objects_to_switch_;
  const Sprite* idle_sprite_ = nullptr;
  String idle_sprite_resource_;
  i32 count_snails_dead_by_box_ = 0;
  Ref<Sample> sample_box_drop_;
};

class Copper : public Box {
 public:
  static constexpr const char* ID = "COPPER";
  Copper() : Box(StageObjectType::Copper) {}
  void on_last_frame() override;
};

}  // namespace snails
