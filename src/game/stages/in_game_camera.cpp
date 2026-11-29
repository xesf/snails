#include "stages/in_game_camera.h"

#include <math.h>

#include "audio/audio_managers.h"
#include "configuration/game_settings.h"
#include "stages/stage.h"

namespace snails {

// --- StageStartCameraZoomEffect ----------------------------------------------------------------------

void StageStartCameraZoomEffect::update(const BrainGameTime& t) {
  f64 real_ms = t.elapsed_real().total_ms();
  elapsed_ += real_ms;
  f32 frame_speed = speed_ * (f32)real_ms;
  Vector2 dir = point_of_interest_ - camera_->position;
  f32 len = dir.length();
  dir = len != 0 ? Vector2(dir.x / len, dir.y / len) : Vector2(NAN, NAN);  // Vector2.Normalize of zero gives NaN
  set_position_v2(dir * frame_speed);
  f32 inc = zoom_speed_ * (f32)t.elapsed_game().total_ms();
  current_scale_ += Vector2(inc, inc);
  if (current_scale_.x > InGameCamera::MAX_ZOOM_IN || current_scale_.y > InGameCamera::MAX_ZOOM_IN) {
    scale = Vector2(InGameCamera::MAX_ZOOM_IN, InGameCamera::MAX_ZOOM_IN);
    active = false;  // OnEnd is never raised: the effect just stops
    return;
  }
  scale = current_scale_;
}

void StageStartCameraZoomEffect::reset(Vector2 initial_scale, Vector2 poi) {
  TransformEffect::reset();
  elapsed_ = 0;
  point_of_interest_ = poi;
  distance_ = (camera_->position - poi).length();
  speed_ = distance_ / (f32)EFFECT_DURATION;
  current_scale_ = initial_scale;
  scale = last_scale = initial_scale;
  zoom_speed_ = (InGameCamera::MAX_ZOOM_IN - initial_scale.x) / (f32)EFFECT_DURATION;
}

// --- PinchEffect -------------------------------------------------------------------------------------

void PinchEffect::update(const BrainGameTime& t) {
  speed_ *= fabsf(0.99f - 0.99f * (f32)t.elapsed_game().total_ms() / 1000.0f);
  if (fabsf(speed_) <= 0.01f) {
    active = false;
    return;
  }
  scale += Vector2(speed_, speed_);
}

void PinchEffect::reset(f32 start_scale, f32 last_scale_delta) {
  TransformEffect::reset();
  start_scale_ = start_scale;
  scale = Vector2(start_scale, start_scale);
  speed_ = last_scale_delta;
}

// --- InGameCamera ------------------------------------------------------------------------------------

void InGameCamera::initialize() {
  Camera2D::initialize();
  max_zoom_out_ = settings().max_zoom_out;
  flick_ = make_ref<FlickEffect>(Vector2());
  flick_->active = false;
  flick_->auto_delete_on_end = false;
  effects_blender.add(flick_);
  stage_start_ = make_ref<StageStartCameraZoomEffect>(this);
  stage_start_->on_end = Delegate<void(void*)>::bind<InGameCamera, &InGameCamera::stage_start_effect_ended>(this);
  stage_start_->active = false;
  stage_start_->auto_delete_on_end = false;
  effects_blender.add(stage_start_);
  shake_ = make_ref<ShakeEffect>();
  shake_->active = false;
  shake_->auto_delete_on_end = false;
  effects_blender.add(shake_);
  pinch_ = make_ref<PinchEffect>();  // never added to the blender, as in the original
  pinch_->active = false;
  pinch_->auto_delete_on_end = false;
}

void InGameCamera::update(const BrainGameTime& t) {
  Camera2D::update(t);
  check_camera_bounds();
  if (SampleManager* sm = services().samples) sm->set_audio_listener_position(position);
}

void InGameCamera::set_origin_to_hud_center(Vector2 hud_center) {
  origin = hud_center;
  update_transform();
}

void InGameCamera::center_in_stage() {
  Board& b = stage_->board();
  position = Vector2((f32)(b.width() / 2), (f32)(b.height() / 2));
  update_transform();
}

bool InGameCamera::is_maximum_zoom_out() const {
  Board& b = stage_->board();
  const BoundingSquare& area = stage_->stage_area();
  return (f32)b.width() * scale.x <= area.width() || (f32)b.height() * scale.y <= area.height();
}

void InGameCamera::full_zoom_out() {
  scale = Vector2(1, 1);
  zoom(max_zoom_out_);
}

void InGameCamera::stage_startup_zoom_in(Vector2 poi) {
  if (is_maximum_zoom_in()) return;
  point_of_interest_ = poi;
  stage_start_->reset(scale, poi);
  stage_start_->active = true;
}

void InGameCamera::zoom(f32 f) {
  if (f == 1.0f) return;
  if (f < 1.0f && is_maximum_zoom_out()) return;
  if (f > 1.0f && is_maximum_zoom_in()) return;
  if (f * scale.x > MAX_ZOOM_IN) f = MAX_ZOOM_IN / scale.x;
  if (f * scale.x < MAX_ZOOM_OUT) f = MAX_ZOOM_OUT / scale.x;
  Camera2D::zoom(f);
  check_camera_bounds();
}

void InGameCamera::move_to(Vector2 p) {
  position = p;
  check_camera_bounds();
}

void InGameCamera::move_to_origin() {
  position = Vector2();
  check_camera_bounds();
}

void InGameCamera::move_by_offset(Vector2 offset) {
  position += offset;
  position = Vector2((f32)(i32)position.x, (f32)(i32)position.y);
  check_camera_bounds();
}

void InGameCamera::check_left_camera_bound() {
  const BoundingSquare& area = stage_->stage_area();
  if (origin.x - position.x * scale.x > area.upper_left.x) {
    position = Vector2(area.upper_left.x + origin.x / scale.x, position.y);
    end_flick_x();
    update_transform();
  }
}

void InGameCamera::check_top_camera_bound() {
  const BoundingSquare& area = stage_->stage_area();
  if (origin.y - position.y * scale.y > area.upper_left.y) {
    position = Vector2(position.x, area.upper_left.y + origin.y / scale.y);
    end_flick_y();
    update_transform();
  }
}

void InGameCamera::check_camera_bounds() {
  Board& b = stage_->board();
  const BoundingSquare& area = stage_->stage_area();
  f32 bw = (f32)b.width(), bh = (f32)b.height();
  if (bw * scale.x < area.width()) {
    scale = Vector2(area.width() / bw, scale.y);
    pinch_->active = false;
  }
  if (bh * scale.y < area.height()) {
    scale = Vector2(scale.x, area.height() / bh);
    pinch_->active = false;
  }
  if (scale.x != scale.y) {
    if (scale.x < scale.y) scale = Vector2(scale.y, scale.y);
    if (scale.y < scale.x) scale = Vector2(scale.x, scale.x);
  }
  if (scale.x > MAX_ZOOM_IN || scale.y > MAX_ZOOM_IN) {
    scale = Vector2(MAX_ZOOM_IN, MAX_ZOOM_IN);
    pinch_->active = false;
  }
  if (scale.x < MAX_ZOOM_OUT || scale.y < MAX_ZOOM_OUT) {
    scale = Vector2(MAX_ZOOM_OUT, MAX_ZOOM_OUT);
    pinch_->active = false;
  }
  check_left_camera_bound();
  if (position.x * scale.x - origin.x + area.upper_right.x > bw * scale.x) {
    position = Vector2((origin.x - area.upper_right.x + bw * scale.x) / scale.x, position.y);
    check_left_camera_bound();  // avoids a ping pong between left and right
    end_flick_x();
    update_transform();
  }
  check_top_camera_bound();
  if (position.y * scale.y - origin.y + area.lower_right.y > bh * scale.y) {
    position = Vector2(position.x, (origin.y - area.lower_right.y + bh * scale.y) / scale.y);
    check_top_camera_bound();
    end_flick_y();
    update_transform();
  }
}

void InGameCamera::do_flick(Vector2 speed) {
  speed = speed * 500.0f * scale;
  flick_->reset(speed);
  flick_->active = true;
}

void InGameCamera::end_flick_x() {
  flick_->speed = Vector2(0, flick_->speed.y);
  if (flick_->speed == Vector2()) end_flick();
}

void InGameCamera::end_flick_y() {
  flick_->speed = Vector2(flick_->speed.x, 0);
  if (flick_->speed == Vector2()) end_flick();
}

void InGameCamera::shake(i32 time, i32 strength) {
  shake_->reset(time, strength);
  shake_->active = true;
}

}  // namespace snails
