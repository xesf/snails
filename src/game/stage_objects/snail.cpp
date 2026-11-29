#include "stage_objects/snail.h"

#include <math.h>

#include "configuration/game_settings.h"
#include "player/achievements.h"
#include "player/achievements_type.h"
#include "resources/resource_manager.h"
#include "snails_game.h"
#include "stage_objects/basic_objects.h"
#include "stage_objects/explosion.h"
#include "stage_objects/liquids.h"
#include "stages/stage.h"
#include "stages/stage_data.h"

namespace snails {

static ResourceManager& rm() { return *services().resources; }
static PlayerStats* stats() {
  SnailsGame* g = SnailsGame::instance();
  PlayerProfile* p = g ? g->profiles().current_profile() : nullptr;
  return p ? &p->player_stats : nullptr;
}
static void count_death(PlayerStats::Death d) {
  if (PlayerStats* s = stats()) s->set_snails_dead_by(d, s->snails_dead_by(d) + 1);
}
static constexpr f32 DEG = 3.14159265358979f / 180.0f;

// --- Accessories -------------------------------------------------------------------------------------

void SnailSpriteAccessory::load_content(StrView set) {
  sprite_walk_ = rm().sprite(set, Snail::SPRITE_SNAIL_WALK, CACHE_TEMPORARY);
  sprite_turn_down_ = rm().sprite(set, MovingObject::SPRITE_SNAIL_TURN_DOWN, CACHE_TEMPORARY);
  sprite_turn_up_ = rm().sprite(set, MovingObject::SPRITE_SNAIL_TURN_UP, CACHE_TEMPORARY);
  auto opt = [&](const char* id) { return rm().contains_sprite(set, id) ? rm().sprite(set, id, CACHE_TEMPORARY) : nullptr; };
  if (const Sprite* s = opt(Snail::SPRITE_DEATH_STAGE_EXIT)) sprite_death_with_stage_exit_ = s;
  if (const Sprite* s = opt(Snail::SPRITE_SNAIL_BYTING)) sprite_byte_ = s;
  if (const Sprite* s = opt(Snail::SPRITE_SNAIL_CHEWING)) sprite_chew_ = s;
  if (const Sprite* s = opt(Snail::SPRITE_SNAIL_EMPALED)) sprite_empaled_ = s;
  if (const Sprite* s = opt(Snail::SPRITE_SNAIL_DEAD_BROKEN_SHELL)) sprite_dead_broken_shell_ = s;
  if (const Sprite* s = opt(Snail::SPRITE_SNAIL_HIDDING_IN_SHELL)) sprite_hidding_in_shell_ = s;
}

void SnailSpriteAccessory::draw(bool shadow) {
  if (!visible_) return;
  if (should_update_sprite_) update_active_sprite();
  if (sprite_accessory_) snail_->draw_parent_child(shadow, snail_->sprite(), sprite_accessory_);
}

void SnailSpriteAccessory::update_active_sprite() {
  should_update_sprite_ = false;
  const Sprite* s = snail_->sprite();
  if (s == snail_->walk_sprite) sprite_accessory_ = sprite_walk_;
  else if (s == snail_->outer_turn_sprite) sprite_accessory_ = sprite_turn_down_;
  else if (s == snail_->inner_turn_sprite) sprite_accessory_ = sprite_turn_up_;
  else if (s == snail_->death_with_stage_exit_sprite) sprite_accessory_ = sprite_death_with_stage_exit_;
  else if (s == snail_->sprite_byting) sprite_accessory_ = sprite_byte_;
  else if (s == snail_->sprite_chewing) sprite_accessory_ = sprite_chew_;
  else if (s == snail_->sprite_empaled) sprite_accessory_ = sprite_empaled_;
  else if (s == snail_->sprite_dead_broken_shell) sprite_accessory_ = sprite_dead_broken_shell_;
  else if (s == snail_->sprite_hidding_in_shell) sprite_accessory_ = sprite_hidding_in_shell_;
  else sprite_accessory_ = nullptr;
}

void SnailSpriteAccessory::project() { project(create_prop()); }

void SnailSpriteAccessory::project(Ref<Prop> prop) {
  prop->set_position(snail_->position());
  Stage::current()->add_object_in_runtime(prop);
  prop->draw_in_foreground = true;
  f32 angle = (f32)(services().rand.next(90) - 135) * DEG;
  prop->project_with_rotation(Vector2((f32)cos((f64)angle), (f32)sin((f64)angle)), (f32)services().rand.next(30, 50), 30.0f);
}

void RocketAccessory::load_content() {
  SnailSpriteAccessory::load_content("spriteset/snail-rocket");
  walk_air_ = sprite_walk_;
  turn_down_air_ = sprite_turn_down_;
  turn_up_air_ = sprite_turn_up_;
  walk_water_ = rm().sprite("spriteset/snail-rocket", "SnailWalkBubbles", CACHE_TEMPORARY);
  turn_down_water_ = rm().sprite("spriteset/snail-rocket", "SnailTurnDownBubbles", CACHE_TEMPORARY);
  turn_up_water_ = rm().sprite("spriteset/snail-rocket", "SnailTurnUpBubbles", CACHE_TEMPORARY);
}

void RocketAccessory::update_active_sprite() {
  bool water = snail_->is_under_liquid();
  sprite_walk_ = water ? walk_water_ : walk_air_;
  sprite_turn_down_ = water ? turn_down_water_ : turn_down_air_;
  sprite_turn_up_ = water ? turn_up_water_ : turn_up_air_;
  SnailSpriteAccessory::update_active_sprite();
}

Ref<Prop> RocketAccessory::create_prop() { return Prop::create_rocket(snail_->position()); }
Ref<Prop> HelmetAccessory::create_prop() { return Prop::create_helmet(snail_->position()); }
Ref<Prop> CrownAccessory::create_prop() { return Prop::create_crown(snail_->position()); }

void CrownAccessory::project() {
  SnailSpriteAccessory::project();
  SnailSpriteAccessory::project(Prop::create_kings_cape(snail_->position()));
}

// --- Snail -------------------------------------------------------------------------------------------

Snail::Snail(StageObjectType type) : MovingObject(type) { speed = WALKING_SPEED; }

Snail::~Snail() {
  for (SnailSpriteAccessory* a : owned_accessories_) delete a;
}

void Snail::copy(const StageObject& other) {
  MovingObject::copy(other);
  const Snail& s = static_cast<const Snail&>(other);
  entering_stage_exit_sprite_ = s.entering_stage_exit_sprite_;
  sprite_hidding_in_shell = s.sprite_hidding_in_shell;
  sprite_byting = s.sprite_byting;
  sprite_chewing = s.sprite_chewing;
  death_with_stage_exit_sprite = s.death_with_stage_exit_sprite;
  sprite_empaled = s.sprite_empaled;
  sprite_dead_broken_shell = s.sprite_dead_broken_shell;
  allow_rocket_pickup_ = s.allow_rocket_pickup_;
  allow_eat_apple_ = s.allow_eat_apple_;
  allow_affected_by_salt_ = s.allow_affected_by_salt_;
  allow_jump_on_trampoline_ = s.allow_jump_on_trampoline_;
  allow_object_pickup_ = s.allow_object_pickup_;
  allow_stage_statistics = s.allow_stage_statistics;
  allow_killed_by_evil_snail_ = s.allow_killed_by_evil_snail_;
  allow_switch_activation_ = s.allow_switch_activation_;
  allow_enter_stage_exit_ = s.allow_enter_stage_exit_;
}

bool Snail::can_activate_switch() const {
  return allow_switch_activation_ && snail_status == SnailStatus::Normal && is_visible() && is_attached_to_path();
}

bool Snail::can_eat_apple() const {
  return allow_eat_apple_ && snail_status == SnailStatus::Normal && !is_eating() && is_visible() && !is_under_liquid() &&
         is_attached_to_path() && path_node_->value->wall_type() == PathSegment::SegmentType::Floor;
}

bool Snail::can_be_affected_by_salt() const {
  return allow_affected_by_salt_ && snail_status != SnailStatus::Hidding && is_visible() && is_attached_to_path() && !is_under_liquid();
}

bool Snail::can_eat_vitamins() const {
  return allow_rocket_pickup_ && snail_status != SnailStatus::Byting && snail_status != SnailStatus::Chewing &&
         snail_status != SnailStatus::ExitingStage && is_visible() && !is_vitaminized();
}

bool Snail::can_jump_trampoline() const {
  return allow_jump_on_trampoline_ && is_walking_on_floor() && is_visible() && !is_under_liquid() &&
         (state_ == MovingState::Walking || state_ == MovingState::Stopped);
}

bool Snail::can_enter_stage() const {
  return allow_enter_stage_exit_ && is_attached_to_path() && state_ == MovingState::Walking && is_visible() &&
         snail_status != SnailStatus::ExitingStage;
}

void Snail::set_sprite(const Sprite* s) {
  if (sprite() == s) return;
  MovingObject::set_sprite(s);
  sprite_changed();
}

void Snail::load_content() {
  MovingObject::load_content();
  StrView res = resource_id;
  walk_sprite = rm().sprite(res, SPRITE_SNAIL_WALK, CACHE_TEMPORARY);
  inner_turn_sprite = rm().sprite(res, SPRITE_SNAIL_TURN_UP, CACHE_TEMPORARY);
  outer_turn_sprite = rm().sprite(res, SPRITE_SNAIL_TURN_DOWN, CACHE_TEMPORARY);
  entering_stage_exit_sprite_ = rm().sprite(res, SPRITE_SNAIL_ENTERING_STAGE_EXIT, CACHE_TEMPORARY);
  sprite_hidding_in_shell = rm().sprite(res, SPRITE_SNAIL_HIDDING_IN_SHELL, CACHE_TEMPORARY);
  sprite_byting = rm().sprite(res, SPRITE_SNAIL_BYTING, CACHE_TEMPORARY);
  sprite_chewing = rm().sprite(res, SPRITE_SNAIL_CHEWING, CACHE_TEMPORARY);
  death_with_stage_exit_sprite = rm().sprite(res, SPRITE_DEATH_STAGE_EXIT, CACHE_TEMPORARY);
  sprite_empaled = rm().sprite(res, SPRITE_SNAIL_EMPALED, CACHE_TEMPORARY);
  sprite_dead_broken_shell = rm().sprite(res, SPRITE_SNAIL_DEAD_BROKEN_SHELL, CACHE_TEMPORARY);
  bubbles_anim_ = make_ref<SpriteAnimation>(rm().sprite("spriteset/anim-snails", SPRITE_SNAIL_BREATHING_BUBBLES, CACHE_TEMPORARY));
  bubbles_anim_->autohide = true;
  add_accessory(rocket_accessory_ = new RocketAccessory(this));
  add_accessory(helmet_accessory_ = new HelmetAccessory(this));
  killed_by_fire_ = rm().sample(audio_tags::SNAIL_KILLED_FIRE, CACHE_TEMPORARY, this);
  death_sounds_[0] = rm().sample(audio_tags::SNAIL_DEATH_1, CACHE_TEMPORARY, this);
  death_sounds_[1] = rm().sample(audio_tags::SNAIL_DEATH_2, CACHE_TEMPORARY, this);
  death_sounds_[2] = rm().sample(audio_tags::SNAIL_DEATH_3, CACHE_TEMPORARY, this);
  death_sounds_[3] = rm().sample(audio_tags::SNAIL_DEATH_4, CACHE_TEMPORARY, this);
  entering_exit_sound_ = rm().sample(audio_tags::SNAIL_ENTERING_EXIT, CACHE_TEMPORARY, this);
  breath_underwater_sound_ = rm().sample(audio_tags::SNAIL_BREATH_UNDERWATER, CACHE_TEMPORARY, this);
}

void Snail::add_accessory(SnailSpriteAccessory* a) {
  a->load_content();
  accessories_.push(a);
  owned_accessories_.push(a);
}

void Snail::on_last_frame() {
  switch (snail_status) {
    case SnailStatus::DeathByFire:
      set_position(Vector2(aa_bounding_box.left() + aa_bounding_box.width() / 2, aa_bounding_box.top() + aa_bounding_box.height() / 2));
      set_sprite(rm().sprite("spriteset/stage-objects", SPRITE_DEATH_BY_FIRE, CACHE_TEMPORARY));
      current_frame = 0;
      set_rotation(0);
      snail_status = SnailStatus::DeathByFireSmoke;
      break;
    case SnailStatus::DeathByFireSmoke: dispose_from_stage(); break;
    case SnailStatus::DeathBySpikes:
    case SnailStatus::DeathWithStageExitEffect:
    case SnailStatus::Hidding: break;
    case SnailStatus::Byting: set_chewing_apple(); break;
    case SnailStatus::ExitingStage: {
      StageStats& st = Stage::current()->stats;
      st.set_num_snails_safe(st.num_snails_safe() + 1);
      dispose_from_stage();
      break;
    }
    default:
      if (!is_dead()) MovingObject::on_last_frame();
      break;
  }
}

void Snail::on_tile_collision(PathSegment::SegmentType) {
  switch (snail_status) {
    case SnailStatus::Hibernate:
    case SnailStatus::Hidding: state_ = MovingState::Stopped; break;
    case SnailStatus::Normal: state_ = MovingState::Walking; break;
    default: state_ = MovingState::Stopped; break;
  }
}

void Snail::do_walk(const BrainGameTime& t) {
  const PathSegment& seg = *path_node_->value;
  set_position(position() + seg.normal() * speed * (f32)(i32)direction * (f32)t.elapsed_game().total_ms());
  update_bounding_box();
  Vector2 start = direction == WalkDirection::Clockwise ? seg.p0() : seg.p1();
  f32 walked = (start - head_point()).length();
  f32 excess = walked - seg.length();
  if (excess <= 0) return;
  BoardPathNode* prev = path_node_;
  BoardPathNode* next = direction == WalkDirection::Clockwise ? path_node_->next : path_node_->previous;
  if (can_walk_on_path(next)) {
    path_node_ = next;
    if (path_node_->value->rotation() != rotation()) {
      if (prev->value->classify(*path_node_->value) == (f32)(i32)direction) set_state_to_outer_turn(excess);
      else set_state_to_inner_turn(excess);
    }
  } else {
    invert_direction();
    set_tail_in_end_of_path();
    update_bounding_box();
  }
}

bool Snail::current_path_reverses_walk() const {
  PathSegmentBehavior b = path_node_->value->behavior;
  if (b == PathSegmentBehavior::ReverseWalk) return true;
  if (b == PathSegmentBehavior::WalkableCCW && direction != WalkDirection::CounterClockwise) return true;
  if (b == PathSegmentBehavior::WalkableCW && direction != WalkDirection::Clockwise) return true;
  return false;
}

void Snail::update(const BrainGameTime& t) {
  MovingObject::update(t);
  if (is_attached_to_path() && snail_status != SnailStatus::Hibernate && current_path_reverses_walk()) {
    if (path_node_->value->behavior == PathSegmentBehavior::ReverseWalk) hibernate();
    else invert_direction();  // a true reverse walk tile
  }
  switch (snail_status) {
    case SnailStatus::Chewing:
      eating_elapsed_ += t.elapsed_game().total_ms();
      if (eating_elapsed_ > EATING_APPLE_TIME) {
        if (apple_ && collides(*apple_) && apple_->can_be_eaten()) set_biting_apple();
        else remove_eating_apple();
      }
      break;
    case SnailStatus::Hidding:
      if (!is_falling()) {
        generic_timer_ -= t.elapsed_game().total_ms();
        if (generic_timer_ < 0) {
          set_state_to_walk();  // wake up
          update_bounding_box();
          reposition_object_in_quadtree();
          bool head_in_salt = false;
          if (quadtree) {
            Array<QuadtreeContainable*> found;
            quadtree->colliding_objects(this, Stage::QUADTREE_STAGEOBJ_LIST_IDX, found);
            for (QuadtreeContainable* c : found) {
              StageObject* o = static_cast<StageObject*>(c);
              if (o->type() == StageObjectType::Salt && check_collision_with_head(o->aa_bounding_box)) head_in_salt = true;
              if (head_in_salt) break;
            }
          }
          if (head_in_salt) invert_direction();
          static_flags |= static_flags::CanWalkOnWalls;
          snail_status = SnailStatus::Normal;
          set_state_to_walk();
        }
      }
      break;
    case SnailStatus::Hibernate:
      if (is_attached_to_path() && !current_path_reverses_walk()) {
        static_flags |= static_flags::CanWalkOnWalls;
        snail_status = SnailStatus::Normal;
        set_state_to_walk();
      }
      break;
    default: break;
  }
  if (is_under_liquid() && snail_status != SnailStatus::DeathByWater) {
    in_water_elapsed_ += t.elapsed_game().total_ms();
    if (in_water_elapsed_ > UNDER_WATER_TIME) kill_by_water();
  }
  for (u32 i = 0; i < accessories_.size(); ++i) accessories_[i]->update(t);
}

void Snail::after_update(const BrainGameTime& t) {
  MovingObject::after_update(t);
  if (is_dead() || is_disposed() || !is_under_water()) return;
  if (!bubbles_anim_->visible) {
    if (show_bubbles_elapsed_ == 0)
      show_bubbles_elapsed_ = (UNDER_WATER_TIME - in_water_elapsed_) * UNDER_WATER_BREATHING_MAX_TIME / UNDER_WATER_TIME;
    show_bubbles_elapsed_ -= t.elapsed_game().total_ms();
    if (show_bubbles_elapsed_ <= 0 && in_liquid_ref_->get_depth(head_point()) > (f32)bubbles_anim_->sprite->frames[0].rect.height &&
        in_water_elapsed_ < UNDER_WATER_TIME - bubbles_anim_->total_play_time()) {
      bubbles_anim_->visible = true;
      bubbles_anim_->reset();
      show_bubbles_elapsed_ = 0;
      bubbles_anim_->position = bb_transformed(HEAD_BB_INDEX).center();
      if (breath_underwater_sound_) breath_underwater_sound_->play();
    }
  } else {
    bubbles_anim_->update(t);
  }
}

void Snail::on_enter_liquid(StageObject* liquid) {
  MovingObject::on_enter_liquid(liquid);
  set_under_water();
  if (is_falling() && !is_hidding()) hide_in_shell(SnailStatus::Hidding);
  for (SnailSpriteAccessory* a : accessories_) a->on_enter_liquid();
  if (is_vitaminized() && vitamin_) vitamin_->on_snail_entered_liquid();
}

void Snail::on_exit_liquid() {
  MovingObject::on_exit_liquid();
  reset_under_water();
  for (SnailSpriteAccessory* a : accessories_) a->on_exit_liquid();
  if (is_vitaminized() && vitamin_) vitamin_->on_snail_exited_liquid();
}

void Snail::release_slime() {
  Ref<StageObject> slime = Stage::current()->stage_data().object(Slime::ID);
  if (!slime) return;
  slime->set_position(position());
  slime->set_rotation(rotation());
  Stage::current()->add_object_in_runtime(slime);
}

void Snail::remove_vitamin_if_needed() {
  if (vitamin_) {
    vitamin_->snail_removed();
    vitamin_ = nullptr;
  }
}

void Snail::draw(bool shadow) {
  MovingObject::draw(shadow);
  for (SnailSpriteAccessory* a : accessories_) a->draw(shadow);
  if (bubbles_anim_ && bubbles_anim_->visible)
    bubbles_anim_->draw(Stage::current()->sprite_batch(), bubbles_anim_->position, 0, sprite_effect, bubbles_anim_->blend_color);
}

void Snail::kill_with_projection() {
  play_random_death_sound();
  kill_me();
  set_rotation(0);
  f32 angle = (f32)(services().rand.next(90) - 135) * DEG;
  death_with_projection(Vector2((f32)cos((f64)angle), (f32)sin((f64)angle)), 30.0f);
}

void Snail::kill_with_floating_shell() {
  add_floating_shell();
  on_kill();
}

void Snail::kill_by_crate() {
  if (!is_evil_snail()) count_death(PlayerStats::Crate);
  if (!is_under_liquid()) kill_with_projection();
  else kill_with_floating_shell();
  on_kill();
}

void Snail::kill_by_touching_deadly_liquid() {
  if (!is_evil_snail()) count_death(PlayerStats::Acid);
  kill_with_projection();
  on_kill();
}

void Snail::kill_by_evil_snail() {
  if (!is_evil_snail()) count_death(PlayerStats::EvilSnail);
  kill_with_projection();
  on_kill();
}

void Snail::kill_by_laser() {
  if (!is_evil_snail()) count_death(PlayerStats::Laser);
  kill_with_projection();
  on_kill();
}

void Snail::kill_by_spikes(f32 spikes_rotation) {
  play_random_death_sound();
  if (!is_evil_snail()) count_death(PlayerStats::Spikes);
  if (is_falling())
    if (AchievementsManager* am = services().achievements) am->notify(achievements_type::EmpaleOneSnailWhileFalling);
  kill_me();
  set_sprite(sprite_empaled);
  current_frame = 0;
  sprite_playback_mode = PlaybackMode::PlayOnce;
  snail_status = SnailStatus::DeathBySpikes;
  update_bounding_box();
  if (!(rotation_ == 0 && spikes_rotation == 180)) rotation_ = spikes_rotation;  // the field, not the setter
  project_accessories(true);
  on_kill();
  StageStats& st = Stage::current()->stats;
  if (allow_stage_statistics && !death_accounted) {
    st.set_num_snails_disposed(st.num_snails_disposed() + 1);
    death_accounted = true;
  }
  if (allow_stage_statistics && !inactive_accounted) {
    st.set_num_snails_active(st.num_snails_active() - 1);
    inactive_accounted = true;
  }
}

void Snail::kill_by_fire() {
  if (!is_evil_snail()) count_death(PlayerStats::Fire);
  MovingObject::kill_by_fire();
  snail_status = SnailStatus::DeathByFire;
  project_accessories(true);
  on_kill();
}

void Snail::kill_by_sacrifice_switch() {
  if (!is_evil_snail()) count_death(PlayerStats::Sacrifice);
  hide();
  project_accessories(true);
  on_kill();
}

void Snail::kill_by_water() {
  if (!is_evil_snail()) count_death(PlayerStats::Water);
  kill();
  add_floating_shell();
  on_kill();
}

void Snail::on_hit_floor(bool breakable) {
  play_hit_floor_impact_sound(breakable);
  if (rotation() == 180) invert_direction();  // the 90 and 270 branches did nothing
  if (snail_status == SnailStatus::Normal) set_state_to_walk();
}

void Snail::sprite_changed() {
  for (SnailSpriteAccessory* a : accessories_)
    if (a->visible()) a->update_active_sprite();
}

BoundingSquare Snail::bb_transformed(i32 idx) const {
  const Frame& f = sprite()->frames[(u32)current_frame];
  if (f.with_collision_box) {
    if (idx < (i32)f.bounding_boxes.size()) return transform_bounding_box(f.bounding_boxes[(u32)idx]).to_bounding_square();
  } else if (idx < (i32)sprite()->bounding_boxes.size()) {
    return transform_bounding_box(sprite()->bounding_boxes[(u32)idx]).to_bounding_square();
  }
  return BoundingSquare();
}

bool Snail::check_collision_with_head(const BoundingSquare& bs) const { return bb_transformed(HEAD_BB_INDEX).collides(bs); }

bool Snail::check_line_collision_with_shell(Vector2 p0, Vector2 p1) const {
  Vector2 v;
  return bb_transformed(SHELL_BB_INDEX).intersects_line(p0, p1, v);
}

bool Snail::check_collision_with_liquid(StageObject* liquid) {
  if (is_hidding()) return check_collision_with_bb(SHELL_BB_INDEX, liquid->quadtree_collision_bb());
  return check_collision_with_head(liquid->quadtree_collision_bb());
}

bool Snail::check_collision_with_bb(i32 idx, const BoundingSquare& bs) const {
  const Frame& f = sprite()->frames[(u32)current_frame];
  i32 n = f.with_collision_box ? (i32)f.bounding_boxes.size() : (i32)sprite()->bounding_boxes.size();
  if (idx >= n) return false;
  return bb_transformed(idx).collides(bs);
}

void Snail::set_eating_apple(Apple* apple) {
  if (!can_eat_apple()) return;
  set_unvitaminized();
  if (is_turning()) {
    end_turning();
    if (direction == WalkDirection::CounterClockwise) set_object_ll_corner_to_point(apple->aa_bounding_box.lower_left);
    else set_object_lr_corner_to_point(apple->aa_bounding_box.lower_right);
  }
  apple_ = apple;
  set_biting_apple();
}

void Snail::set_biting_apple() {
  eating_elapsed_ = 0;
  set_sprite(sprite_byting);
  current_frame = 0;
  snail_status = SnailStatus::Byting;
  state_ = MovingState::Stopped;
  dynamic_flags |= dynamic_flags::IsEating;
  apple_->snail_bite();
}

void Snail::set_chewing_apple() {
  eating_elapsed_ = 0;
  set_sprite(sprite_chewing);
  current_frame = 0;
  snail_status = SnailStatus::Chewing;
}

void Snail::remove_eating_apple() {
  eating_elapsed_ = 0;
  set_state_to_walk();
  dynamic_flags &= ~dynamic_flags::IsEating;
  snail_status = SnailStatus::Normal;
  if (apple_) apple_->snail_stopped_eating();
  apple_ = nullptr;
}

void Snail::set_unvitaminized() {
  dynamic_flags &= ~dynamic_flags::IsVitaminized;
  adjust_snail_speed();
  rocket_accessory_->set_visible(false);
  helmet_accessory_->set_visible(false);
  remove_vitamin_if_needed();
}

void Snail::set_vitaminized(Vitamin* v) {
  if (!is_evil_snail())
    if (PlayerStats* s = stats()) s->set_total_boosts(s->total_boosts() + 1);
  vitamin_ = v;
  dynamic_flags |= dynamic_flags::IsVitaminized;
  adjust_snail_speed();
  rocket_accessory_->set_visible(true);
  helmet_accessory_->set_visible(true);
}

void Snail::set_under_water() {
  dynamic_flags |= dynamic_flags::IsUnderLiquid;
  adjust_snail_speed();
}

void Snail::adjust_snail_speed() {
  speed = is_vitaminized() ? WALKING_SPEED_VITAMINIZED : WALKING_SPEED;
  if (is_under_liquid()) speed *= WALKING_SPEED_UNDERWATER;
  frame_update_multiplier_ = speed / WALKING_SPEED;
}

void Snail::reset_under_water() {
  in_water_elapsed_ = 0;
  adjust_snail_speed();
}

void Snail::on_entering_stage_exit(Vector2 door) {
  if (entering_exit_sound_ && !entering_exit_sound_->is_playing()) entering_exit_sound_->play();
  set_sprite(entering_stage_exit_sprite_);
  current_frame = 0;
  snail_status = SnailStatus::ExitingStage;
  state_ = MovingState::None;
  set_position(door);
  if (is_snail_king()) Stage::current()->snail_king_delivered();
}

void Snail::jump_on_trampoline(f32 angle, f32 jump_speed) {
  set_state_to_airborne();
  set_rotation(0);
  f32 a = (90.0f - angle) * DEG;
  Vector2 dir = Vector2((f32)cos((f64)a), -(f32)sin((f64)a)) * jump_speed;
  if ((direction == WalkDirection::Clockwise && dir.x < -0.01) || (direction == WalkDirection::CounterClockwise && dir.x > 0.01))
    invert_direction();
  project(dir, jump_speed);
}

void Snail::hibernate() {
  if (!is_evil_snail())
    if (AchievementsManager* am = services().achievements) am->notify(achievements_type::HibernateASnail);
  hide_in_shell(SnailStatus::Hibernate);
  dettach_from_path();
}

void Snail::hide_in_shell(SnailStatus reason) {
  set_rotation(0);
  set_sprite(sprite_hidding_in_shell);
  current_frame = 0;
  update_bounding_box();
  sprite_playback_mode = PlaybackMode::PlayOnce;
  Vector2 p = position();
  bool cw = direction == WalkDirection::Clockwise;
  switch (state_) {
    case MovingState::InnerTurning:
      if (cw) {
        if (is_walking_on_ceiling()) {
          set_object_ur_corner_to_point(p);
          set_position(position() - Vector2(30, 0));
        } else if (is_climbing_a_wall()) {
          set_object_ll_corner_to_point(p);
        } else if (is_walking_on_floor()) {
          set_object_lr_corner_to_point(p);
        } else {  // going down a wall
          set_object_ul_corner_to_point(p);
          set_position(position() + Vector2(10, 0));
        }
      } else {
        if (is_walking_on_ceiling() || is_climbing_a_wall() || is_walking_on_floor()) set_object_lr_corner_to_point(p);
        else set_object_ur_corner_to_point(p + Vector2(-10, 0));  // "last minute hammering"
      }
      update_bounding_box();
      break;
    case MovingState::OuterTurning:
      if (cw) {
        if (is_walking_on_floor()) {
          set_object_lr_corner_to_point(p);
          set_position(position() - Vector2(10, 0));
        } else if (is_climbing_a_wall()) {
          set_object_ur_corner_to_point(p);
          set_position(position() + Vector2(-10, 1));
        } else if (is_walking_on_ceiling()) {
          set_object_ul_corner_to_point(p);
          set_position(position() + Vector2(1, 1));
        } else {
          set_object_ll_corner_to_point(p);
          set_position(position() + Vector2(10, 0));
        }
      } else {
        if (is_walking_on_floor()) {
          set_object_ll_corner_to_point(p);
          set_position(position() + Vector2(10, 0));
        } else if (is_climbing_a_wall()) {
          set_object_ul_corner_to_point(p);
          set_position(position() + Vector2(10, 1));
        } else if (is_walking_on_ceiling()) {
          set_object_ur_corner_to_point(p);
          set_position(position() + Vector2(-1, 1));
        } else {
          set_object_lr_corner_to_point(p);
          set_position(position() - Vector2(10, 0));
        }
      }
      update_bounding_box();
      dettach_from_path();
      break;
    default: adjust_object_to_path(10.0f); break;
  }
  state_ = MovingState::Stopped;
  snail_status = reason;
  if (snail_status == SnailStatus::Hidding) generic_timer_ = SNAIL_HIDDING_SCARE_TIME;
  static_flags &= ~static_flags::CanWalkOnWalls;
  if (is_attached_to_path() && path_node_->value->wall_type() != PathSegment::SegmentType::Floor) dettach_from_path();
}

bool Snail::collided_with_liquid_tap(const BoundingSquare& tap_bb) const {
  return is_attached_to_path() && state_ == MovingState::Walking && check_collision_with_head(tap_bb);
}

void Snail::collided_with_salt(const BoundingSquare& salt) {
  bool cw = direction == WalkDirection::Clockwise;
  if (!is_turning()) {
    if (is_walking_on_ceiling()) {
      set_rotation(0);  // or the snail falls on its back
      invert_direction();
    } else if (is_climbing_a_wall()) {
      invert_direction();
    }
    hide_in_shell(SnailStatus::Hidding);
  } else if (is_outer_turning()) {
    bool first_half = current_frame < (i32)sprite()->frame_count() / 2;
    if (is_walking_on_ceiling()) {
      set_rotation(0);
      hide_in_shell(SnailStatus::Hidding);
      if (!first_half) {
        if (cw) set_object_ul_corner_to_point(salt.upper_right + Vector2(0, 1));
        else set_object_ur_corner_to_point(salt.upper_left + Vector2(0, 1));
        invert_direction();
      }
    } else if (is_walking_on_floor()) {
      hide_in_shell(SnailStatus::Hidding);
      if (!first_half) {
        if (cw) set_object_lr_corner_to_point(salt.lower_left + Vector2(0, -1));
        else set_object_ll_corner_to_point(salt.lower_right + Vector2(0, -1));
      } else {
        invert_direction();
      }
    } else if (is_climbing_a_wall()) {
      hide_in_shell(SnailStatus::Hidding);
      invert_direction();
      if (first_half) {
        if (direction == WalkDirection::Clockwise) set_object_ur_corner_to_point(salt.lower_left + Vector2(0, 1));
        else set_object_ul_corner_to_point(salt.lower_right + Vector2(0, 1));
      }
    } else {
      hide_in_shell(SnailStatus::Hidding);
    }
  } else {  // inner turning
    bool first_half = current_frame < (i32)sprite()->frame_count() / 2;
    if (is_climbing_a_wall()) {
      if (!first_half) {
        Vector2 stored = position();
        hide_in_shell(SnailStatus::Hidding);
        invert_direction();
        if (direction == WalkDirection::Clockwise) set_object_ll_corner_to_point(stored + Vector2(1, -1));
        else set_object_lr_corner_to_point(stored + Vector2(-1, -1));
      }
    } else if (is_walking_on_ceiling()) {
      Vector2 stored = position();
      hide_in_shell(SnailStatus::Hidding);
      invert_direction();
      if (direction == WalkDirection::Clockwise) set_object_ul_corner_to_point(stored + Vector2(1, 1));
      else set_object_ur_corner_to_point(stored + Vector2(-1, 1));
    } else if (is_walking_on_floor()) {
      Vector2 stored = position();
      hide_in_shell(SnailStatus::Hidding);
      if (direction == WalkDirection::Clockwise) set_object_ll_corner_to_point(stored + Vector2(1, 1));
      else set_object_lr_corner_to_point(stored + Vector2(-1, 1));
    } else {
      hide_in_shell(SnailStatus::Hidding);
    }
  }
}

void Snail::death_with_projection(Vector2 dir, f32 spd) {
  project(dir, spd);
  project_accessories(true);
  snail_status = SnailStatus::DeathWithStageExitEffect;
  set_sprite(death_with_stage_exit_sprite);
  current_frame = 0;
}

void Snail::unempale_from_spikes() {
  effects_blender.add(make_ref<GravityEffect>(settings().gravity, 0.0f), TRANSF_EFFECT_GRAVITY);
  set_sprite(sprite_dead_broken_shell);
}

void Snail::project_accessories(bool project_crown) {
  for (u32 i = 0; i < accessories_.size(); ++i) {
    SnailSpriteAccessory* a = accessories_[i];
    if (!a->visible()) continue;
    if (a->is_crown() && !project_crown) continue;
    a->project();
    accessories_.remove_at(i);
    --i;
  }
}

bool Snail::is_climbing_a_wall() const {
  if (!is_attached_to_path()) return false;
  PathSegment::SegmentType w = path_node_->value->wall_type();
  return (direction == WalkDirection::Clockwise && w == PathSegment::SegmentType::RightWall) ||
         (direction == WalkDirection::CounterClockwise && w == PathSegment::SegmentType::LeftWall);
}

bool Snail::is_walking_on_ceiling() const {
  return is_attached_to_path() && path_node_->value->wall_type() == PathSegment::SegmentType::Ceiling;
}

bool Snail::is_walking_on_floor() const {
  return is_attached_to_path() && path_node_->value->wall_type() == PathSegment::SegmentType::Floor;
}

void Snail::play_random_death_sound() {
  i32 i = services().rand.next(4);
  if (death_sounds_[i]) death_sounds_[i]->play();
}

void Snail::init_from_record(const Record& r) {
  MovingObject::init_from_record(r);
  allow_rocket_pickup_ = r.get_bool("allowRocketPickUp", true);
  allow_eat_apple_ = r.get_bool("allowEatApple", true);
  allow_affected_by_salt_ = r.get_bool("allowAffectedBySalt", true);
  allow_jump_on_trampoline_ = r.get_bool("allowJumpOnTrampoline", true);
  allow_object_pickup_ = r.get_bool("allowObjectPickup", true);
  allow_stage_statistics = r.get_bool("allowStageStatistics", true);
  allow_killed_by_evil_snail_ = r.get_bool("allowKilledByEvilSnail", true);
  allow_switch_activation_ = r.get_bool("allowSwitchActivation", true);
  allow_enter_stage_exit_ = r.get_bool("allowEnterStageExit", true);
}

void Snail::kill_by_explosion(Explosion* e) {
  if (!is_evil_snail() && e) {
    if (e->source_is_box()) count_death(PlayerStats::CrateExplosion);
    if (e->source_is_dynamite()) count_death(PlayerStats::Dynamite);
  }
  kill_with_projection();
  on_kill();
}

// --- SnailKing / EvilSnail ---------------------------------------------------------------------------

void SnailKing::initialize() {
  Snail::initialize();
  CrownAccessory* crown = new CrownAccessory(this);
  add_accessory(crown);
  crown->set_visible(true);
}

void EvilSnail::update(const BrainGameTime& t) {
  Snail::update(t);
  do_quadtree_collisions(Stage::QUADTREE_SNAIL_LIST_IDX);
}

void EvilSnail::on_collide(QuadtreeContainable& obj, i32) {
  Snail* s = static_cast<StageObject*>(&obj)->as_snail();
  if (s && s->can_be_killed_by_evil_snail() && can_kill_snail()) s->kill_by_evil_snail();
}

}  // namespace snails

namespace snails {

void Snail::add_floating_shell() {
  Ref<StageObject> obj = Stage::current()->stage_data().object(SnailShell::ID);
  if (obj && obj->type() == StageObjectType::SnailShell) {
    SnailShell* shell = static_cast<SnailShell*>(obj.get());
    shell->set_position(position());
    shell->set_rotation(rotation());
    shell->direction = direction;
    shell->set_direction(shell->direction);
    shell->float_death(in_liquid_ref_, FLOAT_SPEED, !is_hidding() && !is_turning());
    shell->update_bounding_box();
    if (is_attached_to_path()) shell->adjust_object_to_path(*path_node_->value, 0, 0, 0, 0);  // out of the wall if needed
    Stage::current()->add_object_in_runtime(obj);
  }
  dispose_from_stage();
}

}  // namespace snails
