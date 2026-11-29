#include "screens/transitions.h"

#include "configuration/game_settings.h"
#include "consts.h"
#include "resources/resource_manager.h"

namespace snails {

Ref<Transition> ScreenTransitions::fade_in, ScreenTransitions::fade_in_white, ScreenTransitions::fade_out,
    ScreenTransitions::fade_out_white;
Ref<LeafTransition> ScreenTransitions::leafs_closing, ScreenTransitions::leafs_closed, ScreenTransitions::leafs_opening;

void ScreenTransitions::initialize() {
  const f32 FADE_IN_SPEED = 0.002f, FADE_OUT_SPEED = 0.008f;
  fade_in = make_ref<FadeInTransition>(FADE_IN_SPEED);
  fade_in_white = make_ref<FadeInTransition>(FADE_IN_SPEED);  // black, as in the original
  fade_out = make_ref<FadeOutTransition>(FADE_OUT_SPEED);
  fade_out_white = make_ref<FadeOutTransition>(FADE_OUT_SPEED, Color::white());
  leafs_closing = make_ref<LeafTransition>(LeafTransition::State::Closing);
  leafs_closing->load_content();
  leafs_opening = make_ref<LeafTransition>(LeafTransition::State::Opening);
  leafs_opening->load_content();
  leafs_closed = make_ref<LeafTransition>(LeafTransition::State::ClosedStopped);
  leafs_closed->load_content();
}

void ScreenTransitions::destroy() {
  fade_in = fade_in_white = fade_out = fade_out_white = Ref<Transition>();
  leafs_closing = leafs_closed = leafs_opening = Ref<LeafTransition>();
}

// --- LeafTransition ----------------------------------------------------------------------------------

static constexpr f32 LEAF1_OPENED_ANGLE = -45.0f, LEAF2_OPENED_ANGLE = 55.0f, LEAF3_OPENED_ANGLE = -80.0f;
static constexpr f32 LEAF1_CLOSED_ANGLE = 55.0f, LEAF2_CLOSED_ANGLE = -45.0f, LEAF3_CLOSED_ANGLE = 20.0f;
static constexpr f32 MIN_SPEED = 0.1f, MAX_SPEED = 20.0f;

void LeafTransition::load_content() {
  ResourceManager& rm = *services().resources;
  leaf_ = rm.sprite("spriteset/leaf", "Leaf", CACHE_STATIC);
  open_sample_ = rm.sample(audio_tags::LEAFS_OPEN_TRANSITION, CACHE_STATIC);
  close_sample_ = rm.sample(audio_tags::LEAFS_CLOSE_TRANSITION, CACHE_STATIC);
}

void LeafTransition::initialize() {
  Transition::initialize();
  const f32 sw = (f32)services().screen_width, sh = (f32)services().screen_height;
  leaf1_pos_ = Vector2(-220.0f, 0.0f);
  leaf2_pos_ = Vector2(sw, -200.0f);
  leaf3_pos_ = Vector2(sw + 230.0f, sh);
  switch (state_) {
    case State::Closing:
      rot1_ = LEAF1_OPENED_ANGLE;
      rot2_ = LEAF2_OPENED_ANGLE;
      rot3_ = LEAF3_OPENED_ANGLE;
      speed_ = MAX_SPEED;
      break;
    case State::ClosedStopped:
      rot1_ = LEAF1_CLOSED_ANGLE;
      rot2_ = LEAF2_CLOSED_ANGLE;
      rot3_ = LEAF3_CLOSED_ANGLE;
      speed_ = 0.0f;
      break;
    case State::Opening:
      rot1_ = LEAF1_CLOSED_ANGLE;
      rot2_ = LEAF2_CLOSED_ANGLE;
      rot3_ = LEAF3_CLOSED_ANGLE;
      speed_ = 0.01f;
      break;
  }
  leaf1_color_ = Color(255, 255, 255, 255);
  leaf2_color_ = Color(255, 255, 130, 255);
  leaf3_color_ = Color(255, 255, 200, 255);
  leaf1_ended_ = leaf2_ended_ = leaf3_ended_ = false;
  end_on_next_loop_ = false;
}

void LeafTransition::update(const BrainGameTime& t) {
  if (end_on_next_loop_) {
    ended_ = true;
    return;
  }
  switch (state_) {
    case State::Closing: update_closing(t); break;
    case State::Opening: update_opening(t); break;
    case State::ClosedStopped: end_on_next_loop_ = true; break;
  }
}

void LeafTransition::on_start() {
  if (state_ == State::Opening) {
    if (open_sample_) open_sample_->play();
  } else if (close_sample_) {
    close_sample_->play();
  }
}

void LeafTransition::update_closing(const BrainGameTime& t) {
  f32 ang = speed_ * (f32)t.elapsed_real().total_ms() / 100;
  if (rot1_ > LEAF1_CLOSED_ANGLE - 20.0f) {  // ease the speed after a while
    speed_ = 22.0f - (rot1_ * MAX_SPEED / LEAF1_CLOSED_ANGLE);
    if (speed_ < MIN_SPEED) speed_ = MIN_SPEED;
  }
  rot1_ += ang;
  rot2_ -= ang;
  rot3_ += ang;
  if (rot1_ > LEAF1_CLOSED_ANGLE) {
    rot1_ = LEAF1_CLOSED_ANGLE;
    leaf1_ended_ = true;
  }
  if (rot2_ < LEAF2_CLOSED_ANGLE) {
    rot2_ = LEAF2_CLOSED_ANGLE;
    leaf2_ended_ = true;
  }
  if (rot3_ > LEAF3_CLOSED_ANGLE) {
    rot3_ = LEAF3_CLOSED_ANGLE;
    leaf3_ended_ = true;
  }
  if (leaf1_ended_ && leaf2_ended_ && leaf3_ended_) {
    end_on_next_loop_ = true;
    if (stop_sounds && services().samples) services().samples->stop_all();
  }
}

void LeafTransition::update_opening(const BrainGameTime& t) {
  f32 ang = speed_ * (f32)t.elapsed_real().total_ms() / 100;
  if (rot1_ > LEAF1_CLOSED_ANGLE - 20.0f) {
    speed_ = 22.0f - (rot1_ * MAX_SPEED / LEAF1_CLOSED_ANGLE);
    if (speed_ > MAX_SPEED) speed_ = MAX_SPEED;
  } else {
    speed_ = MAX_SPEED;
  }
  rot1_ -= ang;
  rot2_ += ang;
  rot3_ -= ang;
  if (rot1_ < LEAF1_OPENED_ANGLE) {
    rot1_ = LEAF1_OPENED_ANGLE;
    leaf1_ended_ = true;
  }
  if (rot2_ > LEAF2_OPENED_ANGLE) {
    rot2_ = LEAF2_OPENED_ANGLE;
    leaf2_ended_ = true;
  }
  if (rot3_ < LEAF3_OPENED_ANGLE) {
    rot3_ = LEAF3_OPENED_ANGLE;
    leaf3_ended_ = true;
  }
  if (leaf1_ended_ && leaf2_ended_ && leaf3_ended_) end_on_next_loop_ = true;
}

void LeafTransition::draw() {
  SpriteBatch& sb = *services().sprite_batch;
  SpriteBatchState st;  // Begin(Immediate, AlphaBlend, CurrentSampler, null, null, RenderEffect)
  st.sort = SpriteSortMode::Immediate;
  st.blend = BlendMode::AlphaBlend;
  st.transform = services().render_transform;
  sb.begin(st);
  draw(sb);
  sb.end();
}

void LeafTransition::draw(SpriteBatch& sb) const {
  if (!leaf_) return;
  const GameSettings* gs = (const GameSettings*)services().brain_settings;
  f32 scale = gs && gs->presentation() == GameSettings::PresentationType::LD ? 2.0f : 2.5f;
  leaf_->draw_no_round(sb, leaf3_pos_, 0, rot3_, SPRITE_FLIP_H, leaf3_color_, scale);
  leaf_->draw_no_round(sb, leaf2_pos_, 0, rot2_, SPRITE_FLIP_H, leaf2_color_, scale);
  leaf_->draw_no_round(sb, leaf1_pos_, 0, rot1_, SPRITE_NONE, leaf1_color_, scale);
}

}  // namespace snails
