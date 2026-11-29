#include "stages/background_layer.h"

#include "consts.h"
#include "stages/in_game_camera.h"
#include "stages/stage.h"

namespace snails {

SnailsBackgroundLayer::SnailsBackgroundLayer() { content_manager_id = resource_manager_ids::STAGE_THEME_RESOURCES; }

Ref<SnailsBackgroundLayer> SnailsBackgroundLayer::clone() const { return make_ref<SnailsBackgroundLayer>(*this); }

void SnailsBackgroundLayer::load_content(ResourceManager& rm) {
  BackgroundLayer::load_content(rm);
  Board& b = Stage::current()->board();
  if (size_mode_ == LayerSizeMode::FillBoard)
    set_size(Vector2((f32)b.width() * (1 + distance), (f32)b.height() * (1 + distance)));
  else if (sprite)
    set_size(Vector2((f32)sprite->frames[(u32)frame_nr_].rect.width, (f32)sprite->frames[(u32)frame_nr_].rect.height));
}

void SnailsBackgroundLayer::update(const BrainGameTime* t, bool allow_move) {
  Stage* stage = Stage::current();
  InGameCamera& cam = stage->camera();
  Vector2 origin = cam.origin;
  Vector2 cam_pos(cam.position.x / distance, cam.position.y / distance);
  cam_pos += Vector2(origin.x - origin.x / distance, origin.y - origin.y / distance) / cam.max_zoom_out();
  cam_pos += stage->background_layers_offset / scale_;
  world = Matrix::translation(-cam_pos.x / scale_, -cam_pos.y / scale_, 0) *
          Matrix::scale(scale_ * cam.scale.x, scale_ * cam.scale.y, 0) *
          Matrix::translation(cam.origin.x, cam.origin.y, 0);
  position = (move_offset_ + base_position_) / scale_;
  if (speed != 0 && allow_move && t) {
    move_offset_ += Vector2(speed * ((f32)t->elapsed_game().total_ms() / 100), 0.0f);
    if (position.x > (f32)stage->board().width() / scale_) {
      base_position_.x = -size().x * scale_;
      move_offset_ = Vector2();
    }
  }
}

void SnailsBackgroundLayer::draw(SpriteBatch& sb) {
  if (size_mode_ == LayerSizeMode::FillBoard) BackgroundLayer::draw(sb);
  else if (sprite) sprite->draw_no_round(sb, position, frame_nr_, 0, SPRITE_NONE, Color::white(), 1.0f);
}

void SnailsBackgroundLayer::init_from_record(const Record& r) {
  BackgroundLayer::init_from_record(r);
  layer_id = r.get_string("id", layer_id);
  layer_type = (LayerType)r.get_int("type", (i32)layer_type);
  distance = r.get_float("distance", distance);
  speed = r.get_float("speed", speed);
  frame_nr_ = r.get_int("frame", frame_nr_);
  size_mode_ = (LayerSizeMode)r.get_int("sizeMode", (i32)size_mode_);
  scale_ = r.get_float("scale", scale_);
  base_position_ = position;  // set by BackgroundLayer::init_from_record
}

}  // namespace snails
