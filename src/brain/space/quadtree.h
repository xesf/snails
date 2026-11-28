#pragma once
// Port of BrainEngine.SpacePartitioning: Quadtree, QuadtreeNode, IQuadtreeContainable.
// Object lists keep C# List order (collision callbacks fire in insertion order).

#include "collision/collision.h"

namespace brain {

class Quadtree;
class QuadtreeNode;

class QuadtreeContainable {  // IQuadtreeContainable
 public:
  virtual ~QuadtreeContainable() = default;
  Quadtree* quadtree = nullptr;
  Array<QuadtreeNode*> quadtree_nodes;
  bool has_quadtree_nodes = false;  // the original's QuadtreeNodes != null
  i32 object_list_idx = 0;

  virtual bool should_test_collisions() const = 0;
  virtual bool collides(const QuadtreeContainable& obj) const = 0;
  virtual bool collides(const BoundingSquare& bs) const = 0;
  virtual bool collides(Vector2 p0, Vector2 p1) const = 0;  // line
  virtual bool is_contained(const QuadtreeNode& node) const = 0;
  virtual void on_collide(QuadtreeContainable& obj, i32 list_idx) = 0;
  virtual bool contains(Vector2 p) const = 0;
};

class QuadtreeNode {
 public:
  QuadtreeNode(Vector2 ul, Vector2 lr, QuadtreeNode* parent, Quadtree* owner);
  ~QuadtreeNode();
  BoundingSquare bounding_box;
  Array<Array<QuadtreeContainable*>> object_lists;
  bool is_leaf() const { return nodes_[0] == nullptr; }
  i32 object_count() const { return object_count_; }

  void put_object(QuadtreeContainable* obj, i32 list_idx);
  void add_object(QuadtreeContainable* obj, i32 list_idx);
  void remove_object(QuadtreeContainable* obj);
  void do_collisions(const BoundingSquare& bs, i32 list_idx, Array<QuadtreeContainable*>& out);
  void do_collisions(QuadtreeContainable* obj, i32 list_idx, Array<QuadtreeContainable*>* out);
  bool find(const QuadtreeContainable* obj) const;
  bool check_integrity() const;  // AssertNodeIntegrity, as a test helper

 private:
  void split();
  void reassign_objects_to_child_nodes();
  void assign_object_to_child_node(QuadtreeContainable* obj, i32 list_idx);
  bool holds(const QuadtreeContainable* obj) const;
  Quadtree* owner_;
  QuadtreeNode* nodes_[4] = {nullptr, nullptr, nullptr, nullptr};
  i32 object_count_ = 0;
};

class Quadtree {
 public:
  i32 max_objects_per_node, min_node_width, min_node_height, object_lists_per_node;

  Quadtree(const BoundingSquare& bb, i32 max_objects, i32 min_w, i32 min_h, i32 lists);
  ~Quadtree() { delete root_; }
  Quadtree(const Quadtree&) = delete;
  Quadtree& operator=(const Quadtree&) = delete;

  void add_object(QuadtreeContainable* obj, i32 list_idx);
  void object_moved(QuadtreeContainable* obj);
  void remove_object(QuadtreeContainable* obj);
  void colliding_objects(const BoundingSquare& bs, i32 list_idx, Array<QuadtreeContainable*>& out);
  void colliding_objects(QuadtreeContainable* obj, i32 list_idx, Array<QuadtreeContainable*>& out);
  void do_collisions(QuadtreeContainable* obj, i32 list_idx);
  bool find(const QuadtreeContainable* obj) const { return root_->find(obj); }
  bool is_object_in_bounds(const QuadtreeContainable* obj) const { return obj->collides(root_->bounding_box); }
  bool check_integrity() const { return root_->check_integrity(); }
  const QuadtreeNode& root() const { return *root_; }

 private:
  QuadtreeNode* root_;
};

}  // namespace brain
