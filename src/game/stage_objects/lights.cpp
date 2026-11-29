#include "stage_objects/lights.h"

#include <math.h>
#include <string.h>
#include <strings.h>

#include "brain_game.h"
#include "consts.h"
#include "core/log.h"
#include "game_services.h"
#include "resources/resource_manager.h"
#include "stage_objects/explosion.h"
#include "stages/stage.h"
#include "stages/stage_data.h"

namespace snails {

// --- SingleLightEmitter ------------------------------------------------------------------------------

void SingleLightEmitter::copy(const StageObject& other) {
  StageObject::copy(other);
  const SingleLightEmitter& o = static_cast<const SingleLightEmitter&>(other);
  light_source_id_ = o.light_source_id_;
  state = o.state;
  light_mask_scale_ = o.light_mask_scale_;
}

void SingleLightEmitter::initialize() {
  StageObject::initialize();
  light_ = make_ref<LightSource>();  // StageData.GetLightSource(id): a clone of the stage data's light
  if (const Record* r = Stage::current()->stage_data().light_source_record(light_source_id_)) {
    light_->init_from_record(*r);
    light_->load_content();
  } else {
    BRAIN_LOG_ERROR("light source %s not found in the stage data", light_source_id_.c_str());
  }
  light_->scale = light_mask_scale_;
  update_bounding_box();  // the original's Position setter kept it current
  light_->position = bounding_box.center();
}

void SingleLightEmitter::stage_initialize() {
  StageObject::stage_initialize();
  if (!registered_) Stage::current()->light_manager.add_light_source(light_.get());
  registered_ = true;
}

void SingleLightEmitter::dispose_from_stage() {
  if (registered_) Stage::current()->light_manager.remove_light_source(light_.get());
  registered_ = false;
  StageObject::dispose_from_stage();
}

void SingleLightEmitter::on_stage_removed() {
  StageObject::on_stage_removed();
  if (registered_ && Stage::current()) Stage::current()->light_manager.remove_light_source(light_.get());
  registered_ = false;
}

void SingleLightEmitter::init_from_record(const Record& r) {
  StageObject::init_from_record(r);
  light_source_id_ = r.get_string("lightSourceId", light_source_id_);
  if (light_source_id_.empty()) BRAIN_LOG_ERROR("SingleLightEmitter objects must have a lightSourceId");
  String s = r.get_string("state", "On");
  state = strcasecmp(s.c_str(), "Off") == 0 ? LightSource::State::Off : LightSource::State::On;
  light_mask_scale_ = Vector2(r.get_float("lightScaleX", light_mask_scale_.x), r.get_float("lightScaleY", light_mask_scale_.y));
}

// --- Lamp --------------------------------------------------------------------------------------------

static constexpr f32 MAX_SHAKE_ANGLE = 10.0f, MAX_SHAKE_DISTANCE = 800.0f;

void Lamp::copy(const StageObject& other) {
  SingleLightEmitter::copy(other);
  // As in the original: set from the template's state; the stage record read afterwards does not change it.
  lamp_state_ = state == LightSource::State::On ? LampState::On : LampState::Off;
  shakes_with_explosions_ = static_cast<const Lamp&>(other).shakes_with_explosions_;
}

void Lamp::initialize() {
  SingleLightEmitter::initialize();
  light_->set_state(state);
}

void Lamp::update(const BrainGameTime& t) {
  SingleLightEmitter::update(t);
  DotNetRandom& rand = services().rand;
  f64 elapsed = t.elapsed_game().total_ms();
  switch (lamp_state_) {
    case LampState::SwitchingOn:  // a flash effect
      if (ellapsed_flashing_time_ == 0) ellapsed_flashing_time_ = 30 + rand.next(80);
      ellapsed_flashing_time_ -= elapsed;
      if (ellapsed_flashing_time_ <= 0) {
        if (light_->is_off()) light_->switch_on();
        else light_->switch_off();
        if (--switching_on_flashing_times_ <= 0) {
          light_->switch_on();
          lamp_state_ = LampState::On;
        }
        ellapsed_flashing_time_ = 0;
      }
      break;
    case LampState::On:  // waits for the next flicker
      if (ellapsed_flashing_time_ == 0) ellapsed_flashing_time_ = 2000 + rand.next(3000);
      ellapsed_flashing_time_ -= elapsed;
      if (ellapsed_flashing_time_ < 0) {
        lamp_state_ = LampState::Flicker;
        ellapsed_flashing_time_ = 0;
        flicker_counter_ = 8;
      }
      break;
    case LampState::Flicker:
      if (ellapsed_flashing_time_ == 0) ellapsed_flashing_time_ = 80;
      ellapsed_flashing_time_ -= elapsed;
      if (ellapsed_flashing_time_ < 0) {
        ellapsed_flashing_time_ = 0;
        flicker_counter_--;
        if (light_->power == LightSource::FULL_POWER) light_->power = (f32)(180 + rand.next(50)) / 256.0f;
        else light_->power = LightSource::FULL_POWER;
        if (flicker_counter_ < 0) {
          lamp_state_ = LampState::On;
          light_->power = LightSource::FULL_POWER;
          ellapsed_flashing_time_ = 0;
        }
      }
      break;
    default: break;
  }
  if (shaking_) {
    // The bigger the angle the slower; never 0, thus the 0.5.
    f32 speed = max_shaking_angle_ - fabsf(shake_angle_ * 0.5f);
    shake_angle_ += speed * (f32)shake_direction_ * (f32)elapsed / 100.0f;
    if (fabsf(shake_angle_) > max_shaking_angle_) {
      max_shaking_angle_ *= 0.80f;
      shake_angle_ = max_shaking_angle_ * (f32)shake_direction_;
      shake_direction_ *= -1;
      if (max_shaking_angle_ < 0.5f) {
        shake_angle_ = 0;
        shaking_ = false;
      }
    }
    set_rotation(shake_angle_);
    light_->rotation = shake_angle_;
  }
}

void Lamp::on_explosion(Explosion* e) {
  if (!shakes_with_explosions_) return;
  f32 distance = (e->position() - position()).length();
  if (distance > MAX_SHAKE_DISTANCE) return;  // too far
  shake(1.0f - distance / MAX_SHAKE_DISTANCE);
}

void Lamp::shake(f32 power) {
  if (!shaking_) {  // an already shaking lamp keeps its direction
    shake_angle_ = 0;
    shake_direction_ = services().rand.next(2);
    if (shake_direction_ == 0) shake_direction_ = -1;
  }
  shaking_ = true;
  if (MAX_SHAKE_ANGLE * power > max_shaking_angle_) max_shaking_angle_ = MAX_SHAKE_ANGLE * power;
}

void Lamp::switch_on() {
  lamp_state_ = LampState::SwitchingOn;
  light_->power = LightSource::FULL_POWER;
  switching_on_flashing_times_ = 3 + services().rand.next(4);
  ellapsed_flashing_time_ = 0;
  light_->switch_on();
}

void Lamp::switch_off() {
  light_->switch_off();
  lamp_state_ = LampState::Off;
}

void Lamp::init_from_record(const Record& r) {
  SingleLightEmitter::init_from_record(r);
  shakes_with_explosions_ = r.get_bool("shakesWithExplosions", shakes_with_explosions_);
}

// --- FlameLight --------------------------------------------------------------------------------------

void FlameLight::copy(const StageObject& other) {
  SingleLightEmitter::copy(other);
  flame_sprite_res_ = static_cast<const FlameLight&>(other).flame_sprite_res_;
}

void FlameLight::load_content() {
  SingleLightEmitter::load_content();
  StrView cache = CACHE_TEMPORARY;
  const char* res = flame_sprite_res_.c_str();
  if (strstr(res, "ThemeA") || strstr(res, "ThemeB") || strstr(res, "ThemeC") || strstr(res, "ThemeD"))
    cache = resource_manager_ids::STAGE_THEME_RESOURCES;  // "Bring the hammer", as the original puts it
  flame_anim_ = make_ref<SpriteAnimation>(services().resources->sprite(flame_sprite_res_, cache));
}

void FlameLight::initialize() {
  SingleLightEmitter::initialize();
  flame_position_ = transform_sprite_frame_bb(0).to_bounding_square().center();
  default_scale_ = light_->scale;
  glow_time_ = 50;
  light_->position = flame_position_;
  light_->color = Color::from_vector4(Vector4(1, 0, 0, 0.2f));
  if (flame_anim_) flame_anim_->randomize_frame();
}

void FlameLight::update(const BrainGameTime& t) {
  SingleLightEmitter::update(t);
  if (flame_anim_) flame_anim_->update(t);
  glow_time_ -= t.elapsed_game().total_ms();
  if (glow_time_ < 0) {
    glow_time_ = 50;
    Vector2 delta(BrainGame::randomize_float(0, 0.05f, 2), BrainGame::randomize_float(0, 0.05f, 2));
    light_->scale = default_scale_ + delta;
    f32 r = BrainGame::randomize_float(0.8f, 1.0f, 2);
    f32 g = BrainGame::randomize_float(0.25f, 0.3f, 2);
    light_->color = Color::from_vector4(Vector4(r, g, 0, 0.2f));
  }
}

void FlameLight::draw(bool shadow) {
  SingleLightEmitter::draw(shadow);
  if (!flame_anim_) return;
  SpriteBatch& sb = Stage::current()->sprite_batch();
  if (shadow) flame_anim_->draw(sb, flame_position_ + generic_consts::SHADOW_DEPTH, shadow_color());
  else flame_anim_->draw(sb, flame_position_);
}

void FlameLight::init_from_record(const Record& r) {
  SingleLightEmitter::init_from_record(r);
  flame_sprite_res_ = r.get_string("flameSpriteRes", flame_sprite_res_);
}

}  // namespace snails
