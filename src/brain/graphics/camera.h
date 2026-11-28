#pragma once
// Ports of BrainEngine.Graphics: Camera2D, BackgroundLayer, RenderMask and LineBatch.

#include "effects/transform_effects.h"

namespace brain {

class ResourceManager;

class Camera2D {
 public:
  Vector2 position;
  Vector2 position_offset;  // from the blender's virtual position (shake)
  f32 rotation = 0;
  f32 rotation_offset = 0;
  Vector2 origin;
  Vector2 scale{1, 1};
  Matrix transform = Matrix::identity();
  f32 move_speed = 0;
  Vector2 transformed_position;
  TransformBlender effects_blender;

  virtual ~Camera2D() = default;
  virtual void initialize();  // origin at the screen centre
  void update_transform();
  virtual void update(const BrainGameTime& t);
  virtual void zoom(f32 s) { scale = Vector2(scale.x * s, scale.y * s); }
};

class BackgroundLayer {
 public:
  String content_manager_id;  // "temporary" by default
  String res_id, sprite_id;
  f32 offset_x = 0, offset_y = 0, layer_depth = 0;
  const Sprite* sprite = nullptr;
  Vector2 position;

  BackgroundLayer();
  virtual ~BackgroundLayer() = default;
  Vector2 size() const { return size_; }
  void set_size(Vector2 s) { size_ = s; drawing_rect_ = Rectangle(0, 0, (i32)s.x, (i32)s.y); }
  const Rectangle& drawing_rect() const { return drawing_rect_; }
  virtual void load_content(ResourceManager& rm);
  virtual void update(const BrainGameTime&) {}
  // Draws the source rectangle (0, 0, size) with Wrap addressing, then restores the previous sampler.
  virtual void draw(SpriteBatch& sb);
  virtual void init_from_record(const Record& r);
  virtual Record to_record() const;

 private:
  Vector2 size_;
  Rectangle drawing_rect_;
};

// Stencil mask: shapes drawn into it limit later drawing (StencilMode::Equal).
class RenderMask {
 public:
  Vector2 position;

  void load_content(GfxDevice& dev, const Matrix& render_projection);
  static RenderMask* create_from_sprite(const Sprite* sprite, const Matrix& render_projection);
  ~RenderMask();
  // The DepthStencilState screens use to draw through the mask (Equal, reference 0).
  StencilMode state_mode() const { return StencilMode::Equal; }
  u8 state_ref() const { return 0; }
  void begin_draw(GfxDevice& dev);
  void end_draw(GfxDevice& dev);
  void draw_sprite(const Sprite* s, Vector2 pos);
  void render(GfxDevice& dev);  // writes the sprite's shape into the stencil buffer

 private:
  SpriteBatchState mask_state(BlendMode blend) const;
  const Sprite* sprite_ = nullptr;
  Matrix alpha_test_projection_ = Matrix::identity();
  SpriteBatch* batch_ = nullptr;
  GfxDevice* dev_ = nullptr;
  TextureId target_ = 0;
};

class LineBatch {
 public:
  LineBatch(GfxDevice& dev, f32 alpha);
  Matrix world = Matrix::identity(), view = Matrix::identity();
  void begin() { points_.clear(); }
  void batch(Vector2 a, Vector2 b, Color c, f32 depth = 0) { batch(a, c, depth); batch(b, c, depth); }
  void batch(Vector2 a, Color ca, Vector2 b, Color cb, f32 depth = 0) { batch(a, ca, depth); batch(b, cb, depth); }
  void batch(Vector2 p, Color c, f32 depth = 0);
  void end();

 private:
  struct Point {
    Vector2 p;
    Color c;
  };
  GfxDevice& dev_;
  f32 alpha_;
  Matrix projection_;
  Array<Point> points_;
};

}  // namespace brain
