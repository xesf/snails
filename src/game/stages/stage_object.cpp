#include "stages/stage_object.h"

#include <stdlib.h>

#include "configuration/game_settings.h"
#include "enum_parse.h"
#include "resources/resource_manager.h"
#include "snails_game.h"
#include "stage_objects/stage_object_factory.h"
#include "stages/stage.h"

namespace snails {

static const EnumName TYPE_NAMES[] = {
    {"None", 0}, {"Snail", 1}, {"StageEntrance", 2}, {"StageExit", 3}, {"Apple", 4}, {"Vitamin", 5}, {"SnailCounter", 6},
    {"Dynamite", 7}, {"Box", 8}, {"Copper", 9}, {"CollisionTester", 10}, {"WalkTester", 11}, {"Explosion", 12},
    {"Trampoline", 13}, {"Spikes", 14}, {"TriggerSwitch", 15}, {"TeleportEntrance", 16}, {"TeleportExit", 17},
    {"PickableObject", 18}, {"Prop", 19}, {"Fire", 20}, {"Salt", 21}, {"DynamiteBox", 22}, {"DynamiteBoxTriggered", 23},
    {"SnailSacrifice", 24}, {"SnailKing", 25}, {"PopUpBox", 26}, {"Lamp", 27}, {"FlameLight", 28}, {"Water", 29},
    {"Crystal", 30}, {"StageProp", 31}, {"InformationSign", 32}, {"SnailShell", 33}, {"FadeInOutBox", 34}, {"C4", 35},
    {"LaserBeam", 36}, {"LaserBeamMirror", 37}, {"ControllableLaserCannon", 38}, {"LaserBeamSwitch", 39}, {"Acid", 40},
    {"Lava", 41}, {"WaterBubble", 42}, {"LiquidPump", 43}, {"LiquidPipe", 44}, {"LiquidTap", 45}, {"EvilSnail", 46},
    {"FixedLaserCannon", 47}, {"DirectionalBox", 48}, {"TutorialSign", 49}, {"DynamiteBoxCounted", 50}, {"Slime", 51},
    {"Last", 51}};
static const EnumName STATIC_FLAG_NAMES[] = {
    {"None", 0x00}, {"CanFall", 0x01}, {"CanCollide", 0x02}, {"CanHoover", 0x04}, {"CanWalk", 0x08}, {"CanWalkOnWalls", 0x10},
    {"CanDieWithExplosions", 0x20}, {"CanDie", 0x40}, {"CanDieWithFire", 0x80}, {"CanDieWithAnyTypeOfExplosion", 0x100},
    {"CanDieWithCrates", 0x400}, {"IgnoreLiquidCollisions", 0x800}};
static const EnumName DYNAMIC_FLAG_NAMES[] = {
    {"None", 0x00}, {"IsVisible", 0x01}, {"IsVitaminized", 0x02}, {"IsFalling", 0x04}, {"IsDead", 0x08}, {"IsDisposed", 0x10},
    {"IsEating", 0x20}, {"IsUnderLiquid", 0x40}};

StageObjectType parse_stage_object_type(StrView name, StageObjectType def) { return parse_enum(name, TYPE_NAMES, true, def); }
const char* stage_object_type_name(StageObjectType t) {
  const char* n = enum_name((i64)t, TYPE_NAMES, sizeof(TYPE_NAMES) / sizeof(TYPE_NAMES[0]));
  return n ? n : "Object";
}

static PlayerProfile* profile() {
  SnailsGame* g = SnailsGame::instance();
  return g ? g->profiles().current_profile() : nullptr;
}

StageObject::StageObject() {
  static_flags = static_flags::None;
  dynamic_flags = dynamic_flags::IsVisible;
  sprite_draw_offset_ = Vector2();
  set_blend_color(Color::white());
  shadow_color_ = colors::IngameShadows;
  crate_collision_bb_idx_ = -1;
  auto_dispose_if_dead_on_animation_end_ = true;
  content_manager_id = CACHE_TEMPORARY;
}

StageObject::StageObject(StageObjectType type) : StageObject() {
  type_ = type;
  can_animate_ = true;
}

void StageObject::copy(const StageObject& o) {
  Object2D::copy_from(o);
  type_ = o.type_;
  static_flags = o.static_flags;
  dynamic_flags = o.dynamic_flags;
  draw_in_foreground = o.draw_in_foreground;
  ignore_path_collisions = o.ignore_path_collisions;
  can_animate_ = o.can_animate_;
  fading_out_ = o.fading_out_;
  set_blend_color(o.blend_color());
  crate_collision_bb_idx_ = o.crate_collision_bb_idx_;
  death_fire_sprite_res_ = o.death_fire_sprite_res_;
  project_when_killed_by_crate_ = o.project_when_killed_by_crate_;
  content_manager_id = o.content_manager_id;
  linked_objects.clear();  // the original iterated its own (new, empty) list here
}

Ref<StageObject> StageObject::clone() const {
  Ref<StageObject> obj = stage_object_factory::create(type_);
  obj->copy(*this);
  return obj;
}

bool StageObject::is_under_water() const { return in_liquid_ref_ && in_liquid_ref_->is_water(); }

bool StageObject::can_accept_cursor_interaction() const { return Stage::current()->state == Stage::StageState::Playing; }

Color StageObject::shadow_color() {
  if (color_changed_) {
    Vector4 vs = Stage::current()->shadow_color().to_vector4();
    Vector4 vc = blend_color().to_vector4();
    shadow_color_ = Color::from_vector4(Vector4(vs.x, vs.y, vs.z, vs.w * vc.w));
  }
  return shadow_color_;
}

void StageObject::set_rotation(f32 degrees) {
  if (rotation_ != degrees) {
    Object2D::set_rotation(degrees);
    rotation_z_matrix_ = Matrix::rotation_z(rotation_in_rad_);
  }
}

void StageObject::load_content() {
  ResourceManager& rm = *services().resources;
  if (!sprite_id.empty() && !resource_id.empty())  // null in the original; empty strings never occur in the data
    set_sprite(rm.sprite(String::format("%s/%s", resource_id.c_str(), sprite_id.c_str()), content_manager_id));
  if (can_die_with_fire()) death_fire_sprite_ = rm.sprite(death_fire_sprite_res_, CACHE_TEMPORARY);
  killed_by_fire_ = rm.sample(audio_tags::OBJECT_KILLED_FIRE, CACHE_TEMPORARY, this);
}

void StageObject::update_crate_collision_bounding_box() {
  if (crate_collision_bb_idx_ != -1) crate_collision_bb_ = transform_sprite_frame_bb(crate_collision_bb_idx_).to_bounding_square();
}

void StageObject::reposition_object_in_quadtree() {
  if (quadtree) Stage::current()->board().reposition_object_in_quadtree(this);
}

void StageObject::hide() {
  dynamic_flags &= ~dynamic_flags::IsVisible;
  sprite_animation_active = false;
}

void StageObject::show() {
  dynamic_flags |= dynamic_flags::IsVisible;
  sprite_animation_active = true;
}

void StageObject::update(const BrainGameTime& t) {
  Object2D::update(t);
  if (!is_visible()) return;
  if (fading_out_) {
    fade_alpha_ -= fade_speed_ * (f32)t.elapsed_game().total_ms();
    if (fade_alpha_ < 0) {
      dispose_from_stage();
      return;
    }
    set_blend_color(Color::from_vector4(Vector4(fade_alpha_, fade_alpha_, fade_alpha_, fade_alpha_)));
  }
  if (killed_) {  // "a temporary fix" that stayed: the death is applied on the next update
    dynamic_flags = dynamic_flags::IsVisible | dynamic_flags::IsDead;
    effects_blender.clear();
    effects_blender.add(make_ref<GravityEffect>(settings().gravity, 0.0f));
    killed_ = false;
    return;
  }
  Stage* stage = Stage::current();
  if (quadtree) {
    if (!quadtree->is_object_in_bounds(this)) {
      if (as_snail() && !is_dead())
        if (PlayerProfile* p = profile())
          p->player_stats.set_snails_dead_by(PlayerStats::OutOfStage, p->player_stats.snails_dead_by(PlayerStats::OutOfStage) + 1);
      stage->remove_object(this);
    }
  } else if (!stage->board().is_object_in_bounds(this)) {  // dead snails fall outside the quadtree
    if (aa_bounding_box.top() > stage->board().bounding_box().bottom()) {
      if (as_snail() && !is_dead() && type_ != StageObjectType::EvilSnail)
        if (PlayerProfile* p = profile())
          p->player_stats.set_snails_dead_by(PlayerStats::OutOfStage, p->player_stats.snails_dead_by(PlayerStats::OutOfStage) + 1);
      stage->remove_object(this);
    }
  }
}

void StageObject::after_update(const BrainGameTime&) {
  if (!is_dead()) {
    if (bounding_box_changed && !is_disposed()) reposition_object_in_quadtree();
    if (is_under_liquid() && !check_collision_with_liquid(in_liquid_ref_)) on_exit_liquid();
  } else if (quadtree) {
    quadtree->remove_object(this);
  }
}

void StageObject::on_last_frame() {
  if (is_dead() && auto_dispose_if_dead_on_animation_end_) dispose_from_stage();
}

void StageObject::kill() {
  if (!can_die()) return;
  killed_ = true;
  if (is_snail()) move_to_foreground();
}

void StageObject::kill_by_fire() {
  if (killed_by_fire_) killed_by_fire_->play();
  sprite_animation_active = true;
  set_sprite(death_fire_sprite_);
  current_frame = 0;
  update_bounding_box();
  kill_me();
}

void StageObject::kill_me() {
  if (!can_die()) return;
  static_flags = static_flags::None;
  dynamic_flags = dynamic_flags::IsDead | dynamic_flags::IsVisible;
  effects_blender.disable_all();
  move_to_foreground();
}

static void remove_from(Array<StageObject*>& a, StageObject* o) {
  for (u32 i = 0; i < a.size(); ++i)
    if (a[i] == o) {
      a.remove_at(i);
      return;
    }
}

void StageObject::move_to_foreground() {
  draw_in_foreground = true;
  Stage* s = Stage::current();
  remove_from(s->background_objects_draw_list, this);
  s->foreground_objects_draw_list.push(this);
}

void StageObject::move_to_background() {
  draw_in_foreground = false;
  Stage* s = Stage::current();
  s->background_objects_draw_list.push(this);
  remove_from(s->foreground_objects_draw_list, this);
}

void StageObject::snap_it() {
  set_board_x(board_x());
  set_board_y(board_y());
}

i32 StageObject::board_x() const { return (i32)(x() / (f32)Stage::current()->board().tile_width()); }
void StageObject::set_board_x(i32 v) { set_x((f32)(v * Stage::current()->board().tile_width())); }
i32 StageObject::board_y() const { return (i32)(y() / (f32)Stage::current()->board().tile_height()); }
void StageObject::set_board_y(i32 v) { set_y((f32)(v * Stage::current()->board().tile_height())); }

BoundingSquare StageObject::current_frame_rect_transformed() const {
  const Rectangle& fr = sprite()->frames[(u32)current_frame].rect;
  return BoundingSquare(Rectangle((i32)(position().x - sprite()->offset.x), (i32)(position().y - sprite()->offset.y), fr.width, fr.height));
}

String StageObject::build_link_string() const {
  String s;
  for (u32 i = 0; i < linked_objects.size(); ++i) {
    s.append(linked_objects[i]->unique_id);
    if (i + 1 != linked_objects.size()) s.append(";");
  }
  return s;
}

void StageObject::draw_parent_child(bool shadow, const Sprite* parent, const Sprite* child) {
  i32 child_frame = current_frame;
  if (child_frame >= (i32)child->frame_count()) child_frame = (i32)child->frame_count() - 1;
  const Frame& frame = child->frames[(u32)child_frame];
  SpriteBatch& sb = Stage::current()->sprite_batch();
  Color color = Color::white();
  if (is_horizontally_flipped()) {
    const Frame& pf = parent->frames[(u32)current_frame];
    f32 rot = rotation_in_rad_ + (3.14159265358979f * 2 - frame.rotation_rad);
    Vector2 off_inv((f32)parent->frames[(u32)current_frame].rect.width - frame.offset.x, frame.offset.y);
    Vector2 parent_off_inv((f32)pf.rect.width - parent->offset.x, parent->offset.y);
    Vector2 pos = position_ + rotation_z_matrix_.transform(off_inv - parent_off_inv);
    pos = Vector2((f32)(i32)pos.x, (f32)(i32)pos.y);
    if (shadow) {
      pos += generic_consts::SHADOW_DEPTH;
      color = shadow_color();
    }
    sprite()->draw_frame(sb, pos, frame.rect, rot, sprite_effect, frame.pivot_flipped, color);
  } else {
    f32 rot = rotation_in_rad_ + frame.rotation_rad;
    Vector2 pos = position_ + rotation_z_matrix_.transform(frame.offset - parent->offset);
    pos = Vector2((f32)(i32)pos.x, (f32)(i32)pos.y);
    if (shadow) {
      pos += generic_consts::SHADOW_DEPTH;
      color = shadow_color();
    }
    sprite()->draw_frame(sb, pos, frame.rect, rot, sprite_effect, frame.pivot, color);
  }
}

void StageObject::draw(bool shadow) {
  if (!is_visible()) return;
  SpriteBatch& sb = Stage::current()->sprite_batch();
  if (!shadow) Object2D::draw(sb, position(), blend_color());
  else Object2D::draw(sb, position_ + generic_consts::SHADOW_DEPTH, shadow_color());
}

void StageObject::dispose_from_stage() { Stage::current()->dispose_object(this); }

void StageObject::fade_out(f32 speed) {
  fading_out_ = true;
  fade_speed_ = speed / 1000.0f;
  set_blend_color(Color::white());
  fade_alpha_ = 1.0f;
}

void StageObject::on_enter_liquid(StageObject* liquid) {
  dynamic_flags |= dynamic_flags::IsUnderLiquid;
  in_liquid_ref_ = liquid;
}

void StageObject::on_exit_liquid() {
  dynamic_flags &= ~dynamic_flags::IsUnderLiquid;
  in_liquid_ref_ = nullptr;
}

bool StageObject::line_collides(Vector2 p0, Vector2 p1) const {
  Vector2 v;
  return aa_bounding_box.intersects_line(p0, p1, v);
}

void StageObject::remove_linked_object(StageObject* obj) {
  for (u32 i = 0; i < linked_objects.size(); ++i)
    if (linked_objects[i] == obj) {
      linked_objects.remove_at(i);
      return;
    }
}

bool StageObject::is_linked_to(const StageObject* obj) const {
  for (StageObject* o : linked_objects)
    if (o == obj) return true;
  return false;
}

void StageObject::link_to(StageObject* obj) {
  clear_linked_objects();
  if (obj) add_linked_object(obj);
}

void StageObject::init_from_record(const Record& r) {
  Object2D::init_from_record(r);
  String type = r.get_string("type");
  if (!type.empty()) type_ = parse_stage_object_type(type, type_);
  unique_id = r.get_string("uid", unique_id);
  preload_ = r.get_bool("preLoad", false);
  is_stage_object = r.get_bool("stageObject", is_stage_object);
  link_string = r.get_string("linkTo", link_string);
  draw_in_foreground = r.get_bool("drawInForeground", draw_in_foreground);
  ignore_path_collisions = r.get_bool("ignorePathCollisions", ignore_path_collisions);
  crate_collision_bb_idx_ = r.get_int("crateCollisionBBIdx", crate_collision_bb_idx_);
  // FlagsType fields (DataFileRecord.GetFlagsTypeValue): numbers separated by '|' that are added
  // ("64|131|1024"), or a number; the port also accepts the flag names ("CanFall, CanCollide").
  auto flags = [&](const char* name, const EnumName* names, u32 n) -> i64 {
    const Field* f = r.field(name);
    if (!f || f->value.type == FieldType::Null) return 0;
    if (f->value.type != FieldType::Str) return r.get_long(name, 0);
    StrView t = f->value.s.view().trim();
    if (!t.len || !((t[0] >= '0' && t[0] <= '9') || t[0] == '-' || t[0] == '+')) return parse_enum(t, names, n, true, 0);
    i64 sum = 0;
    u32 start = 0;
    for (u32 i = 0; i <= t.len; ++i) {
      if (i < t.len && t[i] != '|') continue;
      String part(t.sub(start, i - start).trim());
      sum += strtoll(part.c_str(), nullptr, 10);
      start = i + 1;
    }
    return sum;
  };
  i64 sf = flags("staticFlags", STATIC_FLAG_NAMES, sizeof(STATIC_FLAG_NAMES) / sizeof(STATIC_FLAG_NAMES[0]));
  if (sf != 0) static_flags = (u32)sf;
  i64 df = flags("dynamicFlags", DYNAMIC_FLAG_NAMES, sizeof(DYNAMIC_FLAG_NAMES) / sizeof(DYNAMIC_FLAG_NAMES[0]));
  if (df != 0) dynamic_flags = (u32)df;
  set_position(Vector2(r.get_float("posX", 0.0f), r.get_float("posY", 0.0f)));
  set_blend_color(r.get_color("color", blend_color()));
  death_fire_sprite_res_ = r.get_string("deathFireSpriteRes", sprite_resources::FIRE_DEATH_ANIMATION);
  project_when_killed_by_crate_ = r.get_bool("projectWhenKilledByCrate", true);
}

BoundingSquare StageObject::frame_collision_box() const {
  BoundingSquare bs = quadtree_collision_bb();
  const Frame& f = sprite()->frames[(u32)current_frame];
  if (f.with_collision_box) bs = transform_bounding_box(f.bounding_boxes[0]).to_bounding_square();
  return bs;
}

bool StageObject::collides(const QuadtreeContainable& obj) const { return obj.collides(frame_collision_box()); }
bool StageObject::collides(const BoundingSquare& bb) const { return frame_collision_box().collides(bb); }

bool StageObject::collides(Vector2 p0, Vector2 p1) const {
  Vector2 v;
  return quadtree_collision_bb().intersects_line(p0, p1, v);
}

void StageObject::do_quadtree_collisions(i32 list_idx) {
  if (quadtree) quadtree->do_collisions(this, list_idx);
}

bool StageObject::crate_tool_is_valid(const BoundingSquare& crate_bs) {
  if (crate_collision_bb_idx_ != -1) return !crate_bs.collides(crate_collision_bb_);
  return true;
}

}  // namespace snails
