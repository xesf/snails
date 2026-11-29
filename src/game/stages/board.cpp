#include "stages/board.h"

#include <math.h>

#include "configuration/game_settings.h"
#include "core/log.h"
#include "enum_parse.h"
#include "graphics/sprite_animation.h"
#include "resources/resource_manager.h"
#include "stages/levels.h"
#include "stages/stage.h"
#include "stages/stage_data.h"
#include "stages/stage_object.h"

namespace snails {

static const EnumName PATH_BEHAVIOUR_NAMES[] = {
    {"None", 0}, {"Walk", 1}, {"Invert", 2}, {"WalkCW", 3}, {"WalkCCW", 4}};
static const EnumName WALK_FLAG_NAMES[] = {
    {"None", 0},         {"Left", 0x1},       {"Top", 0x2},        {"Right", 0x4},     {"Bottom", 0x8},
    {"All", 0xF},        {"ULCorner", 0x10},  {"URCorner", 0x20},  {"LRCorner", 0x40}, {"LLCorner", 0x80},
    {"MaxFlag", 0xFF}};
static const EnumName THEME_NAMES[] = {{"ThemeA", 0}, {"ThemeB", 1}, {"ThemeC", 2}, {"ThemeD", 3}, {"None", 5}, {"All", 6}};

// --- Tile --------------------------------------------------------------------------------------------

Tile::Tile() {
  resource_id = "TILES";
  sprite_id = "Tiles";
  set_blend_color(Color::white());
  breakable_ = true;
  content_manager_id = CACHE_TEMPORARY;
  layer_depth_ = TILE_LAYER_DEPTH;
}

void Tile::load_content() {
  set_sprite(services().resources->sprite(String::format("%s/%s", resource_id.c_str(), sprite_id.c_str()), content_manager_id));
}

void Tile::draw(Vector2 pos) const {
  if (const Sprite* s = sprite()) s->draw(Stage::current()->sprite_batch(), pos, current_frame, 0, sprite_effect, blend_color(), 1.0f);
}

void Tile::draw_shadow(Vector2 pos) const {
  const Sprite* s = sprite();
  if (!s || !Levels::current_theme_settings) return;
  s->draw(Stage::current()->sprite_batch(), pos + generic_consts::TILES_SHADOW_DEPTH, current_frame, 0, sprite_effect,
          Levels::current_theme_settings->shadow_color, 1.0f);
}

void Tile::init_from_record(const Record& r) {
  Object2D::init_from_record(r);
  style_group_id = r.get_int("styleGroupId", 0);
  breakable_ = r.get_bool("breakable", breakable_);
  draw_under_water = r.get_bool("drawUnderWater", draw_under_water);
  tile_id = r.get_string("id");
  set_blend_color(r.get_color("color", blend_color()));
  left_path = parse_enum(r.get_string("leftPath", "None"), PATH_BEHAVIOUR_NAMES, false, PathBehaviour::None);
  top_path = parse_enum(r.get_string("topPath", "None"), PATH_BEHAVIOUR_NAMES, false, PathBehaviour::None);
  right_path = parse_enum(r.get_string("rightPath", "None"), PATH_BEHAVIOUR_NAMES, false, PathBehaviour::None);
  bottom_path = parse_enum(r.get_string("bottomPath", "None"), PATH_BEHAVIOUR_NAMES, false, PathBehaviour::None);
  if (left_path != PathBehaviour::None) walk_flags |= walk_flags::Left;
  if (top_path != PathBehaviour::None) walk_flags |= walk_flags::Top;
  if (right_path != PathBehaviour::None) walk_flags |= walk_flags::Right;
  if (bottom_path != PathBehaviour::None) walk_flags |= walk_flags::Bottom;
  walk_flags |= (WalkFlags)parse_enum(r.get_string("walkFlags", "None"), WALK_FLAG_NAMES, false, (i64)0);
  valid_themes = parse_enum(r.get_string("theme", "All"), THEME_NAMES, false, ThemeType::All);
}

// --- PathSegment -------------------------------------------------------------------------------------

PathSegment::PathSegment(Vector2 p0, Vector2 p1, PathSegmentBehavior b, bool breakable)
    : behavior(b), floor_is_breakable(breakable), p0_(p0), p1_(p1) {
  center_ = p0_ + Vector2((p1_.x - p0_.x) / 2, (p1_.y - p0_.y) / 2);
  Vector2 d = p1 - p0;
  f32 len = d.length();
  normal_ = len != 0 ? Vector2(d.x / len, d.y / len) : Vector2(NAN, NAN);  // Vector2.Normalize
  length_ = len;
  rotation_ = mathematics::vector_angle(normal_);
  if (p0_.x < p1_.x) wall_type_ = SegmentType::Floor;
  else if (p0_.x > p1_.x) wall_type_ = SegmentType::Ceiling;
  else if (p0_.y < p1_.y) wall_type_ = SegmentType::LeftWall;
  else wall_type_ = SegmentType::RightWall;
}

// XNA BoundingBox.Intersects(Ray) (FNA's slab test) for the segment's ray in the z = 0 plane.
bool PathSegment::intersects(const BoundingSquare& bs) const {
  Vector2 dir = p1_ - p0_;
  f32 length = dir.length();
  if (length == 0) return false;
  dir = Vector2(dir.x / length, dir.y / length);
  const f32 EPS = 1e-6f;
  bool has_min = false, has_max = false;
  f32 tmin = 0, tmax = 0;
  Vector2 mn = bs.upper_left, mx = bs.lower_right;
  if (fabsf(dir.x) < EPS) {
    if (p0_.x < mn.x || p0_.x > mx.x) return false;
  } else {
    tmin = (mn.x - p0_.x) / dir.x;
    tmax = (mx.x - p0_.x) / dir.x;
    if (tmin > tmax) { f32 t = tmin; tmin = tmax; tmax = t; }
    has_min = has_max = true;
  }
  if (fabsf(dir.y) < EPS) {
    if (p0_.y < mn.y || p0_.y > mx.y) return false;
  } else {
    f32 tminy = (mn.y - p0_.y) / dir.y, tmaxy = (mx.y - p0_.y) / dir.y;
    if (tminy > tmaxy) { f32 t = tminy; tminy = tmaxy; tmaxy = t; }
    if ((has_min && tmin > tmaxy) || (has_max && tminy > tmax)) return false;
    if (!has_min || tminy > tmin) { tmin = tminy; has_min = true; }
    if (!has_max || tmaxy < tmax) { tmax = tmaxy; has_max = true; }
  }
  f32 dist;
  if (has_min && tmin < 0 && tmax > 0) dist = 0;
  else if (has_min && tmin < 0) return false;
  else if (!has_min) return false;  // a ray inside the box on both axes with zero direction: not reachable here
  else dist = tmin;
  return dist < length;
}

template <typename Out>
static bool segment_intersection(const PathSegment& s0, const PathSegment& s1, Out&& set) {
  f64 d = ((f64)s1.p1().y - s1.p0().y) * ((f64)s0.p1().x - s0.p0().x) - ((f64)s1.p1().x - s1.p0().x) * ((f64)s0.p1().y - s0.p0().y);
  f64 na = ((f64)s1.p1().x - s1.p0().x) * ((f64)s0.p0().y - s1.p0().y) - ((f64)s1.p1().y - s1.p0().y) * ((f64)s0.p0().x - s1.p0().x);
  f64 nb = ((f64)s0.p1().x - s0.p0().x) * ((f64)s0.p0().y - s1.p0().y) - ((f64)s0.p1().y - s0.p0().y) * ((f64)s0.p0().x - s1.p0().x);
  if (d == 0) return false;
  f64 ua = na / d, ub = nb / d;
  if (ua >= 0 && ua <= 1 && ub >= 0 && ub <= 1) {
    set(s0.p0().x + ua * (s0.p1().x - s0.p0().x), s0.p0().y + ua * (s0.p1().y - s0.p0().y));
    return true;
  }
  return false;
}

bool PathSegment::intersection(const PathSegment& s1, IntPoint& pt) const {
  return segment_intersection(*this, s1, [&](f64 x, f64 y) { pt.x = (i32)x; pt.y = (i32)y; });
}

bool PathSegment::intersection(const PathSegment& s1, Vector2& pt) const {
  return segment_intersection(*this, s1, [&](f64 x, f64 y) { pt = Vector2((f32)x, (f32)y); });
}

f32 PathSegment::classify(const PathSegment& s) const { return normal_.x * s.normal_.y - normal_.y * s.normal_.x; }

// --- BoardPathNode / BoardPath -----------------------------------------------------------------------

bool BoardPathNode::collides(const QuadtreeContainable& obj) const {
  if (obj.contains(value->p0()) || obj.contains(value->p1())) return true;
  return obj.collides(value->p0(), value->p1());
}

bool BoardPathNode::collides(Vector2 p0, Vector2 p1) const {
  Vector2 v;
  return mathematics::line_line_intersection(p0, p1, value->p0(), value->p1(), v);
}

bool BoardPathNode::is_contained(const QuadtreeNode& node) const {
  return node.bounding_box.contains(value->p0()) && node.bounding_box.contains(value->p1());
}

BoardPathNode* BoardPath::add_path_node(Ref<PathSegment> seg) {
  Ref<BoardPathNode> n = make_ref<BoardPathNode>(move(seg));
  all_.push(n);
  container.push(n.get());
  quadtree_->add_object(n.get(), Stage::QUADTREE_PATH_LIST_IDX);
  return n.get();
}

BoardPathNode* BoardPath::add_next_to_path_node(BoardPathNode* node, Ref<PathSegment> seg) {
  Ref<BoardPathNode> n = make_ref<BoardPathNode>(move(seg), node);
  all_.push(n);
  node->next = n.get();
  container.push(n.get());
  return n.get();
}

void BoardPath::remove_from_container(BoardPathNode* node) {
  for (u32 i = 0; i < container.size(); ++i)
    if (container[i] == node) {
      container.remove_at(i);
      return;
    }
}

void BoardPath::remove(BoardPathNode* node) {
  if (!node) return;
  if (node->previous) node->previous->next = nullptr;
  if (node->next) node->next->previous = nullptr;
  remove_from_container(node);
  quadtree_->remove_object(node);
}

void BoardPath::remove_coincident(BoardPathNode* node) {
  remove_from_container(node);
  quadtree_->remove_object(node);
  node->next = nullptr;
  node->previous = nullptr;
  node->value = Ref<PathSegment>();
}

BoardPathNode* BoardPath::find_node(Vector2 p) const {
  for (BoardPathNode* n : container) {
    const PathSegment* s = n->value.get();
    if (s->p1().x >= p.x && s->p0().x <= p.x && s->p1().y >= p.y && s->p0().y <= p.y) return n;
  }
  return nullptr;
}

bool BoardPath::exists_node(const BoardPathNode* n) const {
  for (BoardPathNode* m : container)
    if (segments_equal(m->value.get(), n->value.get())) return true;
  return false;
}

BoardPathNode* BoardPath::find_segment_node(const PathSegment* seg) const {
  for (BoardPathNode* m : container)
    if (segments_equal(seg, m->value.get())) return m;
  return nullptr;
}

// --- TileCell ----------------------------------------------------------------------------------------

TileCell::TileCell(Board* board, const Tile* t, i32 col, i32 row) : board_x(col), board_y(row), tile(t), board_(board) {
  position = Vector2((f32)(board_x * width()), (f32)(board_y * height()));
  compute_segments();
}

i32 TileCell::width() const { return board_->tile_width(); }
i32 TileCell::height() const { return board_->tile_height(); }

void TileCell::set_tile(const Tile* t) {
  tile = t;
  if (t) compute_segments();
  else
    for (Ref<PathSegment>& s : segments) s = Ref<PathSegment>();
}

void TileCell::compute_segments() {
  for (Ref<PathSegment>& s : segments) s = Ref<PathSegment>();
  if (!tile) return;
  f32 xmin = (f32)(board_x * width()), ymin = (f32)(board_y * height());
  f32 xmax = xmin + (f32)width(), ymax = ymin + (f32)height();
  auto behaviour = [](bool at_edge, PathBehaviour p) {
    return (PathSegmentBehavior)(at_edge ? PathBehaviour::Invert : p);
  };
  bool b = tile->is_breakable();
  if (tile->top_path != PathBehaviour::None)
    segments[0] = make_ref<PathSegment>(Vector2(xmin, ymin), Vector2(xmax, ymin), behaviour(ymin == 0, tile->top_path), b);
  if (tile->right_path != PathBehaviour::None)
    segments[1] = make_ref<PathSegment>(Vector2(xmax, ymin), Vector2(xmax, ymax), behaviour(xmax == board_->width(), tile->right_path), b);
  if (tile->bottom_path != PathBehaviour::None)
    segments[2] = make_ref<PathSegment>(Vector2(xmax, ymax), Vector2(xmin, ymax), behaviour(ymax == board_->height(), tile->bottom_path), b);
  if (tile->left_path != PathBehaviour::None)
    segments[3] = make_ref<PathSegment>(Vector2(xmin, ymax), Vector2(xmin, ymin), behaviour(xmin == 0, tile->left_path), b);
}

void TileCell::break_tile() {
  if (!tile) return;
  Stage* stage = Stage::current();
  const Sprite* frag = stage->stage_data().fragment_sprite(tile->style_group_id);
  if (!frag) return;
  Board& board = stage->board();
  Vector2 p((f32)(board_x * board.tile_width() + board.tile_width() / 2), (f32)(board_y * board.tile_height() + board.tile_width() / 2));
  ExplosionEffect* e = new ExplosionEffect(p.x, p.y, frag, 1.0f, settings().gravity);
  e->color = tile->blend_color();
  stage->particles.push(e);
}

// --- TileFragments -----------------------------------------------------------------------------------

void TileFragments::load_content() {
  i32 last = 0;
  for (const FragmentData& d : data_)
    if (d.style_group_id > last) last = d.style_group_id;
  sprites_.clear();
  sprites_.resize((u32)last + 1);
  for (u32 i = 0; i < sprites_.size(); ++i) sprites_[i] = nullptr;
  ResourceManager& rm = *services().resources;
  for (const FragmentData& d : data_) {
    StrView res = d.res;
    i32 at = -1;
    StrView token("%THEME%");
    for (u32 i = 0; i + token.len <= res.len && at < 0; ++i)
      if (res.sub(i, token.len) == token) at = (i32)i;
    if (at >= 0) {
      String id(res.sub(0, (u32)at));
      id.append(theme_type_name(Levels::current_theme));
      id.append(res.sub((u32)at + token.len));
      sprites_[(u32)d.style_group_id] = rm.sprite(String::format("%s/%s", id.c_str(), d.sprite.c_str()), resource_manager_ids::STAGE_THEME_RESOURCES);
    } else {
      sprites_[(u32)d.style_group_id] = rm.sprite(d.res, d.sprite, CACHE_TEMPORARY);
    }
  }
}

void TileFragments::init_from_record(const Record& r) {
  data_.clear();
  Array<const Record*> list;
  r.select("Fragment", list);
  for (const Record* f : list) {
    FragmentData d;
    d.res = f->get_string("res");
    d.sprite = f->get_string("sprite");
    d.style_group_id = f->get_int("styleGroupId");
    data_.push(d);
  }
}

const Sprite* TileFragments::fragment_sprite(i32 id) const {
  if (id < 0 || id >= (i32)sprites_.size()) return nullptr;
  return sprites_[(u32)id];
}

// --- Board -------------------------------------------------------------------------------------------

Board::Board(i32 columns, i32 rows) : columns_(columns), rows_(rows) {
  tiles_.resize((u32)(rows * columns));
  update_bounding_box();
  paths_ = new BoardPath(quadtree_);
}

Board::~Board() {
  delete paths_;
  for (BoardPath* p : old_paths_) delete p;
  delete quadtree_;
  for (Quadtree* q : old_quadtrees_) delete q;
}

i32 Board::tile_width() const { return Stage::TILE_WIDTH; }
i32 Board::tile_height() const { return Stage::TILE_HEIGHT; }

void Board::update_bounding_box() {
  bounding_box_ = BoundingSquare(Vector2(0, 0), Vector2((f32)width(), (f32)height()));
  if (quadtree_) old_quadtrees_.push(quadtree_);
  quadtree_ = new Quadtree(bounding_box_, Stage::QUADTREE_MAX_OBJECTS_PER_NODE, Stage::QUADTREE_MIN_NODE_SIZE,
                           Stage::QUADTREE_MIN_NODE_SIZE, Stage::QUADTREE_OBJ_LIST_COUNT);
}

void Board::add_object_to_quadtree(StageObject* obj, i32 list_idx) { quadtree_->add_object(obj, list_idx); }
void Board::remove_object_from_quadtree(StageObject* obj) { quadtree_->remove_object(obj); }
void Board::reposition_object_in_quadtree(StageObject* obj) {
  if (!obj->is_disposed()) quadtree_->object_moved(obj);
}

void Board::load_content() {
  arrow_animation_ = make_ref<SpriteAnimation>(services().resources->sprite("spriteset/common-tiles/DirectionalBoxArrow", CACHE_TEMPORARY));
}

void Board::update(const BrainGameTime& t) {
  if (Stage::current()->state != Stage::StageState::Startup && arrow_animation_) arrow_animation_->update(t);
}

void Board::draw_background(bool shadow) {
  for (TileCell* c : draw_background_tiles_) {
    if (shadow) c->tile->draw_shadow(c->position);
    else c->tile->draw(c->position);
  }
}

void Board::draw(bool shadow) {
  for (TileCell* c : draw_foreground_tiles_) {
    if (shadow) c->tile->draw_shadow(c->position);
    else c->tile->draw(c->position);
  }
  // DrawPathWithPresentation: arrows on directional paths.
  if (!arrow_animation_ || !arrow_animation_->sprite) return;
  SpriteBatch& sb = Stage::current()->sprite_batch();
  for (BoardPathNode* n : paths_->container) {
    const PathSegment* s = n->value.get();
    if (!s) continue;  // "there's a bug somewhere": null paths sometimes
    if (s->behavior == PathSegmentBehavior::WalkableCW)
      arrow_animation_->draw(sb, s->center(), s->rotation(), arrow_animation_->sprite_effect, arrow_animation_->blend_color);
    else if (s->behavior == PathSegmentBehavior::WalkableCCW)
      arrow_animation_->draw(sb, s->center(), s->rotation(), SPRITE_FLIP_H, arrow_animation_->blend_color);
  }
}

Array<Ref<PathSegment>> Board::tile_segments_to_add(TileCell* cell, bool only_open_sides, bool with_inverted) {
  Array<Ref<PathSegment>> out;
  if (!cell || !cell->tile) return out;
  const Tile* t = cell->tile;
  i32 c = cell->board_x, r = cell->board_y;
  i32 xmin = c * tile_width(), ymin = r * tile_height(), xmax = xmin + tile_width(), ymax = ymin + tile_height();
  auto open = [&](i32 rr, i32 cc) {
    return !only_open_sides || (rr >= 0 && rr < rows_ && cc >= 0 && cc < columns_ && tile_at(rr, cc) == nullptr);
  };
  if (t->top_path != PathBehaviour::None && open(r - 1, c)) {
    if (ymin <= 0) cell->top_segment()->behavior = PathSegmentBehavior::ReverseWalk;
    out.push(cell->segments[0]);
  }
  if (t->right_path != PathBehaviour::None && open(r, c + 1)) {
    if (xmax >= width()) cell->right_segment()->behavior = PathSegmentBehavior::ReverseWalk;
    out.push(cell->segments[1]);
  }
  if (t->bottom_path != PathBehaviour::None && open(r + 1, c)) {
    if (ymax >= height()) cell->bottom_segment()->behavior = PathSegmentBehavior::ReverseWalk;
    out.push(cell->segments[2]);
  }
  if (t->left_path != PathBehaviour::None && open(r, c - 1)) {
    if (xmin <= 0) cell->left_segment()->behavior = PathSegmentBehavior::ReverseWalk;
    out.push(cell->segments[3]);
  }
  if (with_inverted) {
    if (t->top_path == PathBehaviour::Invert) out.push(cell->segments[0]);
    if (t->right_path == PathBehaviour::Invert) out.push(cell->segments[1]);
    if (t->bottom_path == PathBehaviour::Invert) out.push(cell->segments[2]);
    if (t->left_path == PathBehaviour::Invert) out.push(cell->segments[3]);
  }
  return out;
}

Array<Ref<PathSegment>> Board::all_segments() {
  Array<Ref<PathSegment>> out;
  for (i32 r = 0; r < rows_; ++r)
    for (i32 c = 0; c < columns_; ++c)
      if (TileCell* cell = this->cell(r, c))
        for (const Ref<PathSegment>& s : tile_segments_to_add(cell, false, false)) out.push(s);
  return out;
}

static f32 angle_between(Vector2 v1, Vector2 v2) {  // BrainHelper.FindAngleBetweenTwoVectors
  f32 l1 = v1.length(), l2 = v2.length();
  v1 = Vector2(v1.x / l1, v1.y / l1);
  v2 = Vector2(v2.x / l2, v2.y / l2);
  f32 angle = (f32)acos((f64)(v1.x * v2.x + v1.y * v2.y));
  if (fabs((f64)angle) < 0.0001) return 0;
  return angle * ((v1.y * v2.x - v2.y * v1.x) > 0 ? 1.0f : -1.0f);
}

BoardPathNode* Board::linked_node(BoardPathNode* node, BoardPathNode* linked, BoardPathNode* new_node) {
  if (linked && linked->value) {
    const PathSegment* prev = node->value.get();
    const PathSegment* a = linked->value.get();
    const PathSegment* b = new_node->value.get();
    Vector2 pp = prev->p1() - prev->p0(), ap = a->p1() - a->p0(), bp = b->p1() - b->p0();
    f32 deg = 180.0f / 3.14159265358979f;  // MathHelper.ToDegrees
    f32 angle1 = angle_between(pp, ap) * deg, angle2 = angle_between(pp, bp) * deg;
    if (angle1 >= angle2) return linked;
  }
  return new_node;
}

void Board::add_path_segments(const Array<Ref<PathSegment>>& segs) {
  for (const Ref<PathSegment>& seg : segs) {
    BoardPathNode* nn = paths_->find_segment_node(seg.get());
    if (!nn) nn = paths_->add_path_node(seg);
    Array<BoardPathNode*> snapshot = paths_->container;
    for (BoardPathNode* node : snapshot) {
      if (node->value && nn->value && node->value->p1() == nn->value->p0()) {
        nn->previous = linked_node(nn, nn->previous, node);
        node->next = linked_node(node, node->next, nn);
      }
      if (node->value && nn->value && node->value->p0() == nn->value->p1()) {
        node->previous = linked_node(node, node->previous, nn);
        nn->next = linked_node(nn, nn->next, node);
      }
      if (node->next) node->next->previous = node;
    }
    node_add_list_.push(nn);
  }
}

Array<Ref<PathSegment>> Board::remove_path_segments(const Array<Ref<PathSegment>>& segs) {
  Array<Ref<PathSegment>> removed;
  if (segs.empty() || paths_->container.empty()) return removed;
  Array<Ref<PathSegment>> add;
  for (const Ref<PathSegment>& seg : segs) {
    BoardPathNode* found = nullptr;
    for (BoardPathNode* m : paths_->container)
      if (segments_equal(m->value.get(), seg.get())) {
        found = m;
        break;
      }
    if (found) {
      paths_->remove(found);
      removed.push(found->value);
      found->value = Ref<PathSegment>();
    }
  }
  for (const Ref<PathSegment>& seg : segs) {
    BoardPathNode* found = nullptr;
    for (BoardPathNode* m : paths_->container) {
      if ((m->next && segments_equal(m->next->value.get(), seg.get())) ||
          (m->previous && segments_equal(m->previous->value.get(), seg.get()))) {
        found = m;
        break;
      }
    }
    if (found) {
      found->next = nullptr;
      found->previous = nullptr;
      add.push(found->value);  // re-add the node whose links broke
    }
  }
  add_path_segments(add);
  return removed;
}

void Board::compute_paths() {
  old_paths_.push(paths_);
  paths_ = new BoardPath(quadtree_);
  add_path_segments(all_segments());
  remove_coincident_path_segments();
}

void Board::remove_coincident_path_segments() {
  if (node_add_list_.empty()) return;
  for (u32 s = 0; s < node_add_list_.size(); ++s) {
    BoardPathNode* node = node_add_list_[s];
    if (!node || !node->value) continue;
    BoardPathNode* node2 = nullptr;
    for (BoardPathNode* m : paths_->container)
      if (m->value && node->value && m->value->p0() == node->value->p1() && m->value->p1() == node->value->p0()) {
        node2 = m;
        break;
      }
    if (node2) {
      paths_->remove_coincident(node);
      paths_->remove_coincident(node2);
    }
  }
  for (BoardPathNode* n : paths_->container)
    if (n->next) n->next->previous = n;
  node_add_list_.clear();
}

const Tile* Tile::empty() {
  static Tile* tile = [] {
    Tile* t = new Tile();  // never freed: lives as long as the program, like a static
    t->breakable_ = false;
    return t;
  }();
  return tile;
}

TileCell* Board::set_tile_at_without_paths(const Tile* tile, i32 col, i32 row) {
  bool add_to_draw = false;
  TileCell* c = cell(row, col);
  if (!c) {
    set_cell(row, col, make_ref<TileCell>(this, tile, col, row));
    c = cell(row, col);
    if (tile->sprite()) add_to_draw = true;  // pop-up boxes have tiles without sprites
  } else {
    if (c->tile && !c->tile->sprite()) add_to_draw = true;
    c->set_tile(tile);
  }
  if (add_to_draw) {
    if (c->draw_under_water()) draw_background_tiles_.push(c);
    else draw_foreground_tiles_.push(c);
  }
  return c;
}

void Board::set_tile_at(const Tile* tile, i32 col, i32 row) {
  TileCell* c = set_tile_at_without_paths(tile, col, row);
  add_path_segments(tile_segments_to_add(c, true, true));
  remove_coincident_path_segments();
}

void Board::set_tile_at(const Tile* tile, i32 col, i32 row, Array<Ref<PathSegment>>& segs) {
  TileCell* c = set_tile_at_without_paths(tile, col, row);
  for (const Ref<PathSegment>& s : tile_segments_to_add(c, true, true)) segs.push(s);
}

void Board::set_tile_at(i32 style, i32 col, i32 row) {
  StageData& sd = Stage::current()->stage_data();
  auto same = [&](i32 r, i32 c) -> const Tile* {
    TileCell* cl = cell(r, c);
    return cl && cl->tile && cl->tile->style_group_id == style ? cl->tile : nullptr;
  };
  const Tile* ul = col > 0 && row > 0 ? same(row - 1, col - 1) : nullptr;
  const Tile* top = row > 0 ? same(row - 1, col) : nullptr;
  const Tile* ur = col < columns_ - 1 && row > 0 ? same(row - 1, col + 1) : nullptr;
  const Tile* right = col < columns_ - 1 ? same(row, col + 1) : nullptr;
  const Tile* lr = col < columns_ - 1 && row < rows_ - 1 ? same(row + 1, col + 1) : nullptr;
  const Tile* bottom = row < rows_ - 1 ? same(row + 1, col) : nullptr;
  const Tile* ll = col > 0 && row < rows_ - 1 ? same(row + 1, col - 1) : nullptr;
  const Tile* left = col > 0 ? same(row, col - 1) : nullptr;
  using namespace walk_flags;
  WalkFlags nf = All;
  if (top) {
    nf &= ~Top;
    WalkFlags f = top->walk_flags & ~Bottom;
    if (ul && !left) f |= LLCorner;
    if (ur && !right) f |= LRCorner;
    cell(row - 1, col)->tile = sd.tile_matching_walk_flags(style, f);
  }
  if (left) {
    nf &= ~Left;
    WalkFlags f = left->walk_flags & ~Right;
    if (ul && !top) f |= URCorner;
    if (ll && !bottom) f |= LRCorner;
    cell(row, col - 1)->tile = sd.tile_matching_walk_flags(style, f);
  }
  if (bottom) {
    nf &= ~Bottom;
    WalkFlags f = bottom->walk_flags & ~Top;
    if (ll && !left) f |= ULCorner;
    if (lr && !right) f |= URCorner;
    cell(row + 1, col)->tile = sd.tile_matching_walk_flags(style, f);
  }
  if (right) {
    nf &= ~Right;
    WalkFlags f = right->walk_flags & ~Left;
    if (ur && !top) f |= ULCorner;
    if (lr && !bottom) f |= LLCorner;
    cell(row, col + 1)->tile = sd.tile_matching_walk_flags(style, f);
  }
  if (ul) cell(row - 1, col - 1)->tile = sd.tile_matching_walk_flags(style, ul->walk_flags & ~LRCorner);
  if (ur) cell(row - 1, col + 1)->tile = sd.tile_matching_walk_flags(style, ur->walk_flags & ~LLCorner);
  if (lr) cell(row + 1, col + 1)->tile = sd.tile_matching_walk_flags(style, lr->walk_flags & ~ULCorner);
  if (ll) cell(row + 1, col - 1)->tile = sd.tile_matching_walk_flags(style, ll->walk_flags & ~URCorner);
  if (top && left && !ul) nf |= ULCorner;
  if (top && right && !ur) nf |= URCorner;
  if (bottom && left && !ll) nf |= LLCorner;
  if (bottom && right && !lr) nf |= LRCorner;
  set_tile_at(sd.tile_matching_walk_flags(style, nf), col, row);
}

void Board::remove_cell_at(i32 col, i32 row) {
  if (!cell(row, col)) return;
  remove_tile_at(col, row);
  set_cell(row, col, Ref<TileCell>());
}

static void remove_ptr(Array<TileCell*>& a, TileCell* p) {
  for (u32 i = 0; i < a.size(); ++i)
    if (a[i] == p) {
      a.remove_at(i);
      return;
    }
}

void Board::remove_tile_at(i32 col, i32 row) {
  TileCell* here = cell(row, col);
  if (!here || !here->tile) return;
  StageData& sd = Stage::current()->stage_data();
  using namespace walk_flags;
  i32 style = here->tile->style_group_id;
  TileCell* top = row > 0 ? cell(row - 1, col) : nullptr;
  TileCell* right = col < columns_ - 1 ? cell(row, col + 1) : nullptr;
  TileCell* bottom = row < rows_ - 1 ? cell(row + 1, col) : nullptr;
  TileCell* left = col > 0 ? cell(row, col - 1) : nullptr;
  bool top_has_bottom = false, left_has_right = false, bottom_has_top = false, right_has_left = false;
  Array<Ref<PathSegment>> add, rem;
  for (const Ref<PathSegment>& s : here->segments) rem.push(s);  // nulls included, as the original's array
  remove_path_segments(rem);
  Ref<TileCell> keep(here);
  if (here->draw_under_water()) remove_ptr(draw_background_tiles_, here);
  else remove_ptr(draw_foreground_tiles_, here);
  here->set_tile(nullptr);
  set_cell(row, col, Ref<TileCell>());

  if (left && left->tile) {
    if (left->tile->style_group_id == style) {
      WalkFlags f = (left->tile->walk_flags | Right) & ~(URCorner | LRCorner);
      const Tile* t = sd.tile_matching_walk_flags(left->tile->style_group_id, f);
      set_tile_at(t, col - 1, row, add);
      left_has_right = (t->walk_flags & Right) == Right;
    } else {
      add.push(left->segments[1]);
    }
  }
  if (top && top->tile) {
    if (top->tile->style_group_id == style) {
      WalkFlags f = (top->tile->walk_flags | Bottom) & ~(LLCorner | LRCorner);
      const Tile* t = sd.tile_matching_walk_flags(top->tile->style_group_id, f);
      set_tile_at(t, col, row - 1, add);
      top_has_bottom = (t->walk_flags & Bottom) == Bottom;
    } else {
      add.push(top->segments[2]);
    }
  }
  if (right && right->tile) {
    if (right->tile->style_group_id == style) {
      WalkFlags f = (right->tile->walk_flags | Left) & ~(ULCorner | LLCorner);
      const Tile* t = sd.tile_matching_walk_flags(right->tile->style_group_id, f);
      set_tile_at(t, col + 1, row, add);
      right_has_left = (t->walk_flags & Left) == Left;
    } else {
      add.push(right->segments[3]);
    }
  }
  if (bottom && bottom->tile) {
    if (bottom->tile->style_group_id == style) {
      WalkFlags f = (bottom->tile->walk_flags | Top) & ~(ULCorner | URCorner);
      const Tile* t = sd.tile_matching_walk_flags(bottom->tile->style_group_id, f);
      set_tile_at(t, col, row + 1, add);
      bottom_has_top = (t->walk_flags & Top) == Top;
    } else {
      add.push(bottom->segments[0]);
    }
  }
  auto neighbour = [&](i32 r, i32 c) {
    for (const Ref<PathSegment>& s : tile_segments_to_add(cell(r, c), true, false)) add.push(s);
  };
  if (row - 1 >= 0 && col - 1 >= 0) neighbour(row - 1, col - 1);
  if (row - 1 >= 0 && col + 1 < columns_) neighbour(row - 1, col + 1);
  if (row + 1 < rows_ && col - 1 >= 0) neighbour(row + 1, col - 1);
  if (row + 1 < rows_ && col + 1 < columns_) neighbour(row + 1, col + 1);
  add_path_segments(add);
  remove_coincident_path_segments();

  auto corner = [&](bool cond, i32 r, i32 c, WalkFlags add_flag) {
    if (!cond) return;
    TileCell* cl = cell(r, c);
    if (cl && cl->tile && cl->tile->style_group_id == style)
      cl->tile = sd.tile_matching_walk_flags(style, cl->tile->walk_flags | add_flag);
  };
  corner(top_has_bottom && left_has_right, row - 1, col - 1, LRCorner);
  corner(top_has_bottom && right_has_left, row - 1, col + 1, LLCorner);
  corner(right_has_left && bottom_has_top, row + 1, col + 1, ULCorner);
  corner(left_has_right && bottom_has_top, row + 1, col - 1, URCorner);
}

TileCellCoords Board::coords_from_position(Vector2 pos) const {
  TileCellCoords c;
  c.col_index = (i32)(pos.x / (f32)tile_width());
  c.row_index = (i32)(pos.y / (f32)tile_height());
  return c;
}

TileCell* Board::tile_cell_at(Vector2 v) const {
  i32 rx = (i32)(v.x / (f32)tile_width()), ry = (i32)(v.y / (f32)tile_height());
  if (rows_ <= ry || columns_ <= rx || rx < 0 || ry < 0) return nullptr;  // negatives threw in the original
  return cell(ry, rx);
}

const Tile* Board::tile_at(Vector2 v) const {
  TileCell* c = tile_cell_at(v);
  return c ? c->tile : nullptr;
}

const Tile* Board::tile_at(i32 row, i32 col) const {
  if (row >= rows_ || col >= columns_ || row < 0 || col < 0) return nullptr;
  TileCell* c = cell(row, col);
  return c ? c->tile : nullptr;
}

void Board::resize(i32 cols, i32 rows) {
  Array<Ref<TileCell>> nt;
  nt.resize((u32)(rows * cols));
  for (i32 i = 0; i < cols && i < columns_; ++i)
    for (i32 j = 0; j < rows && j < rows_; ++j) nt[(u32)(j * cols + i)] = tiles_[(u32)(j * columns_ + i)];
  columns_ = cols;
  rows_ = rows;
  tiles_ = nt;
  compute_paths();
  update_bounding_box();
  refresh_draw_lists();
}

void Board::refresh_draw_lists() {
  draw_background_tiles_.clear();
  draw_foreground_tiles_.clear();
  for (i32 r = 0; r < rows_; ++r)
    for (i32 c = 0; c < columns_; ++c)
      if (TileCell* cl = cell(r, c)) {
        if (!cl->draw_under_water()) draw_foreground_tiles_.push(cl);
        else draw_background_tiles_.push(cl);
      }
}

bool Board::is_object_in_bounds(StageObject* obj) const { return obj->collides(bounding_box_); }

void Board::refresh_tiles() {
  StageData& sd = Stage::current()->stage_data();
  for (i32 i = 0; i < columns_; ++i)
    for (i32 j = 0; j < rows_; ++j)
      if (TileCell* c = cell(j, i))
        if (c->tile) c->tile = sd.tile(c->tile->tile_id);
}

i32 Board::collides(StageObject* obj, const OOBoundingBox& old_bb, const OOBoundingBox& new_bb, Vector2& ret_pt,
                    BoardPathNode*& ret_node, CollidingCorner& corner, Vector2& bb_point) {
  i32 count = 0;
  corner = CollidingCorner::Node;
  ret_node = nullptr;
  bb_point = Vector2();
  PathSegment ul(old_bb.p0, new_bb.p0), ur(old_bb.p1, new_bb.p1), ll(old_bb.p3, new_bb.p3), lr(old_bb.p2, new_bb.p2);
  f32 closest = 999999.0f;
  Vector2 pt;
  ret_pt = pt;
  for (QuadtreeNode* qn : obj->quadtree_nodes) {
    for (QuadtreeContainable* o : qn->object_lists[(u32)Stage::QUADTREE_PATH_LIST_IDX]) {
      BoardPathNode* pn = static_cast<BoardPathNode*>(o);
      const PathSegment& seg = *pn->value;
      if (ur.classify(seg) >= 0) continue;
      auto test = [&](const PathSegment& s, CollidingCorner c) {
        if (s.collides(seg, pt)) {
          f32 d = Vector2::distance(pt, s.p0());
          if (d < closest) {
            ret_node = pn;
            closest = d;
            ret_pt = pt;
            corner = c;
            count++;
            bb_point = s.p1();
          }
        }
      };
      test(ur, CollidingCorner::UpperRight);
      test(ul, CollidingCorner::UpperLeft);
      test(lr, CollidingCorner::LowerRight);
      test(ll, CollidingCorner::LowerLeft);
    }
  }
  if (!ret_node) return 0;
  return count;
}

bool Board::collides(StageObject* obj, const PathSegment& s1, IntPoint& pt, BoardPathNode*& ret_node) {
  collision_nodes_.clear();
  for (QuadtreeNode* qn : obj->quadtree_nodes)
    for (QuadtreeContainable* o : qn->object_lists[(u32)Stage::QUADTREE_PATH_LIST_IDX]) {
      BoardPathNode* pn = static_cast<BoardPathNode*>(o);
      if (s1.classify(*pn->value) >= 0) continue;
      if (s1.collides(*pn->value, pt)) collision_nodes_.push(pn);
    }
  if (collision_nodes_.empty()) return false;
  if (collision_nodes_.size() == 1) {
    ret_node = collision_nodes_[0];
  } else {
    f32 min_y = -1;
    for (u32 n = 1; n < collision_nodes_.size(); ++n) {  // starts at 1, as in the original
      f32 y = collision_nodes_[n]->value->p0().y, y2 = collision_nodes_[n]->value->p1().y;
      if (y2 < y) y = y2;
      if (min_y == -1 || y < min_y) {
        min_y = y;
        ret_node = collision_nodes_[n];
      }
    }
  }
  return true;
}

BoardPathNode* Board::path_collides_with_object(StageObject* obj) const {
  for (BoardPathNode* n : paths_->container)
    if (n->collides(*obj)) return n;
  return nullptr;
}

BoardPathNode* Board::path_collides_with_bounding_square(const BoundingSquare& bs) const {
  for (BoardPathNode* n : paths_->container)
    if (n->collides(bs)) return n;
  return nullptr;
}

BoardPathNode* Board::path_collides_with_vector(Vector2 p0, Vector2 p1) const {
  for (BoardPathNode* n : paths_->container)
    if (n->collides(p0, p1)) return n;
  return nullptr;
}

void Board::init_from_record(const Record& r) {
  columns_ = r.get_int("columns");
  rows_ = r.get_int("rows");
  const Record* tiles = r.select_record("Tiles");
  tiles_.clear();
  tiles_.resize((u32)(rows_ * columns_));
  update_bounding_box();
  delete paths_;
  paths_ = new BoardPath(quadtree_);
  if (tiles) {
    Array<const Record*> list;
    tiles->select("Tile", list);
    StageData& sd = Stage::current()->stage_data();
    for (const Record* t : list) {
      i32 bx = t->get_int("boardX"), by = t->get_int("boardY");
      if (bx < 0 || by < 0 || bx >= columns_ || by >= rows_) continue;
      set_cell(by, bx, make_ref<TileCell>(this, sd.tile(t->get_string("id")), bx, by));
    }
  }
  refresh_draw_lists();
}

}  // namespace snails
