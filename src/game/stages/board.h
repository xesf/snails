#pragma once
// Port of SnailsEngine/Stages: Tile, TileCell, TileCellCoords, PathSegment, BoardPath, BoardPathNode,
// TileFragments and Board.
//
// Ownership: tiles are StageData templates shared by every cell that shows them. Path segments are shared
// by the cell that made them and the path node that holds them (Ref). Path nodes live as long as the
// board (BoardPath keeps every node it created, so the raw Next/Previous links never dangle); Container
// lists the nodes in use, in the original's order.

#include "consts.h"
#include "graphics/object2d.h"
#include "graphics/sprite_animation.h"
#include "space/quadtree.h"

namespace snails {

using namespace brain;

class Stage;
class StageObject;

namespace walk_flags {  // [Flags] WalkFlags
enum : u32 {
  None = 0, Left = 0x1, Top = 0x2, Right = 0x4, Bottom = 0x8, All = 0xF, ULCorner = 0x10, URCorner = 0x20, LRCorner = 0x40,
  LLCorner = 0x80, MaxFlag = 0xFF
};
}
typedef u32 WalkFlags;

enum class PathBehaviour : u8 { None = 0, Walk = 1, Invert = 2, WalkCW = 3, WalkCCW = 4 };
enum class PathSegmentBehavior : u8 { None = 0, Walkable = 1, ReverseWalk = 2, WalkableCW = 3, WalkableCCW = 4 };
enum class CollidingCorner : u8 { Node, UpperLeft, UpperRight, LowerLeft, LowerRight };  // MovingObject.CollidingCorner

struct IntPoint {  // XNA Point
  i32 x = 0, y = 0;
};

class Tile : public Object2D {
 public:
  static constexpr f32 TILE_LAYER_DEPTH = 0.2f;
  PathBehaviour left_path = PathBehaviour::None, top_path = PathBehaviour::None, right_path = PathBehaviour::None,
                bottom_path = PathBehaviour::None;
  WalkFlags walk_flags = walk_flags::None;
  String tile_id;  // _id
  String content_manager_id;
  i32 style_group_id = 0;
  bool draw_under_water = false;
  ThemeType valid_themes = ThemeType::All;

  Tile();
  // Tile.Empty(): a tile without a sprite that is not breakable, such as the one under a box
  // deployed at runtime. The original made a new one per call; they are all alike, so one is shared.
  static const Tile* empty();
  bool is_breakable() const { return breakable_; }
  void load_content();
  void draw(Vector2 pos) const;
  void draw_shadow(Vector2 pos) const;
  void init_from_record(const Record& r) override;

 private:
  bool breakable_ = true;
};

struct TileCellCoords {
  i32 col_index = 0, row_index = 0;
};

class PathSegment : public RefCounted {
 public:
  enum class SegmentType : u8 { None, Floor, RightWall, LeftWall, Ceiling };
  PathSegmentBehavior behavior = PathSegmentBehavior::None;
  bool floor_is_breakable = true;

  PathSegment(Vector2 p0, Vector2 p1) : PathSegment(p0, p1, PathSegmentBehavior::None, true) {}
  PathSegment(Vector2 p0, Vector2 p1, PathSegmentBehavior behavior, bool floor_is_breakable);
  Vector2 p0() const { return p0_; }
  Vector2 p1() const { return p1_; }
  Vector2 normal() const { return normal_; }
  f32 length() const { return length_; }
  f32 rotation() const { return rotation_; }  // with the vector (1, 0)
  SegmentType wall_type() const { return wall_type_; }
  Vector2 center() const { return center_; }
  bool same_points(const PathSegment& o) const { return p0_ == o.p0_ && p1_ == o.p1_; }  // operator ==
  bool intersects(const BoundingSquare& bs) const;
  bool intersection(const PathSegment& s1, IntPoint& pt) const;
  bool intersection(const PathSegment& s1, Vector2& pt) const;
  bool collides(const PathSegment& other, IntPoint& pt) const { return intersection(other, pt); }
  bool collides(const PathSegment& other, Vector2& pt) const { return intersection(other, pt); }
  f32 classify(const PathSegment& s) const;

 private:
  Vector2 p0_, p1_, normal_, center_;
  f32 length_ = 0, rotation_ = 0;
  SegmentType wall_type_ = SegmentType::None;
};

// PathSegment == PathSegment in the original: same object, or both non-null with the same points.
inline bool segments_equal(const PathSegment* a, const PathSegment* b) {
  if (a == b) return true;
  if (!a || !b) return false;
  return a->same_points(*b);
}

class BoardPathNode : public RefCounted, public QuadtreeContainable {
 public:
  BoardPathNode* next = nullptr;
  BoardPathNode* previous = nullptr;
  Ref<PathSegment> value;

  explicit BoardPathNode(Ref<PathSegment> seg, BoardPathNode* prev = nullptr) : previous(prev), value(move(seg)) {}
  bool should_test_collisions() const override { return true; }
  bool collides(const QuadtreeContainable& obj) const override;
  bool collides(const BoundingSquare& bs) const override { return value ? value->intersects(bs) : false; }
  bool collides(Vector2 p0, Vector2 p1) const override;
  bool is_contained(const QuadtreeNode& node) const override;
  void on_collide(QuadtreeContainable&, i32) override {}
  bool contains(Vector2) const override { return false; }
};

class BoardPath {
 public:
  Array<BoardPathNode*> container;

  explicit BoardPath(Quadtree* quadtree = nullptr) : quadtree_(quadtree) {}
  void clear() { container.clear(); }
  BoardPathNode* add_path_node(Ref<PathSegment> seg);
  BoardPathNode* add_next_to_path_node(BoardPathNode* node, Ref<PathSegment> seg);
  void remove(BoardPathNode* node);
  void remove_coincident(BoardPathNode* node);
  BoardPathNode* find_node(Vector2 p) const;
  bool exists_node(const BoardPathNode* n) const;
  BoardPathNode* find_segment_node(const PathSegment* seg) const;

 private:
  void remove_from_container(BoardPathNode* node);
  Quadtree* quadtree_;
  Array<Ref<BoardPathNode>> all_;  // keeps removed nodes alive while links may still name them
};

class Board;

class TileCell : public RefCounted {
 public:
  i32 board_x = 0, board_y = 0;
  Vector2 position;
  const Tile* tile = nullptr;
  Ref<PathSegment> segments[4];  // top, right, bottom, left; all null after SetTile(null)

  TileCell(Board* board, const Tile* tile, i32 col, i32 row);
  i32 width() const;
  i32 height() const;
  PathSegment* top_segment() const { return segments[0].get(); }
  PathSegment* right_segment() const { return segments[1].get(); }
  PathSegment* bottom_segment() const { return segments[2].get(); }
  PathSegment* left_segment() const { return segments[3].get(); }
  bool draw_under_water() const { return tile && tile->draw_under_water; }
  void set_tile(const Tile* t);
  bool is_empty() const { return tile == nullptr; }
  void compute_segments();
  void break_tile();  // Break(): throws the tile's fragments

 private:
  Board* board_;
};

class TileFragments {
 public:
  void load_content();
  void init_from_record(const Record& r);
  const Sprite* fragment_sprite(i32 style_group_id) const;

 private:
  struct FragmentData {
    String res, sprite;
    i32 style_group_id = 0;
  };
  Array<FragmentData> data_;
  Array<const Sprite*> sprites_;
};

class Board {
 public:
  static constexpr i32 MINIMUM_BOARD_COLS = 19, MINIMUM_BOARD_ROWS = 12;

  Board() : Board(MINIMUM_BOARD_COLS, MINIMUM_BOARD_ROWS) {}
  Board(i32 columns, i32 rows);
  ~Board();
  Board(const Board&) = delete;
  Board& operator=(const Board&) = delete;

  i32 columns() const { return columns_; }
  i32 rows() const { return rows_; }
  i32 tile_width() const;
  i32 tile_height() const;
  i32 width() const { return columns_ * tile_width(); }
  i32 height() const { return rows_ * tile_height(); }
  const BoundingSquare& bounding_box() const { return bounding_box_; }
  Quadtree& quadtree() { return *quadtree_; }
  BoardPath& paths() { return *paths_; }
  TileCell* cell(i32 row, i32 col) const { return tiles_[(u32)(row * columns_ + col)].get(); }  // Tiles[row, col]

  void update_bounding_box();
  void add_object_to_quadtree(StageObject* obj, i32 list_idx);
  void remove_object_from_quadtree(StageObject* obj);
  void reposition_object_in_quadtree(StageObject* obj);
  void load_content();
  void update(const BrainGameTime& t);
  void draw_background(bool shadow);
  void draw(bool shadow);

  void compute_paths();
  void add_path_segments(const Array<Ref<PathSegment>>& segs);
  Array<Ref<PathSegment>> remove_path_segments(const Array<Ref<PathSegment>>& segs);
  void remove_coincident_path_segments();
  TileCell* set_tile_at_without_paths(const Tile* tile, i32 col, i32 row);
  void set_tile_at(const Tile* tile, i32 col, i32 row);
  void set_tile_at(const Tile* tile, i32 col, i32 row, Array<Ref<PathSegment>>& segs);
  void set_tile_at(i32 style_group_id, i32 col, i32 row);  // the stage editor's auto-tiling
  void remove_cell_at(i32 col, i32 row);
  void remove_tile_at(i32 col, i32 row);

  TileCellCoords coords_from_position(Vector2 pos) const;
  TileCell* tile_cell_at(Vector2 v) const;
  const Tile* tile_at(Vector2 v) const;
  const Tile* tile_at(i32 row, i32 col) const;
  void resize(i32 cols, i32 rows);
  bool is_object_in_bounds(StageObject* obj) const;
  void refresh_tiles();

  i32 collides(StageObject* obj, const OOBoundingBox& bb_old, const OOBoundingBox& bb_new, Vector2& intersect_pt,
               BoardPathNode*& node, CollidingCorner& corner, Vector2& bb_colliding_point);
  bool collides(StageObject* obj, const PathSegment& s1, IntPoint& pt, BoardPathNode*& node);
  BoardPathNode* path_collides_with_object(StageObject* obj) const;
  BoardPathNode* path_collides_with_bounding_square(const BoundingSquare& bs) const;
  BoardPathNode* path_collides_with_vector(Vector2 p0, Vector2 p1) const;

  void init_from_record(const Record& r);

 private:
  Array<Ref<PathSegment>> tile_segments_to_add(TileCell* cell, bool only_open_sides, bool with_inverted);
  Array<Ref<PathSegment>> all_segments();
  BoardPathNode* linked_node(BoardPathNode* node, BoardPathNode* linked, BoardPathNode* new_node);
  void refresh_draw_lists();
  void set_cell(i32 row, i32 col, Ref<TileCell> c) { tiles_[(u32)(row * columns_ + col)] = move(c); }

  i32 columns_, rows_;
  Array<Ref<TileCell>> tiles_;
  BoardPath* paths_ = nullptr;
  Array<BoardPath*> old_paths_;  // ComputePaths replaces the path set; old nodes may still be linked
  BoundingSquare bounding_box_;
  Quadtree* quadtree_ = nullptr;
  Array<Quadtree*> old_quadtrees_;
  Ref<SpriteAnimation> arrow_animation_;
  Array<TileCell*> draw_background_tiles_, draw_foreground_tiles_;
  Array<BoardPathNode*> node_add_list_;
  Array<BoardPathNode*> collision_nodes_;
};

}  // namespace snails
