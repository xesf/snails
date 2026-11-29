#pragma once
// Port of SnailsEngine/ToolObjects: ToolObject (a tools-menu entry and its placement rules), ToolCrate
// and the tools that place each object (box, copper, the dynamite boxes, the directional boxes, salt,
// vitamin, apple, dynamite and trampoline).

#include "graphics/object2d.h"
#include "resources/text_font.h"
#include "stages/stage_object.h"

namespace snails {

class BoardPathNode;

enum class ToolObjectType : i8 {
  None = -1, Box = 0, Salt, Vitamin, Trampoline, Copper, Dynamite, Apple, DynamiteBox, DynamiteBoxTriggered,
  DirectionalBoxCW, DirectionalBoxCCW, EndMission
};
ToolObjectType parse_tool_object_type(StrView name, ToolObjectType def = ToolObjectType::None);  // ignore case

class ToolObject : public Object2D {
 public:
  static constexpr f32 ICON_LAYER_DEPTH = 0.82f;
  ToolObjectType type = ToolObjectType::None;
  const TextFont* font = nullptr;
  Color cursor_draw_blend_color;
  i32 toolbox_index = 0;
  bool snap_it = false;
  String object_id;
  const Sprite* icon_sprite = nullptr;    // the icon in the tools menu
  const Sprite* object_sprite = nullptr;  // drawn with the cursor
  BoundingSquare selection_frame;

  explicit ToolObject(ToolObjectType t);
  ~ToolObject() override = default;
  static ToolObject* create(ToolObjectType type);  // null for tools not ported yet
  ToolObject* clone() const;
  virtual void copy(const ToolObject& other);

  i32 quantity() const { return quantity_; }
  void set_quantity(i32 v);
  bool selected() const { return selected_; }
  void set_selected(bool v);
  bool with_enough_quantity() const { return (quantity_ > 0 && with_quantity_) || !with_quantity_; }
  bool is_selectable() const { return quantity_ > 0 || (quantity_ == 0 && !with_quantity_); }
  f32 width() const { return (f32)sprite()->frames[0].rect.width; }
  f32 height() const { return (f32)sprite()->frames[0].rect.height; }

  virtual void on_select();
  virtual void load_content();
  virtual void draw();
  virtual void set_tool_position(Vector2 pos);  // SetPosition
  virtual bool is_valid_at_position(Vector2 position);
  virtual void action(Vector2 position);
  virtual void draw_cursor(Vector2 position, bool enabled);
  virtual void set_cursor_on_board(bool enabled);
  bool is_tool_shortcut_pressed() const;
  void init_from_record(const Record& r) override;
  static const char* tool_type_to_string(ToolObjectType type);

 protected:
  BoundingSquare transform_bb(Vector2 position) const { return object_sprite->bounding_box().transform(position); }
  BoardPathNode* nearest_clicked_path(const BoundingSquare& bs, Vector2 click) const;
  i32 shortcut_frame_idx_ = 0;
  u64 shortcut_key_ = 0;
  bool allow_on_paths_ = false;
  bool with_quantity_ = true;
  const Sprite *sprite_when_selected_ = nullptr, *sprite_when_unselected_ = nullptr, *sprite_out_of_stock_ = nullptr,
               *sprite_out_of_stock_cross_ = nullptr, *sprite_shortcut_keys_ = nullptr;
  Vector2 counter_pos_{5, 30};

 private:
  String quantity_string_;
  i32 quantity_ = 0;
  Vector2 icon_position_, quantity_position_, shortcut_key_position_;
  bool selected_ = false;
  String on_use_sound_res_;
  Ref<Sample> tool_selection_, tool_use_sound_;
};

class ToolCrate : public ToolObject {
 public:
  explicit ToolCrate(ToolObjectType t);
  void action(Vector2 position) override;
  bool is_valid_at_position(Vector2 position) override;

 private:
  const char* crate_object_id_ = nullptr;  // the box in the StageData object list
};

class ToolSalt : public ToolObject {
 public:
  static constexpr const char* ID = "TOOL_SALT";
  ToolSalt() : ToolObject(ToolObjectType::Salt) {}
  void load_content() override;
  void action(Vector2 position) override;
  bool is_valid_at_position(Vector2 position) override;
  void update(const BrainGameTime& t) override { hot_spot_rotation_ += 0.03f * (f32)t.elapsed_game().total_ms(); }
  void draw_cursor(Vector2 position, bool enabled) override;
  void set_cursor_on_board(bool enabled) override;

 private:
  BoundingSquare hot_spot(f32 x, f32 y) const {
    return BoundingSquare(Vector2(x + bs_hot_spot_.upper_left.x, y + bs_hot_spot_.upper_left.y), bs_hot_spot_.width(), bs_hot_spot_.height());
  }
  BoundingSquare bs_hot_spot_;
  const Sprite* hot_spot_sprite_ = nullptr;
  f32 hot_spot_rotation_ = 0;
};

// ToolVitamin, ToolApple: drop the object where the cursor is.
class ToolDropObject : public ToolObject {
 public:
  ToolDropObject(ToolObjectType t, const char* object) : ToolObject(t), object_(object) {}
  void action(Vector2 position) override;

 private:
  const char* object_;
};

class ToolDynamite : public ToolObject {
 public:
  static constexpr const char* ID = "TOOL_DYNAMITE";
  ToolDynamite() : ToolObject(ToolObjectType::Dynamite) {}
  void load_content() override;
  void action(Vector2 position) override;
  void on_select() override;
  void update(const BrainGameTime& t) override { hot_spot_rotation_ += 0.01f * (f32)t.elapsed_game().total_ms(); }
  void draw_cursor(Vector2 position, bool enabled) override;

 private:
  const Sprite* hot_spot_sprite_ = nullptr;
  f32 hot_spot_rotation_ = 0;
  Ref<StageObject> dynamite_;  // drawn with the cursor
};

class ToolTrampoline : public ToolObject {
 public:
  static constexpr const char* ID = "TOOL_TRAMPOLINE";
  ToolTrampoline() : ToolObject(ToolObjectType::Trampoline) {}
  void on_select() override;
  void action(Vector2 position) override;
  void draw_cursor(Vector2 position, bool enabled) override;

 private:
  Ref<StageObject> trampoline_;
};

class ToolBox : public ToolCrate {
 public:
  static constexpr const char* ID = "TOOL_BOX";
  ToolBox() : ToolCrate(ToolObjectType::Box) {}
};

}  // namespace snails
