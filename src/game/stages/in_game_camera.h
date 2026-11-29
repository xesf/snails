#pragma once
// Port of SnailsEngine/Stages/InGameCamera.cs with the camera effects StageStartCameraZoomEffect and
// PinchEffect (Effects/PitchEffect.cs). The original's StageRenderEffect is `transform` (Camera2D) applied
// by the stage when it draws.

#include "graphics/camera.h"

namespace snails {

using namespace brain;

class Stage;
class InGameCamera;

class StageStartCameraZoomEffect : public TransformEffect {
 public:
  static constexpr f64 EFFECT_DURATION = 500;
  explicit StageStartCameraZoomEffect(InGameCamera* camera) : camera_(camera) {}
  void update(const BrainGameTime& t) override;
  void reset(Vector2 initial_scale, Vector2 poi);
  using TransformEffect::reset;

 private:
  Vector2 point_of_interest_, current_scale_;
  f64 elapsed_ = 0;
  InGameCamera* camera_;
  f32 distance_ = 0, speed_ = 0, zoom_speed_ = 0;
};

class PinchEffect : public TransformEffect {
 public:
  PinchEffect() = default;
  void update(const BrainGameTime& t) override;
  void reset(f32 start_scale, f32 last_scale_delta);
  using TransformEffect::reset;

 private:
  f32 start_scale_ = 0, speed_ = 0;
};

class InGameCamera : public Camera2D {
 public:
  static constexpr f32 MAX_ZOOM_IN = 1.0f, MAX_ZOOM_OUT = 0.5f;

  explicit InGameCamera(Stage* stage) : stage_(stage) {}
  f32 max_zoom_out() const { return max_zoom_out_; }
  Vector2 upper_left_screen_corner() const { return position - origin; }

  void initialize() override;
  void update(const BrainGameTime& t) override;
  void set_origin_to_hud_center(Vector2 hud_center);
  void center_in_stage();
  void full_zoom_out();
  void stage_startup_zoom_in(Vector2 poi);
  void zoom(f32 factor) override;
  void move_to(Vector2 p);
  void move_to_origin();
  void move_by_offset(Vector2 offset);
  void do_flick(Vector2 speed);
  void end_flick() { flick_->active = false; }
  void end_flick_x();
  void end_flick_y();
  void shake(i32 time, i32 strength);
  void end_pinch(f32, f64) {}

 private:
  bool is_maximum_zoom_out() const;
  bool is_maximum_zoom_in() const { return scale == Vector2(1, 1); }
  void check_left_camera_bound();
  void check_top_camera_bound();
  void check_camera_bounds();
  void stage_start_effect_ended(void*) { position = point_of_interest_; }
  Stage* stage_;
  f32 max_zoom_out_ = 1;
  Ref<FlickEffect> flick_;
  Ref<StageStartCameraZoomEffect> stage_start_;
  Ref<ShakeEffect> shake_;
  Ref<PinchEffect> pinch_;
  Vector2 point_of_interest_;
};

}  // namespace snails
