#include "tool_objects/tool_object.h"

#include <strings.h>

#include "configuration/game_settings.h"
#include "consts.h"
#include "resources/resource_manager.h"
#include "snails_game.h"
#include "stage_objects/box.h"
#include "stage_objects/explosion.h"
#include "stage_objects/salt_trampoline_pickable.h"
#include "stages/gameplay_input.h"
#include "stages/levels.h"
#include "stages/stage.h"
#include "stages/stage_data.h"
#include "ui/screen.h"

namespace snails {

static ResourceManager& rm() { return *services().resources; }

ToolObjectType parse_tool_object_type(StrView name, ToolObjectType def) {
  static const char* names[] = {"Box", "Salt", "Vitamin", "Trampoline", "Copper", "Dynamite", "Apple", "DynamiteBox",
                                "DynamiteBoxTriggered", "DirectionalBoxCW", "DirectionalBoxCCW", "EndMission"};
  for (i32 i = 0; i < (i32)(sizeof(names) / sizeof(names[0])); ++i)
    if (strlen(names[i]) == name.len && strncasecmp(names[i], name.ptr, name.len) == 0) return (ToolObjectType)i;
  if (name.len == 4 && strncasecmp("None", name.ptr, 4) == 0) return ToolObjectType::None;
  return def;
}

const char* ToolObject::tool_type_to_string(ToolObjectType t) {
  switch (t) {
    case ToolObjectType::Apple: return "TOOL_APPLE";
    case ToolObjectType::Box: return ToolBox::ID;
    case ToolObjectType::Copper: return "TOOL_COPPER";
    case ToolObjectType::Dynamite: return "TOOL_DYNAMITE";
    case ToolObjectType::Vitamin: return "TOOL_VITAMIN";
    case ToolObjectType::Salt: return "TOOL_SALT";
    case ToolObjectType::DynamiteBox: return "TOOL_DYNAMITE_BOX";
    case ToolObjectType::DynamiteBoxTriggered: return "TOOL_DYNAMITE_BOX_TRIGGERED";
    case ToolObjectType::Trampoline: return "TOOL_TRAMPOLINE";
    case ToolObjectType::DirectionalBoxCW: return "TOOL_DIRECTIONAL_BOX_CW";
    case ToolObjectType::DirectionalBoxCCW: return "TOOL_DIRECTIONAL_BOX_CCW";
    default: return "";  // the original threw
  }
}

// --- ToolObject --------------------------------------------------------------------------------------

ToolObject::ToolObject(ToolObjectType t) : type(t) {
  layer_depth_ = ICON_LAYER_DEPTH;
  shortcut_frame_idx_ = (i32)t;
}

ToolObject* ToolObject::create(ToolObjectType t) {
  switch (t) {
    case ToolObjectType::Box: return new ToolBox();
    case ToolObjectType::Copper:  // ToolCopper
    case ToolObjectType::DynamiteBox:
    case ToolObjectType::DynamiteBoxTriggered:
    case ToolObjectType::DirectionalBoxCW:
    case ToolObjectType::DirectionalBoxCCW: return new ToolCrate(t);
    case ToolObjectType::Salt: return new ToolSalt();
    case ToolObjectType::Vitamin: return new ToolDropObject(t, "VITAMIN");
    case ToolObjectType::Apple: return new ToolDropObject(t, "APPLE");
    case ToolObjectType::Dynamite: return new ToolDynamite();
    case ToolObjectType::Trampoline: return new ToolTrampoline();
    default: return nullptr;  // EndMission was never a toolbox tool
  }
}

ToolObject* ToolObject::clone() const {
  ToolObject* t = create(type);  // a copy of the same class (ToolDropObject keeps its object id)
  if (t) t->copy(*this);
  return t;
}

void ToolObject::copy(const ToolObject& o) {
  Object2D::copy_from(o);
  sprite_out_of_stock_ = o.sprite_out_of_stock_;
  sprite_out_of_stock_cross_ = o.sprite_out_of_stock_cross_;
  sprite_when_selected_ = o.sprite_when_selected_;
  sprite_when_unselected_ = o.sprite_when_unselected_;
  icon_sprite = o.icon_sprite;
  set_sprite(o.sprite());
  type = o.type;
  object_id = o.object_id;
  set_quantity(o.quantity_);
  font = o.font;
  snap_it = o.snap_it;
  object_sprite = o.object_sprite;
  sprite_shortcut_keys_ = o.sprite_shortcut_keys_;
  tool_selection_ = o.tool_selection_;
  allow_on_paths_ = o.allow_on_paths_;
  shortcut_key_ = o.shortcut_key_;
  set_blend_color(o.blend_color());
  on_use_sound_res_ = o.on_use_sound_res_;
  tool_use_sound_ = o.tool_use_sound_;
}

void ToolObject::set_quantity(i32 v) {
  quantity_ = v;
  quantity_string_ = String::format("%d", v);
  if (quantity_ <= 0 && with_quantity_) set_sprite(sprite_out_of_stock_);
  else set_sprite(selected_ ? sprite_when_selected_ : sprite_when_unselected_);
}

void ToolObject::set_selected(bool v) {
  selected_ = v;
  if (quantity_ == 0 && with_quantity_) set_sprite(sprite_out_of_stock_);
  else set_sprite(selected_ ? sprite_when_selected_ : sprite_when_unselected_);
}

void ToolObject::on_select() {
  if (tool_selection_ && !tool_selection_->is_playing()) tool_selection_->play();
}

void ToolObject::load_content() {
  icon_sprite = rm().sprite(resource_id, sprite_id, CACHE_TEMPORARY);
  Ref<StageObject> obj = Levels::current()->stage_data()->object(object_id);
  if (obj) {
    set_blend_color(obj->blend_color());
    object_sprite = rm().sprite(obj->resource_id, obj->sprite_id, CACHE_TEMPORARY);
  }
  sprite_when_unselected_ = rm().sprite("spriteset/StageHUD", "ToolIcon", CACHE_TEMPORARY);
  sprite_out_of_stock_ = rm().sprite("spriteset/StageHUD", "ToolIconOutOfStock", CACHE_TEMPORARY);
  sprite_out_of_stock_cross_ = rm().sprite("spriteset/StageHUD", "ToolIconOutOfStockCross", CACHE_TEMPORARY);
  sprite_when_selected_ = rm().sprite("spriteset/StageHUD", "ToolIconSelected", CACHE_TEMPORARY);
  sprite_shortcut_keys_ = rm().sprite("spriteset/StageHUD", "ShortcutKeys", CACHE_TEMPORARY);
  font = rm().text_font("fonts/notebook-medium", CACHE_STATIC);
  tool_selection_ = rm().sample(audio_tags::TOOL_SELECTION, CACHE_TEMPORARY);
  if (!on_use_sound_res_.empty()) tool_use_sound_ = rm().sample(on_use_sound_res_, CACHE_TEMPORARY);
  set_quantity(quantity_);  // the sprite for the current quantity, now that it is loaded
}

void ToolObject::draw() {
  SpriteBatch& sb = Stage::current()->sprite_batch();
  if (sprite()) sprite()->draw(sb, position());
  if (icon_sprite) icon_sprite->draw(sb, icon_position_);
  if (font) font->draw(sb, quantity_string_, quantity_position_, Vector2(1, 1), Color{0, 0, 255, 255});
  if (quantity_ <= 0) {
    if (sprite_out_of_stock_cross_) sprite_out_of_stock_cross_->draw(sb, position());
  } else if (settings().with_tool_selection_shortcut_keys && sprite_shortcut_keys_) {
    sprite_shortcut_keys_->draw(sb, shortcut_key_position_, shortcut_frame_idx_);
  }
}

void ToolObject::set_tool_position(Vector2 pos) {
  set_position(pos);
  icon_position_ = pos + Vector2(45, 9);
  quantity_position_ = pos + Vector2(20, 15);
  if (settings().with_tool_selection_shortcut_keys && sprite_when_selected_ && sprite_shortcut_keys_)
    shortcut_key_position_ = pos + Vector2(0, (f32)(sprite_when_selected_->height - sprite_shortcut_keys_->height));
  selection_frame = BoundingSquare(position(), width(), height());
}

bool ToolObject::is_valid_at_position(Vector2 p) {
  if (quantity_ <= 0 && with_quantity_) return false;
  Board& board = Stage::current()->board();
  if (p.x < 0 || p.y < 0 || p.x >= (f32)board.width() || p.y >= (f32)board.height()) return false;
  if (snap_it) return true;
  BoundingSquare bb = transform_bb(p);
  if (!board.bounding_box().contains(bb)) return false;
  if (!board.tile_at(bb.upper_left) && !board.tile_at(bb.upper_right) && !board.tile_at(bb.lower_left) &&
      !board.tile_at(bb.lower_right))
    return true;  // no tile in any corner
  if (allow_on_paths_) {
    Array<QuadtreeContainable*> paths;
    board.quadtree().colliding_objects(bb, Stage::QUADTREE_PATH_LIST_IDX, paths);
    if (!paths.empty()) return true;  // the collision resolution solves it later
  }
  return false;
}

void ToolObject::action(Vector2) {
  if (tool_use_sound_) tool_use_sound_->play();
  set_quantity(quantity_ - 1);
  if (quantity_ <= 0) {
    set_quantity(0);
    set_selected(false);
  }
}

void ToolObject::draw_cursor(Vector2 position, bool) {
  if (object_sprite) object_sprite->draw(Stage::current()->sprite_batch(), position, 0, 0, SPRITE_NONE, Color::white());
}

void ToolObject::set_cursor_on_board(bool enabled) {
  if (Cursor* c = services().cursor) c->set_cursor(enabled ? game_cursors::Default : game_cursors::Forbidden);
}

bool ToolObject::is_tool_shortcut_pressed() const {
  if (shortcut_key_ == gameplay_buttons::None) return false;
  GameplayInput* in = Stage::current()->input();
  return in && in->is(shortcut_key_);
}

BoardPathNode* ToolObject::nearest_clicked_path(const BoundingSquare& bs, Vector2 click) const {
  Array<QuadtreeContainable*> paths;
  Stage::current()->board().quadtree().colliding_objects(bs, Stage::QUADTREE_PATH_LIST_IDX, paths);
  if (paths.empty()) return nullptr;
  BoardPathNode* node = static_cast<BoardPathNode*>(paths[0]);
  if (paths.size() <= 1) return node;
  f32 distance = 0;
  for (QuadtreeContainable* c : paths) {
    BoardPathNode* n = static_cast<BoardPathNode*>(c);
    f32 p0 = (click - n->value->p0()).length_squared();
    f32 p1 = (click - n->value->p1()).length_squared();
    f32 dist = p0 < p1 ? p1 : p0;
    if (distance == 0 || distance > dist) {
      distance = dist;
      node = n;
    }
  }
  return node;
}

void ToolObject::init_from_record(const Record& r) {
  Object2D::init_from_record(r);
  type = parse_tool_object_type(r.get_string("type"), type);
  object_id = r.get_string("objectId", object_id);
  set_quantity(r.get_int("quantity", quantity_));
  snap_it = r.get_bool("snapIt", snap_it);
  allow_on_paths_ = r.get_bool("allowOnPaths", allow_on_paths_);
  if (r.has("gamePlayButtonShortkey")) shortcut_key_ = parse_gameplay_button(r.get_string("gamePlayButtonShortkey"));
  if (r.has("onUseSoundRes")) on_use_sound_res_ = r.get_string("onUseSoundRes");
}

// --- ToolCrate ---------------------------------------------------------------------------------------

ToolCrate::ToolCrate(ToolObjectType t) : ToolObject(t) {
  switch (t) {
    case ToolObjectType::Box: crate_object_id_ = Box::ID; break;
    case ToolObjectType::Copper: crate_object_id_ = Copper::ID; break;
    case ToolObjectType::DynamiteBox: crate_object_id_ = "DYNAMITE_BOX"; break;
    case ToolObjectType::DynamiteBoxTriggered: crate_object_id_ = "DYNAMITE_BOX_TRIGGERED"; break;
    case ToolObjectType::DirectionalBoxCW: crate_object_id_ = "DIRECTIONAL_BOX_CW"; break;
    case ToolObjectType::DirectionalBoxCCW: crate_object_id_ = "DIRECTIONAL_BOX_CCW"; break;
    default: break;  // the original threw
  }
}

void ToolCrate::action(Vector2 position) {
  ToolObject::action(position);
  Stage* st = Stage::current();
  Ref<StageObject> obj = st->stage_data().object(crate_object_id_);
  if (!obj) return;
  obj->set_position(position);
  obj->snap_it();
  obj->update_bounding_box();
  st->add_object_in_runtime(obj);
  if (TileObject* to = obj->as_tile_object()) static_cast<Box*>(to)->box_deployed();
}

bool ToolCrate::is_valid_at_position(Vector2 position) {
  if (!ToolObject::is_valid_at_position(position)) return false;
  Stage* st = Stage::current();
  Board& board = st->board();
  TileCellCoords c = board.coords_from_position(position);
  i32 x = c.col_index, y = c.row_index;
  BoundingSquare bs(Vector2((f32)(x * Stage::TILE_WIDTH + 2), (f32)(y * Stage::TILE_HEIGHT + 2)), Stage::TILE_WIDTH - 4,
                    Stage::TILE_HEIGHT - 4);
  for (const Ref<StageObject>& o : st->objects)
    if (!o->crate_tool_is_valid(bs)) return false;
  if (board.tile_at(y, x)) return false;
  if (x > 0 && board.tile_at(y, x - 1)) return true;
  if (x + 1 < board.columns() && board.tile_at(y, x + 1)) return true;
  if (y + 1 < board.rows() && board.tile_at(y + 1, x)) return true;
  if (y > 0 && board.tile_at(y - 1, x)) return true;
  return false;
}

// --- ToolSalt ----------------------------------------------------------------------------------------

void ToolSalt::load_content() {
  ToolObject::load_content();
  object_sprite = rm().sprite("spriteset/player-cursor", "SaltCursor", CACHE_STATIC);
  hot_spot_sprite_ = rm().sprite(resource_id, "SaltCursorHotSpot", CACHE_TEMPORARY);
  if (object_sprite) bs_hot_spot_ = object_sprite->bounding_box();
  hot_spot_rotation_ = 0;
}

void ToolSalt::action(Vector2 position) {
  ToolObject::action(position);
  BoundingSquare bs = hot_spot(position.x, position.y);
  BoardPathNode* node = nearest_clicked_path(bs, position);
  if (!node) return;
  const PathSegment& seg = *node->value;
  f32 cx = bs.left() + bs.width() / 2, cy = bs.top() + bs.height() / 2;
  f32 px = 0, py = 0;
  Salt::SaltPosition pos = Salt::SaltPosition::None;
  switch (seg.wall_type()) {
    case PathSegment::SegmentType::Floor: px = cx, py = seg.p0().y, pos = Salt::SaltPosition::Floor; break;
    case PathSegment::SegmentType::LeftWall: px = seg.p0().x, py = cy, pos = Salt::SaltPosition::Left; break;
    case PathSegment::SegmentType::RightWall: px = seg.p0().x, py = cy, pos = Salt::SaltPosition::Right; break;
    case PathSegment::SegmentType::Ceiling: px = cx, py = seg.p0().y, pos = Salt::SaltPosition::Ceiling; break;
    default: return;
  }
  Ref<StageObject> obj = Stage::current()->stage_data().object(Salt::ID);
  if (!obj || obj->type() != StageObjectType::Salt) return;
  static_cast<Salt*>(obj.get())->place_on_path(px, py, pos, node);
  Stage::current()->add_object_in_runtime(obj);
}

bool ToolSalt::is_valid_at_position(Vector2 position) {
  Array<QuadtreeContainable*> paths;
  Stage::current()->board().quadtree().colliding_objects(hot_spot(position.x, position.y), Stage::QUADTREE_PATH_LIST_IDX, paths);
  return !paths.empty();
}

void ToolSalt::draw_cursor(Vector2 position, bool enabled) {
  if (!enabled || !hot_spot_sprite_) return;
  Vector2 c(bs_hot_spot_.left() + bs_hot_spot_.width() / 2, bs_hot_spot_.top() + bs_hot_spot_.height() / 2);
  hot_spot_sprite_->draw(Stage::current()->sprite_batch(), position + c, 0, hot_spot_rotation_);
}

void ToolSalt::set_cursor_on_board(bool enabled) {
  if (Cursor* c = services().cursor) c->set_cursor(enabled ? game_cursors::Salt : game_cursors::SaltForbidden);
}

// --- ToolDropObject (ToolVitamin, ToolApple) -----------------------------------------------------------

void ToolDropObject::action(Vector2 position) {
  if (quantity() <= 0) return;
  ToolObject::action(position);
  Ref<StageObject> obj = Stage::current()->stage_data().object(object_);
  if (!obj) return;
  obj->set_position(position);
  obj->update_bounding_box();
  Stage::current()->add_object_in_runtime(obj);
}

// --- ToolDynamite ------------------------------------------------------------------------------------

void ToolDynamite::load_content() {
  ToolObject::load_content();
  hot_spot_sprite_ = rm().sprite("spriteset/dynamite/DynamiteRadius", CACHE_TEMPORARY);
  hot_spot_rotation_ = 0;
}

void ToolDynamite::action(Vector2 position) {
  if (quantity() <= 0) return;
  ToolObject::action(position);
  Ref<StageObject> obj = Stage::current()->stage_data().object(Dynamite::ID);
  if (!obj) return;
  obj->set_position(position);
  obj->update_bounding_box();
  Stage::current()->add_object_in_runtime(obj);
}

void ToolDynamite::on_select() {
  ToolObject::on_select();
  if (dynamite_) return;
  dynamite_ = Stage::current()->stage_data().object(Dynamite::ID);
  if (dynamite_ && dynamite_->type() == StageObjectType::Dynamite) static_cast<Dynamite*>(dynamite_.get())->extinguish();
}

void ToolDynamite::draw_cursor(Vector2 position, bool enabled) {
  if (dynamite_) {
    dynamite_->set_position(position);
    dynamite_->draw(false);
  }
  if (enabled && hot_spot_sprite_) hot_spot_sprite_->draw(Stage::current()->sprite_batch(), position, 0, hot_spot_rotation_);
}

// --- ToolTrampoline ----------------------------------------------------------------------------------

void ToolTrampoline::on_select() {
  ToolObject::on_select();
  trampoline_ = Stage::current()->stage_data().object(Trampoline::ID);
}

void ToolTrampoline::action(Vector2 position) {
  if (quantity() <= 0) return;
  ToolObject::action(position);
  Ref<StageObject> obj = Stage::current()->stage_data().object(Trampoline::ID);
  if (!obj) return;
  obj->set_position(position);
  obj->update_bounding_box();
  obj->initialize();
  Stage::current()->add_object_in_runtime(obj);
}

void ToolTrampoline::draw_cursor(Vector2 position, bool) {
  if (!trampoline_) return;
  trampoline_->set_position(position);
  trampoline_->draw(false);
}

}  // namespace snails
