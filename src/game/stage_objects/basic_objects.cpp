#include "stage_objects/basic_objects.h"

#include "consts.h"
#include "player/player_profile.h"
#include "resources/resource_manager.h"
#include "snails_game.h"
#include "stage_objects/snail.h"
#include "stages/levels.h"
#include "stages/stage.h"

namespace snails {

static ResourceManager& rm() { return *services().resources; }

// --- Prop --------------------------------------------------------------------------------------------

Ref<Prop> Prop::create_prop(StrView sprite_set, StrView sprite_name, Vector2 position) {
  Ref<Prop> prop = make_ref<Prop>();
  prop->load_content();
  prop->initialize();
  prop->set_sprite(rm().sprite(sprite_set, sprite_name, CACHE_TEMPORARY));
  prop->set_position(position);
  return prop;
}

// --- Slime -------------------------------------------------------------------------------------------

void Slime::load_content() {
  StageObject::load_content();
  slime_sound_ = rm().sample(audio_tags::SNAIL_ENTERING_STAGE, CACHE_TEMPORARY, this);
}

void Slime::on_last_frame() {
  sprite_animation_active = false;
  current_frame = (i32)sprite()->frame_count() - 1;
  fade_out(0.5f);
}

void Slime::on_added_to_stage() {
  StageObject::on_added_to_stage();
  if (services().rand.next(5) == 0 && slime_sound_) slime_sound_->play();
}

// --- Apple -------------------------------------------------------------------------------------------

Apple::Apple() : MovingObject(StageObjectType::Apple) { sprite_animation_active = false; }

void Apple::copy(const StageObject& other) {
  MovingObject::copy(other);
  const Apple& a = static_cast<const Apple&>(other);
  bites_ = a.bites_;
  single_snail_eat_ = a.single_snail_eat_;
  sprite_oxidized_anim_ = a.sprite_oxidized_anim_;
}

void Apple::load_content() {
  MovingObject::load_content();
  sprite_oxidized_anim_ = rm().sprite("spriteset/stage-objects", "AppleOxidizedAnim", CACHE_TEMPORARY);
  bite_sample_ = rm().sample(audio_tags::APPLE_BITE, CACHE_TEMPORARY, this);
}

void Apple::initialize() {
  MovingObject::initialize();
  bites_ = (i32)sprite()->frame_count() - 1;
  state_ = AppleState::Good;
}

void Apple::on_last_frame() {
  MovingObject::on_last_frame();
  if (state_ == AppleState::Rotting) {
    sprite_animation_active = false;
    current_frame = (i32)sprite()->frame_count() - 1;
    fade_out(1.0f);  // the fade disposes the apple
  }
}

void Apple::on_collide(QuadtreeContainable& obj, i32) {
  Snail* snail = static_cast<StageObject*>(&obj)->as_snail();
  if (!snail || !snail->can_eat_apple()) return;
  if (single_snail_eat_ && snail_ && snail_ != snail) return;  // another snail is already eating
  if (snail->check_collision_with_head(aa_bounding_box)) {
    if (single_snail_eat_ && !snail_) snail_ = snail;
    remove_hoover_effect();
    snail->set_eating_apple(this);
  }
}

void Apple::snail_bite() {
  if (bite_sample_ && !bite_sample_->is_playing()) bite_sample_->play();
  bites_--;
  current_frame++;
  if (bites_ == 0) {
    current_frame = 0;
    set_sprite(sprite_oxidized_anim_);
    sprite_animation_active = true;
    static_flags &= ~static_flags::CanHoover;
    state_ = AppleState::Rotting;
  }
}

void Apple::update(const BrainGameTime& t) {
  MovingObject::update(t);
  if (snail_ && snail_->is_dead()) snail_ = nullptr;
  if (is_dead() || is_disposed()) return;
  if (bites_ > 0 && is_attached_to_path()) do_quadtree_collisions(Stage::QUADTREE_SNAIL_LIST_IDX);
}

// --- Vitamin -----------------------------------------------------------------------------------------

void Vitamin::load_content() {
  MovingObject::load_content();
  rocket_sound_ = rm().sample(audio_tags::ROCKET, CACHE_TEMPORARY, this);
  underwater_rocket_sound_ = rm().sample(audio_tags::ROCKET_UNDERWATER, CACHE_TEMPORARY, this);
}

void Vitamin::on_collide(QuadtreeContainable& obj, i32) {
  Snail* snail = static_cast<StageObject*>(&obj)->as_snail();
  if (!snail || !snail->can_eat_vitamins()) return;
  if (snail->check_collision_with_vitamin(aa_bounding_box)) {
    snail_ = snail;
    snail_->set_vitaminized(this);
    play_rocket_sound();
    hide();
  }
}

void Vitamin::update(const BrainGameTime& t) {
  if (is_dead() || is_disposed()) {
    stop_rocket_sound();
    MovingObject::update(t);
    return;
  }
  if (snail_) {
    if (snail_->is_vitaminized()) {
      elapsed_ += t.elapsed_game().milliseconds();  // the integer Milliseconds component, as in the original
      if (elapsed_ > DEFAULT_VITAMINIZED_MILIS) {
        snail_->set_unvitaminized();  // calls snail_removed, which removes this object
        Stage::current()->remove_object(this);
        stop_rocket_sound();
      }
    }
  } else {
    MovingObject::update(t);
    do_quadtree_collisions(Stage::QUADTREE_SNAIL_LIST_IDX);
  }
}

void Vitamin::snail_removed() {
  stop_rocket_sound();
  Stage::current()->remove_object(this);
}

void Vitamin::play_rocket_sound() {
  stop_rocket_sound();
  if (snail_ && snail_->is_under_liquid()) {
    if (underwater_rocket_sound_) underwater_rocket_sound_->play(true);
  } else if (rocket_sound_) {
    rocket_sound_->play(true);
  }
}

void Vitamin::stop_rocket_sound() {
  if (underwater_rocket_sound_) underwater_rocket_sound_->stop();
  if (rocket_sound_) rocket_sound_->stop();
}

// --- SnailCounter ------------------------------------------------------------------------------------

void SnailCounter::load_content() {
  StageObject::load_content();
  font_ = rm().text_font(String::format("fonts/snail-counter-%s", theme_type_name(Levels::current_theme)), CACHE_STATIC);
}

void SnailCounter::copy(const StageObject& other) {
  StageObject::copy(other);
  font_ = static_cast<const SnailCounter&>(other).font_;
}

void SnailCounter::initialize() {
  StageObject::initialize();
  text_rect_ = transform_current_frame_bb().to_bounding_square().to_rect();
}

void SnailCounter::draw(bool shadow) {
  StageObject::draw(shadow);
  if (font_) font_->draw(Stage::current()->sprite_batch(), String::format("%d", counter_), text_rect_, TextFont::HAlign::Center);
}

void SnailCounter::connect_to_entrance(const StageEntrance& e) {
  switch (e.release_direction) {
    case StageEntrance::EntranceReleaseDirection::Clockwise: current_frame = 1; break;
    case StageEntrance::EntranceReleaseDirection::CounterClockwise: current_frame = 2; break;
    case StageEntrance::EntranceReleaseDirection::Both: current_frame = 3; break;
  }
}

// --- StageEntrance -----------------------------------------------------------------------------------

StageEntrance::StageEntrance() : StageObject(StageObjectType::StageEntrance) {
  sprite_id = "EntranceIdle";
  snails_to_release_id = Snail::ID;
}

void StageEntrance::copy(const StageObject& other) {
  StageObject::copy(other);
  const StageEntrance& e = static_cast<const StageEntrance&>(other);
  snails_to_release = e.snails_to_release;
  total_snails_to_release = snails_to_release;
  snails_to_release_before_king = e.snails_to_release_before_king;
  interval_to_release = e.interval_to_release;
  initial_release_delay = e.initial_release_delay;
  release_direction = e.release_direction;
  state = e.state;
  releases_snail_king = e.releases_snail_king;
  snail_king_released = e.snail_king_released;
  walk_direction_ = e.walk_direction_;
  eye_blink_sample_ = e.eye_blink_sample_;
  snails_to_release_id = e.snails_to_release_id;  // a property, copied by the original's field-wise base copy
}

void StageEntrance::initialize() {
  StageObject::initialize();
  elapsed_release_ = interval_to_release - 1000;
  elapsed_initial_ = 0;
  state = StageEntranceState::InitialDelay;
  if (sprite()->bounding_boxes.size() > 1) {
    king_sign_pos_ = transform_sprite_frame_bb(0).to_bounding_square().center();
    evil_sign_pos_ = transform_sprite_frame_bb(1).to_bounding_square().center();
  }
}

void StageEntrance::load_content() {
  StageObject::load_content();
  if (snail_counter) snail_counter->load_content();
  eye_blink_sample_ = rm().sample(audio_tags::EYE_BLINK_SAMPLE, CACHE_TEMPORARY, this);
  if (Stage* st = Stage::current())
    entrance_sample_ = rm().sample(String::format("sfx/%s/entrance", st->level_stage.theme()), resource_manager_ids::STAGE_THEME_RESOURCES, this);
  king_sign_ = rm().sprite("spriteset/stage-objects/SnailEntranceKing", CACHE_TEMPORARY);
  evil_sign_ = rm().sprite("spriteset/stage-objects/SnailEntranceEvil", CACHE_TEMPORARY);
  releasing_ = rm().sprite(resource_id, "Entrance", resource_manager_ids::STAGE_THEME_RESOURCES);
  releasing_left_ = rm().sprite(resource_id, "SnailReleaseLeft", resource_manager_ids::STAGE_THEME_RESOURCES);
  releasing_right_ = rm().sprite(resource_id, "SnailReleaseRight", resource_manager_ids::STAGE_THEME_RESOURCES);
  idle_ = rm().sprite(resource_id, "EntranceIdle", resource_manager_ids::STAGE_THEME_RESOURCES);
}

void StageEntrance::on_last_frame() {
  switch (state) {
    case StageEntranceState::Shaking:
      current_frame = 0;
      state = StageEntranceState::Releasing;
      set_sprite(walk_direction_ == WalkDirection::Clockwise ? releasing_right_ : releasing_left_);
      break;
    case StageEntranceState::Releasing:
      current_frame = 0;
      state = StageEntranceState::Idle;
      set_sprite(idle_);
      if (releases_snail_king && !snail_king_released && total_snails_to_release - snails_to_release == snails_to_release_before_king) {
        Stage::current()->release_snail_king(position(), walk_direction_);
        snail_king_released = true;
      } else {
        Stage::current()->release_snail(position(), walk_direction_, snails_to_release_id);
      }
      snails_to_release--;
      if (release_direction == EntranceReleaseDirection::Both) walk_direction_ = (WalkDirection)(-(i32)walk_direction_);
      break;
    default: break;
  }
}

void StageEntrance::update(const BrainGameTime& t) {
  StageObject::update(t);
  if (snail_counter) snail_counter->set_counter(snails_to_release);
  switch (state) {
    case StageEntranceState::InitialDelay:
      elapsed_initial_ += t.elapsed_game().total_ms();
      if (elapsed_initial_ > initial_release_delay) state = StageEntranceState::Idle;
      break;
    case StageEntranceState::Idle:
      if (snails_to_release > 0) {
        elapsed_release_ += t.elapsed_game().total_ms();
        if (elapsed_release_ > interval_to_release) {
          current_frame = 0;
          set_sprite(releasing_);
          state = StageEntranceState::Shaking;
          elapsed_release_ = 0;
          if (entrance_sample_) entrance_sample_->play();
        }
      }
      break;
    default: break;
  }
}

void StageEntrance::draw(bool shadow) {
  StageObject::draw(shadow);
  Stage* st = Stage::current();
  if (st->state != Stage::StageState::Startup) return;
  if (releases_snail_king && king_sign_) king_sign_->draw(st->sprite_batch(), king_sign_pos_);
  if (releases_evil_snails() && evil_sign_) evil_sign_->draw(st->sprite_batch(), evil_sign_pos_);
}

void StageEntrance::add_linked_object(StageObject* obj) {
  linked_objects.push(obj);
  if (obj->type() == StageObjectType::SnailCounter) {
    snail_counter = static_cast<SnailCounter*>(obj);
    snail_counter->set_counter(snails_to_release);
    snail_counter->connect_to_entrance(*this);
  }
}

void StageEntrance::init_from_record(const Record& r) {
  StageObject::init_from_record(r);
  snails_to_release = r.get_int("snails", 0);
  total_snails_to_release = snails_to_release;
  interval_to_release = r.get_int("interval", interval_to_release);
  snails_to_release_before_king = r.get_int("snailsToReleaseBeforeKing", snails_to_release_before_king);
  initial_release_delay = r.get_int("initialDelay", initial_release_delay);
  snails_to_release_id = r.get_string("snailsToReleaseId", snails_to_release_id);
  StrView dir = r.get_string("direction", "Clockwise");
  release_direction = dir == StrView("CounterClockwise") ? EntranceReleaseDirection::CounterClockwise
                      : dir == StrView("Both")           ? EntranceReleaseDirection::Both
                                                         : EntranceReleaseDirection::Clockwise;
  StrView st = r.get_string("state", "Idle");
  state = st == StrView("InitialDelay") ? StageEntranceState::InitialDelay
          : st == StrView("Shaking")    ? StageEntranceState::Shaking
          : st == StrView("Releasing")  ? StageEntranceState::Releasing
                                        : StageEntranceState::Idle;
  releases_snail_king = r.get_bool("releasesSnailKing", releases_snail_king);
  walk_direction_ = release_direction == EntranceReleaseDirection::CounterClockwise ? WalkDirection::CounterClockwise
                                                                                    : WalkDirection::Clockwise;
}

// --- StageExit ---------------------------------------------------------------------------------------

void StageExit::copy(const StageObject& other) {
  StageObject::copy(other);
  snails_arrived_ = static_cast<const StageExit&>(other).snails_arrived_;
}

void StageExit::load_content() {
  StageObject::load_content();
  exit_animation_ = make_ref<SpriteAnimation>(rm().sprite(resource_id, SPRITE_PUB_NAME, content_manager_id));
  if (snail_counter) snail_counter->load_content();
}

void StageExit::on_collide(QuadtreeContainable& obj, i32) {
  Snail* snail = static_cast<StageObject*>(&obj)->as_snail();
  if (!snail || !snail->can_enter_stage()) return;
  if (!snail->check_collision_with_head(aa_bounding_box)) return;
  if (SnailsGame* g = SnailsGame::instance())
    if (PlayerProfile* p = g->profiles().current_profile()) {
      p->player_stats.set_total_snails_safe(p->player_stats.total_snails_safe() + 1);
      if (snail->is_snail_king()) p->player_stats.set_total_snails_king_safe(p->player_stats.total_snails_king_safe() + 1);
    }
  snails_arrived_++;
  if (snail_counter) snail_counter->set_counter(snails_arrived_);
  snail->on_entering_stage_exit(door_position());
}

void StageExit::update(const BrainGameTime& t) {
  StageObject::update(t);
  do_quadtree_collisions(Stage::QUADTREE_SNAIL_LIST_IDX);
  if (exit_animation_) exit_animation_->update(t);
}

void StageExit::draw(bool shadow) {
  StageObject::draw(shadow);
  if (exit_animation_ && exit_animation_->sprite) exit_animation_->draw(Stage::current()->sprite_batch(), position());
}

void StageExit::add_linked_object(StageObject* obj) {
  linked_objects.push(obj);
  if (obj->type() == StageObjectType::SnailCounter) {
    snail_counter = static_cast<SnailCounter*>(obj);
    snail_counter->set_counter(snails_arrived_);
  }
}

}  // namespace snails
