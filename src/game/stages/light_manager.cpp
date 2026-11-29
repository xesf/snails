#include "stages/light_manager.h"

#include "game_services.h"
#include "gfx/sprite_batch.h"
#include "resources/resource_manager.h"

namespace snails {

Ref<LightSource> LightSource::clone() const {
  Ref<LightSource> c = make_ref<LightSource>();
  c->mask_sprite_ = mask_sprite_;
  c->mask_sprite_res_ = mask_sprite_res_;
  c->tint_sprite_res_ = tint_sprite_res_;
  c->color = color;
  c->id = id;
  c->position = position;
  c->rotation = rotation;
  c->scale = scale;
  c->state_ = state_;
  c->power = power;
  return c;
}

void LightSource::init_from_record(const Record& r) {
  id = r.get_string("id");
  mask_sprite_res_ = r.get_string("maskSprite");
  tint_sprite_res_ = r.get_string("tintSprite");
  color = r.get_color("color", Color());  // GetFieldValue<Color>("color"): missing is transparent black
}

void LightSource::load_content() {
  ResourceManager& rm = *services().resources;
  mask_sprite_ = rm.sprite(mask_sprite_res_, CACHE_TEMPORARY);
  if (!tint_sprite_res_.empty()) tint_sprite_ = rm.sprite(tint_sprite_res_, CACHE_TEMPORARY);
}

Color LightSource::color_with_power() const { return Color::from_vector4([&] {  // new Color(Color.ToVector4() * power)
    Vector4 v = color.to_vector4();
    return Vector4(v.x * power, v.y * power, v.z * power, v.w * power);
  }()); }

void LightSource::draw(SpriteBatch& sb) const {
  if (mask_sprite_) mask_sprite_->draw_scaled(sb, position, 0, rotation, scale.x, scale.y, Color::white());
}

void LightSource::draw_tint(SpriteBatch& sb) const {
  if (tint_sprite_) tint_sprite_->draw_scaled(sb, position, 0, rotation, scale.x, scale.y, color_with_power());
}

void LightManager::reset() {
  sources_.clear();
  light_enabled = false;
  light_color = Color(0, 0, 0, 255);
}

void LightManager::unload() {
  if (light_map_ && services().device) services().device->destroy_texture(light_map_);
  light_map_ = 0;
}

void LightManager::remove_light_source(LightSource* l) {
  for (u32 i = 0; i < sources_.size(); ++i)
    if (sources_[i] == l) {
      sources_.remove_at(i);
      return;
    }
}

void LightManager::update(const BrainGameTime&) {
  // LightSource.Update only runs effects, and no light source in the game has any; the map is built at
  // draw time (CreateMap ran from Update in the original, which draws the same frame).
}

void LightManager::create_map(const Matrix& stage_transform) {
  GfxDevice& dev = *services().device;
  const Rectangle& vp = services().viewport;
  if (!light_map_ || map_w_ != (u32)vp.width || map_h_ != (u32)vp.height) {
    unload();
    map_w_ = (u32)vp.width;
    map_h_ = (u32)vp.height;
    light_map_ = dev.create_render_target(map_w_, map_h_, false);
  }
  dev.set_render_target(light_map_);
  dev.clear(light_color, true, false, 0);
  SpriteBatch& sb = *services().sprite_batch;
  SpriteBatchState st;  // Begin(Immediate, _blendState, null, null, null, Camera.StageRenderEffect)
  st.sort = SpriteSortMode::Immediate;
  st.blend = BlendMode::LightMask;
  st.transform = stage_transform;
  sb.begin(st);
  for (LightSource* l : sources_)
    if (l->is_on()) l->draw(sb);
  sb.end();
  dev.set_render_target(services().current_target);
  dev.set_viewport(vp);
}

void LightManager::draw(const Matrix& stage_transform) {
  if (!light_enabled) return;
  SpriteBatch& sb = *services().sprite_batch;
  SpriteBatchState st;  // tint the lights: Begin(Immediate, AlphaBlend, .., Camera.StageRenderEffect)
  st.sort = SpriteSortMode::Immediate;
  st.blend = BlendMode::AlphaBlend;
  st.transform = stage_transform;
  sb.begin(st);
  for (LightSource* l : sources_)
    if (l->is_on()) l->draw_tint(sb);
  sb.end();
  if (light_color.a == 0) return;  // the original cleared the map to transparent and drew nothing on it
  create_map(stage_transform);
  SpriteBatchState ms;  // Begin(Immediate, AlphaBlend, CurrentSampler, .., BrainGame.RenderEffect)
  ms.sort = SpriteSortMode::Immediate;
  ms.blend = BlendMode::AlphaBlend;
  ms.transform = services().render_transform;
  sb.begin(ms);
  sb.draw(light_map_, services().screen_rectangle, nullptr, Color::white());
  sb.end();
}

}  // namespace snails
