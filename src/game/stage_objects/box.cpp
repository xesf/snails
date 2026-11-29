#include "stage_objects/box.h"

#include "consts.h"
#include "game_services.h"
#include "player/achievements.h"
#include "player/achievements_type.h"
#include "resources/resource_manager.h"
#include "stage_objects/moving_object.h"
#include "stage_objects/snail.h"
#include "stages/levels.h"
#include "stages/stage.h"
#include "stages/stage_data.h"

namespace snails {

// --- TileObject --------------------------------------------------------------------------------------

void TileObject::copy(const StageObject& other) {
  StageObject::copy(other);
  tile_id_ = static_cast<const TileObject&>(other).tile_id_;
}

void TileObject::initialize() {
  StageObject::initialize();
  if (!tile_id_.empty()) {  // empty when loaded from a stage file, not from StageData
    tile_ = Levels::current()->stage_data()->tile(tile_id_);
    if (tile_) set_blend_color(tile_->blend_color());
  }
}

void TileObject::init_from_record(const Record& r) {
  StageObject::init_from_record(r);
  tile_id_ = r.get_string("tileId", tile_id_);
}


// --- Box ---------------------------------------------------------------------------------------------

Box* Box::create_and_deploy(BoxType type, Vector2 position) {
  const char* id = nullptr;
  switch (type) {
    case BoxType::WoodBox: id = Box::ID; break;
    case BoxType::MetalBox: id = Copper::ID; break;
    case BoxType::DynamiteBoxTriggered: id = "DYNAMITE_BOX_TRIGGERED"; break;
    case BoxType::DynamiteBox: id = "DYNAMITE_BOX"; break;
  }
  Stage* st = Stage::current();
  Ref<StageObject> obj = st->stage_data().object(id);
  Box* box = obj ? static_cast<Box*>(obj.get()) : nullptr;
  if (!box) return nullptr;
  box->set_position(position);
  box->snap_it();
  box->update_bounding_box();
  st->add_object_in_runtime(obj);
  st->board().set_tile_at(nullptr, box->board_x(), box->board_y());  // Tile.Empty()
  box->box_deployed();
  return box;
}

void Box::box_deployed() {
  if (sample_box_drop_) sample_box_drop_->play();
}

void Box::copy(const StageObject& other) {
  TileObject::copy(other);
  const Box& b = static_cast<const Box&>(other);
  autodeploy_on_last_frame_ = b.autodeploy_on_last_frame_;
  idle_sprite_resource_ = b.idle_sprite_resource_;
}

void Box::load_content() {
  TileObject::load_content();
  if (!idle_sprite_resource_.empty()) idle_sprite_ = services().resources->sprite(idle_sprite_resource_, CACHE_TEMPORARY);
  sample_box_drop_ = services().resources->sample(audio_tags::BOX_DROP, CACHE_TEMPORARY);
}

void Box::initialize() {
  TileObject::initialize();
  deploy_status_ = BoxDeployStatus::Deploying;
  objects_to_switch_.clear();
}

void Box::add_tile_with_paths() {
  Board& board = Stage::current()->board();
  tile_cell_ = board.set_tile_at_without_paths(tile_, board_x(), board_y());
  Array<Ref<PathSegment>> segs;
  for (const Ref<PathSegment>& s : tile_cell_->segments)
    if (s) segs.push(s);
  board.add_path_segments(segs);
  board.remove_coincident_path_segments();
}

void Box::box_deployed(bool add_tile, bool add_paths, bool check_collisions) {
  if (add_tile) {
    if (add_paths) {
      add_tile_with_paths();
    } else {
      tile_cell_ = Stage::current()->board().set_tile_at_without_paths(tile_, board_x(), board_y());
    }
  }
  if (check_collisions && quadtree) {
    quadtree->do_collisions(this, Stage::QUADTREE_SNAIL_LIST_IDX);
    quadtree->do_collisions(this, Stage::QUADTREE_STAGEOBJ_LIST_IDX);
  }
  deploy_status_ = BoxDeployStatus::Deployed;
}

void Box::on_collide(QuadtreeContainable& obj, i32 list_idx) {
  StageObject* o = static_cast<StageObject*>(&obj);
  if (list_idx == Stage::QUADTREE_SNAIL_LIST_IDX) {
    Snail* snail = o->as_snail();
    if (!snail) return;
    snail->kill_by_crate();
    if (!snail->is_evil_snail()) count_snails_dead_by_box_++;  // for the achievement
    if (count_snails_dead_by_box_ >= KILL_50_WITH_A_SINGLE_BOX_QUANTITY)
      if (AchievementsManager* am = services().achievements) am->notify(achievements_type::Kill20SnailsWithASingleBox);
  } else if (MovingObject* m = o->as_moving_object()) {
    if (m->can_die_with_crates()) m->kill_by_crate();
  }
}

void Box::on_last_frame() {
  if (deploy_status_ == BoxDeployStatus::Deploying && autodeploy_on_last_frame_) {
    add_tile_with_paths();
    if (quadtree) {
      quadtree->do_collisions(this, Stage::QUADTREE_SNAIL_LIST_IDX);
      quadtree->do_collisions(this, Stage::QUADTREE_STAGEOBJ_LIST_IDX);
    }
    Stage::current()->remove_object(this);
    deploy_status_ = BoxDeployStatus::Deployed;
    switch_objects();
  }
}

void Box::switch_objects() {
  for (StageObject* o : objects_to_switch_)
    if (Switchable* s = o->as_switchable()) s->switch_on();
}

void Box::set_sprite_when_idle() {
  set_sprite(idle_sprite_);
  current_frame = 0;
}

void Box::init_from_record(const Record& r) {
  TileObject::init_from_record(r);
  autodeploy_on_last_frame_ = r.get_bool("autodeployOnLastFrame", autodeploy_on_last_frame_);
  idle_sprite_resource_ = r.get_string("idleSpriteRes", idle_sprite_resource_);
}

// --- Copper ------------------------------------------------------------------------------------------

void Copper::on_last_frame() {
  Stage::current()->board().set_tile_at(tile_, board_x(), board_y());
  if (quadtree) {
    quadtree->do_collisions(this, Stage::QUADTREE_SNAIL_LIST_IDX);
    quadtree->do_collisions(this, Stage::QUADTREE_STAGEOBJ_LIST_IDX);
  }
  Stage::current()->remove_object(this);
  switch_objects();
}

}  // namespace snails
