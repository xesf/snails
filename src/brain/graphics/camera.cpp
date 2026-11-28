#include "graphics/camera.h"

#include "game_services.h"
#include "resources/resource_manager.h"

namespace brain {

void Camera2D::initialize() {
  origin = Vector2((f32)(services().screen_width / 2), (f32)(services().screen_height / 2));
  scale = Vector2(1, 1);
  update_transform();
}

void Camera2D::update_transform() {
  // Whole pixels, as in the original.
  Vector2 pos((f32)(i32)(-position.x - position_offset.x), (f32)(i32)(-position.y - position_offset.y));
  transform = Matrix::translation(pos.x, pos.y) * Matrix::rotation_z(rotation + rotation_offset) *
              Matrix::scale(scale.x, scale.y, 0) * Matrix::translation(origin.x, origin.y);
  transformed_position = pos + origin;
}

void Camera2D::update(const BrainGameTime& t) {
  effects_blender.update(t);
  position += effects_blender.position_v2();
  rotation += effects_blender.rotation;
  position_offset = effects_blender.virtual_position_v2();
  rotation_offset = effects_blender.virtual_rotation;
  scale += effects_blender.scale;
  update_transform();
}

BackgroundLayer::BackgroundLayer() : content_manager_id("temporary") {}

void BackgroundLayer::load_content(ResourceManager& rm) {
  String path = String::format("%s/%s", res_id.c_str(), sprite_id.c_str());
  sprite = rm.sprite(path, content_manager_id);
  if (!sprite) return;
  // The original also sets the shared sprite's LayerDepth and HasShadows; neither affects drawing here.
  set_size(Vector2((f32)sprite->width, (f32)sprite->height));
}

void BackgroundLayer::draw(SpriteBatch& sb) {
  if (!sprite) return;
  Address saved_address = sb.state().address;
  Filter saved_filter = sb.state().filter;
  sb.set_sampler(Address::Wrap, Filter::Linear);  // new SamplerState { AddressU/V = Wrap }: linear filtering
  sb.draw(sprite->texture, position, &drawing_rect_, Color::white());  // Sprite.Draw(position, rcSource)
  sb.set_sampler(saved_address, saved_filter);
}

void BackgroundLayer::init_from_record(const Record& r) {
  res_id = r.get_string("res", res_id);
  sprite_id = r.get_string("sprite", sprite_id);
  offset_x = r.get_float("offsetX", offset_x);
  offset_y = r.get_float("offsetY", offset_y);
  layer_depth = r.get_float("layerDepth", layer_depth);
  position = Vector2(r.get_float("x", position.x), r.get_float("y", position.y));
}

Record BackgroundLayer::to_record() const {
  Record r("Layer");
  r.add("res", FieldValue::str(res_id));
  r.add("sprite", FieldValue::str(sprite_id));
  r.add("offsetX", FieldValue::float32(offset_x));
  r.add("offsetY", FieldValue::float32(offset_y));
  r.add("layerDepth", FieldValue::float32(layer_depth));
  r.add("x", FieldValue::float32(position.x));
  r.add("y", FieldValue::float32(position.y));
  return r;
}

// --- RenderMask --------------------------------------------------------------------------------------

// The original's AlphaTestEffect projection is Translation(-0.5, -0.5) * RenderEffect.Projection: half a
// pixel more than everything else. The port drops the shared -0.5 (docs/PLAN.md), so the extra one stays.
static Matrix with_extra_half_pixel(const Matrix& projection) {
  return Matrix::translation(-0.5f, -0.5f) * projection;
}

void RenderMask::load_content(GfxDevice& dev, const Matrix& render_projection) {
  dev_ = &dev;
  batch_ = new SpriteBatch(dev);
  alpha_test_projection_ = with_extra_half_pixel(render_projection);
  target_ = dev.create_render_target((u32)services().screen_width, (u32)services().screen_height, true);
}

RenderMask* RenderMask::create_from_sprite(const Sprite* sprite, const Matrix& render_projection) {
  RenderMask* m = new RenderMask();
  m->sprite_ = sprite;
  m->alpha_test_projection_ = with_extra_half_pixel(render_projection);
  return m;
}

RenderMask::~RenderMask() {
  if (dev_ && target_) dev_->destroy_texture(target_);
  delete batch_;
}

SpriteBatchState RenderMask::mask_state(BlendMode blend) const {
  SpriteBatchState st;
  st.sort = SpriteSortMode::Immediate;
  st.blend = blend;
  st.program = Program::AlphaTest;
  st.stencil = StencilMode::Write;  // _stencilAlways: Always / Replace, reference 0
  st.stencil_ref = 0;
  st.transform = alpha_test_projection_;
  return st;
}

void RenderMask::begin_draw(GfxDevice& dev) {
  dev.set_render_target(target_);
  SpriteBatchState st;  // SpriteBatch.Begin(Immediate, AlphaBlend): its own default projection
  st.sort = SpriteSortMode::Immediate;
  st.transform = Matrix::orthographic_off_center(0, (f32)services().screen_width, (f32)services().screen_height, 0, -1, 1);
  batch_->begin(st);
}

void RenderMask::end_draw(GfxDevice& dev) {
  batch_->end();
  dev.set_render_target(BACKBUFFER);
  dev.clear(Color(0, 0, 0, 1), false, true, 0);  // Clear(ClearOptions.Stencil, ..., stencil 0)
  batch_->begin(mask_state(BlendMode::AlphaBlend));
  batch_->draw(target_, Vector2(), nullptr, Color::white());
  batch_->end();
}

void RenderMask::draw_sprite(const Sprite* s, Vector2 pos) { s->draw(*batch_, pos); }

void RenderMask::render(GfxDevice& dev) {
  // As in the original: the stencil is cleared to 1 and the shape written with reference 0, so later
  // drawing with Equal 0 lands inside the shape.
  dev.clear(Color(0, 0, 0, 1), false, true, 1);
  SpriteBatch sb(dev);
  sb.begin(mask_state(BlendMode::Opaque));
  if (sprite_) sprite_->draw(sb, position);
  sb.end();
}

// --- LineBatch ---------------------------------------------------------------------------------------

LineBatch::LineBatch(GfxDevice& dev, f32 alpha) : dev_(dev), alpha_(alpha) {
  u32 w, h;
  dev.target_size(w, h);
  projection_ = Matrix::orthographic_off_center(0, (f32)w, (f32)h, 0, 0, -1);
}

void LineBatch::batch(Vector2 p, Color c, f32) {
  Point& pt = points_.push();
  pt.p = p;
  pt.c = c;
}

void LineBatch::end() {
  if (points_.empty()) return;
  Matrix m = world * view * projection_;
  Array<Vertex> v;
  for (const Point& pt : points_) {
    Vector2 clip = m.transform(pt.p);
    // BasicEffect.Alpha scales the (premultiplied) vertex colour.
    v.push(Vertex{clip.x, clip.y, 0, 0, pack_color(pt.c * alpha_)});
  }
  dev_.draw_lines(v.data(), v.size());
}

}  // namespace brain
