#pragma once
// Port of SnailsEngine/StageObjects: SingleLightEmitter, Lamp (LAMP, STREET_LAMP) and FlameLight
// (CANDLE_HOLDER). Each owns one LightSource registered with the stage's LightManager.

#include "graphics/sprite_animation.h"
#include "stages/light_manager.h"
#include "stages/stage_object.h"

namespace snails {

class SingleLightEmitter : public StageObject {
 public:
  LightSource::State state = LightSource::State::On;
  explicit SingleLightEmitter(StageObjectType type) : StageObject(type) {}
  bool light_is_on() const { return light_ && light_->is_on(); }
  void copy(const StageObject& other) override;
  void initialize() override;
  void stage_initialize() override;
  void dispose_from_stage() override;
  void on_stage_removed() override;
  void init_from_record(const Record& r) override;

 protected:
  String light_source_id_;  // in stagedata
  Ref<LightSource> light_;
  Vector2 light_mask_scale_{1, 1};
  bool registered_ = false;
};

class Lamp : public SingleLightEmitter, public Switchable {
 public:
  Lamp() : SingleLightEmitter(StageObjectType::Lamp) {}
  Switchable* as_switchable() override { return this; }
  void copy(const StageObject& other) override;
  void initialize() override;
  void update(const BrainGameTime& t) override;
  void on_explosion(Explosion* e) override;
  void shake(f32 power);
  void switch_on() override;
  void switch_off() override;
  bool is_on() const override { return lamp_state_ == LampState::On; }
  void init_from_record(const Record& r) override;

 private:
  enum class LampState : u8 { Off, SwitchingOn, On, Flicker };
  LampState lamp_state_ = LampState::Off;
  i32 switching_on_flashing_times_ = 0, flicker_counter_ = 0, shake_direction_ = 0;
  f64 ellapsed_flashing_time_ = 0;
  bool shaking_ = false, shakes_with_explosions_ = false;
  f32 max_shaking_angle_ = 0, shake_angle_ = 0;
};

class FlameLight : public SingleLightEmitter {
 public:
  FlameLight() : SingleLightEmitter(StageObjectType::FlameLight) {}
  void copy(const StageObject& other) override;
  void load_content() override;
  void initialize() override;
  void update(const BrainGameTime& t) override;
  void draw(bool shadow) override;
  void init_from_record(const Record& r) override;

 private:
  String flame_sprite_res_;
  Ref<SpriteAnimation> flame_anim_;
  Vector2 flame_position_, default_scale_;
  f64 glow_time_ = 0;
};

}  // namespace snails
