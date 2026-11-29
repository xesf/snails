#include "stage_objects/dynamite_box.h"

#include <math.h>
#include <strings.h>

#include "consts.h"
#include "game_services.h"
#include "resources/resource_manager.h"
#include "stage_objects/explosion.h"
#include "stage_objects/snail.h"
#include "stages/stage.h"

namespace snails {

static ResourceManager& rm() { return *services().resources; }

// --- DynamiteBox -------------------------------------------------------------------------------------

DynamiteBox::DynamiteBox(StageObjectType type) : Box(type) {}

void DynamiteBox::copy(const StageObject& other) {
  Box::copy(other);
  const DynamiteBox& o = static_cast<const DynamiteBox&>(other);
  current_second_ = o.current_second_;
  sprite_counter_ = o.sprite_counter_;
  counter_visible_ = o.counter_visible_;
  tick_sample_ = o.tick_sample_;
  implosion_sprite_res_ = o.implosion_sprite_res_;
  implosion_end_sprite_res_ = o.implosion_end_sprite_res_;
}

void DynamiteBox::load_content() {
  Box::load_content();
  sprite_counter_ = rm().sprite("spriteset/stage-objects", "BoxTimeCounterFont", CACHE_TEMPORARY);
  tick_sample_ = rm().sample(audio_tags::CRATE_TIMER_TICK, CACHE_TEMPORARY);
  if (!implosion_sprite_res_.empty()) implosion_sprite_ = rm().sprite(implosion_sprite_res_, CACHE_TEMPORARY);
  if (!implosion_end_sprite_res_.empty()) implosion_end_sprite_ = rm().sprite(implosion_end_sprite_res_, CACHE_TEMPORARY);
}

void DynamiteBox::initialize() {
  Box::initialize();
  // The triggered box's `new const` EXPLOSION_TIME (4000) never reached the base class: it counts 9 s too.
  pre_compute_counter_data(explosion_time_ / 1000);
}

void DynamiteBox::stage_initialize() {
  Box::stage_initialize();
  box_deployed(Stage::loading_context == Stage::StageLoadingContext::Gameplay, false, false);
}

void DynamiteBox::on_last_frame() {
  if (status_ == Status::BoxDrop) box_deployed(true, true, true);  // SwitchObjects comes with Switch
}

void DynamiteBox::box_deployed(bool add_tile, bool add_paths, bool check_collisions) {
  Box::box_deployed(add_tile, add_paths, check_collisions);
  status_ = Status::Counting;
  set_sprite_when_idle();
  pre_compute_counter_data(explosion_time_ / 1000);
  deploy_status_ = BoxDeployStatus::Deployed;
}

void DynamiteBox::update(const BrainGameTime& t) {
  Box::update(t);
  switch (status_) {
    case Status::Counting: {
      elapsed_to_explode_ += t.elapsed_game().total_ms();
      if (elapsed_to_explode_ > explosion_time_) {
        elapsed_to_explode_ = 0;
        explode();
      } else {
        i32 seconds = (i32)ceil((explosion_time_ - elapsed_to_explode_) / 1000.0f);
        if (seconds != current_second_) {
          if (tick_sample_) tick_sample_->play();
          current_second_ = seconds;
          pre_compute_counter_data(seconds);
        }
      }
      break;
    }
    case Status::Explode: explode(); break;
    default: break;
  }
}

void DynamiteBox::draw(bool shadow) {
  Box::draw(shadow);
  if (!counter_visible_ || !sprite_counter_ || counter_string_.empty()) return;
  SpriteBatch& sb = Stage::current()->sprite_batch();
  sprite_counter_->draw(sb, counter_position_, char1_);
  if (counter_string_.size() > 1) sprite_counter_->draw(sb, counter_char2_position_, char2_);
}

void DynamiteBox::on_collide(QuadtreeContainable& obj, i32 list_idx) {
  if (deploy_status_ == BoxDeployStatus::Deploying) {
    Box::on_collide(obj, list_idx);
    return;
  }
  Snail* snail = static_cast<StageObject*>(&obj)->as_snail();
  if (!snail) return;
  if (status_ == Status::Explode) {
    snail->kill_by_explosion(explosion_);
    return;
  }
  snail_collided(snail);
}

void DynamiteBox::explode() {
  status_ = Status::Explode;
  Stage* st = Stage::current();
  Board& board = st->board();
  TileCellCoords c = board.coords_from_position(position());
  if (TileCell* cell = board.cell(c.row_index, c.col_index)) {
    if (!is_under_liquid()) cell->break_tile();
    board.remove_tile_at(c.col_index, c.row_index);
  }
  bool can_implode = false;
  if (is_under_liquid() && in_liquid_ref_) {
    f32 wy = in_liquid_ref_->quadtree_collision_bb().top();
    if (wy <= y() || wy <= y() + aa_bounding_box.height() / 2) can_implode = true;  // the liquid level
  }
  explosion_ = StageObject::explode((i32)Explosion::ExplosionSize::Small, (i32)Explosion::ExplosionSize::Medium,
                                    (i32)Explosion::ExplosionRadiusType::Square, Explosion::Snails,
                                    Vector2(x() + sprite()->width / 2.0f, y() + sprite()->height / 2.0f), false,
                                    can_implode ? implosion_sprite_ : nullptr, can_implode ? implosion_end_sprite_ : nullptr, false,
                                    is_under_liquid());
  if (explosion_) aa_bounding_box = explosion_->obj_collision_bb();
  do_quadtree_collisions(Stage::QUADTREE_SNAIL_LIST_IDX);
  st->dispose_object(this);
}

void DynamiteBox::pre_compute_counter_data(i32 seconds) {
  if (!sprite_counter_ || !sprite()) return;
  counter_string_ = String::format("%d", seconds);
  f32 len;
  char1_ = counter_string_[0] - '0';
  if (counter_string_.size() == 1) {
    char2_ = -1;
    len = (f32)sprite_counter_->frames[(u32)char1_].rect.width;
  } else {
    char2_ = counter_string_[1] - '0';
    len = (f32)(sprite_counter_->frames[(u32)char1_].rect.width + sprite_counter_->frames[(u32)char2_].rect.width);
  }
  counter_position_ = position() + Vector2(sprite()->width / 2.0f - len / 2, sprite()->height / 2.0f - sprite_counter_->height / 2.0f);
  counter_char2_position_ = counter_position_ + Vector2((f32)sprite_counter_->frames[(u32)char1_].rect.width, 0);
}

void DynamiteBox::init_from_record(const Record& r) {
  Box::init_from_record(r);
  implosion_sprite_res_ = r.get_string("implosionSpriteRes", implosion_sprite_res_);
  implosion_end_sprite_res_ = r.get_string("implosionEndSpriteRes", implosion_end_sprite_res_);
}

// --- DynamiteBoxTriggered ----------------------------------------------------------------------------

DynamiteBoxTriggered::DynamiteBoxTriggered() : DynamiteBox(StageObjectType::DynamiteBoxTriggered) {
  counter_visible_ = false;
}

void DynamiteBoxTriggered::snail_collided(Snail*) {
  status_ = Status::Counting;
  counter_visible_ = true;
}

void DynamiteBoxTriggered::box_deployed(bool add_tile, bool add_paths, bool check_collisions) {
  DynamiteBox::box_deployed(add_tile, add_paths, check_collisions);
  status_ = Status::Deployed;
}

void DynamiteBoxTriggered::update(const BrainGameTime& t) {
  if (status_ == Status::Deployed) do_quadtree_collisions(Stage::QUADTREE_SNAIL_LIST_IDX);
  DynamiteBox::update(t);
}

// --- DynamiteBoxCounted ------------------------------------------------------------------------------

void DynamiteBoxCounted::copy(const StageObject& other) {
  DynamiteBox::copy(other);
  snails_allowed = static_cast<const DynamiteBoxCounted&>(other).snails_allowed;
}

void DynamiteBoxCounted::initialize() {
  DynamiteBox::initialize();
  counter_visible_ = true;
  current_second_ = snails_allowed;
  current_colliding_.clear();
  colliding_.clear();
  counter_blink_ = make_ref<BlinkEffect>(500, 100, Ref<Sample>(), EXPLOSTION_DELAY_TIME, 150.0);
  counter_blink_->use_real_time = false;
  counter_blink_->min_blink = 50;
  flash_timer_ = -1;
  save_crate_color_ = blend_color();
}

void DynamiteBoxCounted::box_deployed(bool add_tile, bool add_paths, bool check_collisions) {
  DynamiteBox::box_deployed(add_tile, add_paths, check_collisions);
  status_ = Status::Idle;
  set_sprite_when_idle();
  pre_compute_counter_data(snails_allowed);
  deploy_status_ = BoxDeployStatus::Deployed;
}

void DynamiteBoxCounted::update(const BrainGameTime& t) {
  DynamiteBox::update(t);
  if (flash_timer_ >= 0) {
    flash_timer_ -= t.elapsed_real().total_ms();
    if (flash_timer_ < 0) set_blend_color(save_crate_color_);
  }
  current_colliding_.clear();
  if (snails_allowed > 0) do_quadtree_collisions(Stage::QUADTREE_SNAIL_LIST_IDX);
  for (u32 i = 0; i < colliding_.size(); ++i) {
    bool still = false;
    for (Snail* s : current_colliding_)
      if (s == colliding_[i]) still = true;
    if (!still) colliding_.remove_at(i--);
  }
  if (status_ == Status::ExplosionDelay) {
    counter_blink_->update(t);
    counter_visible_ = counter_blink_->visible();
    elapsed_to_explode_ += t.elapsed_game().total_ms();
    if (elapsed_to_explode_ > EXPLOSTION_DELAY_TIME) explode();
  }
}

void DynamiteBoxCounted::snail_collided(Snail* snail) {
  bool in_current = false, in_colliding = false;
  for (Snail* s : current_colliding_)
    if (s == snail) in_current = true;
  if (!in_current) current_colliding_.push(snail);
  for (Snail* s : colliding_)
    if (s == snail) in_colliding = true;
  if (in_colliding) return;
  if (tick_sample_) tick_sample_->play();
  snails_allowed--;
  if (snails_allowed < 0) return;
  current_second_--;
  colliding_.push(snail);
  pre_compute_counter_data(snails_allowed);
  if (flash_timer_ < 0) {
    set_blend_color(Color{255, 255, 255, 128});
    flash_timer_ = 100;
  }
  if (current_second_ == 0) {
    status_ = Status::ExplosionDelay;
    counter_blink_->reset();
    counter_blink_->active = true;
  }
}

void DynamiteBoxCounted::init_from_record(const Record& r) {
  DynamiteBox::init_from_record(r);
  snails_allowed = r.get_int("snailsAllowed", snails_allowed);
}

// --- DirectionalBox ----------------------------------------------------------------------------------

void DirectionalBox::copy(const StageObject& other) {
  Box::copy(other);
  counter_clockwise_ = static_cast<const DirectionalBox&>(other).counter_clockwise_;
}

void DirectionalBox::on_last_frame() {
  Box::box_deployed(true, true, true);
  Stage::current()->remove_object(this);
}

void DirectionalBox::init_from_record(const Record& r) {
  Box::init_from_record(r);
  String d = r.get_string("walkDirection", counter_clockwise_ ? "CounterClockwise" : "Clockwise");
  counter_clockwise_ = strcasecmp(d.c_str(), "CounterClockwise") == 0;
}

}  // namespace snails
