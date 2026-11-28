#include "space/quadtree.h"

namespace brain {

namespace {
template <typename T>
bool list_contains(const Array<T*>& a, const T* x) {
  for (const T* e : a)
    if (e == x) return true;
  return false;
}
template <typename T>
void list_remove(Array<T*>& a, const T* x) {  // List.Remove: the first match, order kept
  for (u32 i = 0; i < a.size(); ++i)
    if (a[i] == x) {
      for (u32 k = i; k + 1 < a.size(); ++k) a[k] = a[k + 1];
      a.pop();
      return;
    }
}
}  // namespace

QuadtreeNode::QuadtreeNode(Vector2 ul, Vector2 lr, QuadtreeNode* parent, Quadtree* owner)
    : bounding_box(ul, lr), owner_(owner) {
  (void)parent;  // ParentNode is never read in the original
  object_lists.resize((u32)owner->object_lists_per_node);
}

QuadtreeNode::~QuadtreeNode() {
  for (QuadtreeNode* n : nodes_) delete n;
}

void QuadtreeNode::put_object(QuadtreeContainable* obj, i32 list_idx) {
  object_lists[(u32)list_idx].push(obj);
  obj->has_quadtree_nodes = true;
  obj->quadtree_nodes.push(this);
  obj->object_list_idx = list_idx;
  object_count_++;
}

void QuadtreeNode::add_object(QuadtreeContainable* obj, i32 list_idx) {
  if (is_leaf()) {
    if (object_count_ < owner_->max_objects_per_node || bounding_box.width() < (f32)owner_->min_node_width ||
        bounding_box.height() < (f32)owner_->min_node_height) {
      put_object(obj, list_idx);
      return;
    }
    split();
    reassign_objects_to_child_nodes();
  }
  assign_object_to_child_node(obj, list_idx);
}

void QuadtreeNode::split() {
  f32 w = bounding_box.width() / 2, h = bounding_box.height() / 2;
  f32 x = bounding_box.upper_left.x, y = bounding_box.upper_left.y;
  nodes_[0] = new QuadtreeNode(Vector2(x, y), Vector2(x + w, y + h), this, owner_);
  nodes_[1] = new QuadtreeNode(Vector2(x + w, y), Vector2(x + w * 2, y + h), this, owner_);
  nodes_[2] = new QuadtreeNode(Vector2(x, y + h), Vector2(x + w, y + h * 2), this, owner_);
  nodes_[3] = new QuadtreeNode(Vector2(x + w, y + h), Vector2(x + w * 2, y + h * 2), this, owner_);
}

void QuadtreeNode::reassign_objects_to_child_nodes() {
  for (Array<QuadtreeContainable*>& list : object_lists) {
    for (u32 i = 0; i < list.size(); ++i) {
      list_remove(list[i]->quadtree_nodes, this);
      assign_object_to_child_node(list[i], list[i]->object_list_idx);
    }
    list.clear();
  }
  object_count_ = 0;
}

void QuadtreeNode::assign_object_to_child_node(QuadtreeContainable* obj, i32 list_idx) {
  for (QuadtreeNode* n : nodes_)
    if (obj->collides(n->bounding_box)) n->add_object(obj, list_idx);
}

void QuadtreeNode::remove_object(QuadtreeContainable* obj) {
  list_remove(object_lists[(u32)obj->object_list_idx], obj);
  object_count_--;  // as in the original, even if the object was not in the list
}

void QuadtreeNode::do_collisions(const BoundingSquare& bs, i32 list_idx, Array<QuadtreeContainable*>& out) {
  for (QuadtreeContainable* obj : object_lists[(u32)list_idx])
    if (obj->collides(bs) && !list_contains(out, obj)) out.push(obj);
  if (!is_leaf())
    for (QuadtreeNode* n : nodes_)
      if (n->bounding_box.collides(bs)) n->do_collisions(bs, list_idx, out);
}

void QuadtreeNode::do_collisions(QuadtreeContainable* obj, i32 list_idx, Array<QuadtreeContainable*>* out) {
  Array<QuadtreeContainable*>& list = object_lists[(u32)list_idx];
  for (u32 i = 0; i < list.size(); ++i) {
    QuadtreeContainable* other = list[i];
    if (obj != other && obj->should_test_collisions() && other->should_test_collisions() && other->collides(*obj)) {
      if (out) out->push(other);
      else obj->on_collide(*other, list_idx);
    }
  }
}

bool QuadtreeNode::holds(const QuadtreeContainable* obj) const {
  for (const Array<QuadtreeContainable*>& list : object_lists)
    if (list_contains(list, obj)) return true;
  return false;
}

bool QuadtreeNode::find(const QuadtreeContainable* obj) const {
  if (holds(obj)) return true;
  if (!is_leaf())
    for (QuadtreeNode* n : nodes_)
      if (n->find(obj)) return true;
  return false;
}

bool QuadtreeNode::check_integrity() const {
  i32 count = 0;
  for (const Array<QuadtreeContainable*>& list : object_lists) {
    count += (i32)list.size();
    for (const QuadtreeContainable* o : list) {
      u32 dup = 0;
      for (const QuadtreeContainable* p : list) dup += p == o;
      if (dup > 1 || !o->collides(bounding_box) || !list_contains(o->quadtree_nodes, this)) return false;
      for (const QuadtreeNode* n : o->quadtree_nodes)
        if (!n->holds(o)) return false;
    }
  }
  if (count != object_count_ || (!is_leaf() && count > 0)) return false;
  if (!is_leaf())
    for (QuadtreeNode* n : nodes_)
      if (!n->check_integrity()) return false;
  return true;
}

Quadtree::Quadtree(const BoundingSquare& bb, i32 max_objects, i32 min_w, i32 min_h, i32 lists)
    : max_objects_per_node(max_objects), min_node_width(min_w), min_node_height(min_h), object_lists_per_node(lists) {
  root_ = new QuadtreeNode(bb.upper_left, bb.lower_right, nullptr, this);
}

void Quadtree::add_object(QuadtreeContainable* obj, i32 list_idx) {
  root_->add_object(obj, list_idx);
  obj->quadtree = this;
}

void Quadtree::object_moved(QuadtreeContainable* obj) {
  if (!obj->has_quadtree_nodes) return;
  if (obj->quadtree_nodes.size() == 1 && obj->is_contained(*obj->quadtree_nodes[0])) return;
  remove_object(obj);
  add_object(obj, obj->object_list_idx);
}

void Quadtree::remove_object(QuadtreeContainable* obj) {
  if (obj->quadtree && obj->has_quadtree_nodes)
    for (QuadtreeNode* n : obj->quadtree_nodes) n->remove_object(obj);
  obj->quadtree = nullptr;
  obj->quadtree_nodes.clear();
  obj->has_quadtree_nodes = false;
}

void Quadtree::colliding_objects(const BoundingSquare& bs, i32 list_idx, Array<QuadtreeContainable*>& out) {
  out.clear();
  root_->do_collisions(bs, list_idx, out);
}

void Quadtree::colliding_objects(QuadtreeContainable* obj, i32 list_idx, Array<QuadtreeContainable*>& out) {
  out.clear();
  for (QuadtreeNode* n : obj->quadtree_nodes) n->do_collisions(obj, list_idx, &out);
}

void Quadtree::do_collisions(QuadtreeContainable* obj, i32 list_idx) {
  if (!obj->should_test_collisions()) return;
  Array<QuadtreeNode*> nodes = obj->quadtree_nodes;  // callbacks may move objects
  for (QuadtreeNode* n : nodes) n->do_collisions(obj, list_idx, nullptr);
}

}  // namespace brain
