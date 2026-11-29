#include "stage_objects/explosion.h"

#include "consts.h"
#include "game_services.h"
#include "player/achievements.h"
#include "player/achievements_type.h"
#include "resources/resource_manager.h"
#include "stage_objects/snail.h"
#include "stages/stage.h"
#include "stages/stage_data.h"

namespace snails {

static ResourceManager& rm() { return *services().resources; }

// --- StageObject.Explode -----------------------------------------------------------------------------

Explosion* StageObject::explode(i32 tile_kill_bb_size, i32 obj_kill_bb_size, i32 radius_type, i32 objects_affected,
                                Vector2 center, bool destroy_unbreakable_tiles, const Sprite* explosion_sprite,
                                const Sprite* explosion_end_sprite, bool dispose, bool is_under_liquid) {
  Stage* st = Stage::current();
  Ref<StageObject> obj = st->stage_data().object(Explosion::ID);
  if (!obj || obj->type() != StageObjectType::Explosion) return nullptr;
  Explosion* e = static_cast<Explosion*>(obj.get());
  e->set_position(center);
  e->tile_kill_bb_size = (Explosion::ExplosionSize)tile_kill_bb_size;
  e->object_kill_bb_size = (Explosion::ExplosionSize)obj_kill_bb_size;
  e->radius_type = (Explosion::ExplosionRadiusType)radius_type;
  e->affected_objects = objects_affected;
  e->destroy_unbreakable_tiles = destroy_unbreakable_tiles;
  if (explosion_end_sprite) e->smoke_sprite = explosion_end_sprite;
  e->throw_particles = !this->is_under_liquid();
  e->set_under_liquid(is_under_liquid);
  e->explosion_source = this;
  if (explosion_sprite) e->set_sprite(explosion_sprite);
  st->add_object_in_runtime(obj);
  if (dispose) st->dispose_object(this);
  return e;
}

// --- Explosion ---------------------------------------------------------------------------------------

void Explosion::copy(const StageObject& other) {
  StageObject::copy(other);
  const Explosion& e = static_cast<const Explosion&>(other);
  for (i32 i = 0; i < 3; ++i) explosion_sample_[i] = e.explosion_sample_[i];
}

void Explosion::load_content() {
  StageObject::load_content();
  explosion_sample_[0] = rm().sample(audio_tags::EXPLOSION_1, CACHE_TEMPORARY, this);
  explosion_sample_[1] = rm().sample(audio_tags::EXPLOSION_2, CACHE_TEMPORARY, this);
  explosion_sample_[2] = rm().sample(audio_tags::EXPLOSION_3, CACHE_TEMPORARY, this);
  underwater_sample_ = rm().sample(audio_tags::EXPLOSION_UNDERWATER, CACHE_TEMPORARY, this);
  smoke_sprite = rm().sprite("spriteset/stage-objects", "ExplosionSmoke", CACHE_TEMPORARY);
}

BoundingSquare Explosion::obj_collision_bb() const {
  return sprite()->bounding_boxes[(u32)tile_kill_bb_size].transform(position());  // TileKillBBSize, as in the original
}

void Explosion::on_added_to_stage() {
  const Sprite* s = sprite();
  if (radius_type == ExplosionRadiusType::Circle) {
    tiles_collision_bs_ = transform_bounding_circle(s->bounding_circles[(u32)tile_kill_bb_size]);
    tiles_collision_bb_ = tiles_collision_bs_.containing_square();
    obj_collision_bs_ = transform_bounding_circle(s->bounding_circles[(u32)object_kill_bb_size]);
    obj_collision_bb_ = obj_collision_bs_.containing_square();
  } else {
    tiles_collision_bb_ = s->bounding_boxes[(u32)tile_kill_bb_size].transform(position());
    obj_collision_bb_ = obj_collision_bb();
  }
  reposition_object_in_quadtree();
  Stage::current()->send_explosion_notification(this);
}

static bool is_box_type(StageObjectType t) {
  return t == StageObjectType::Box || t == StageObjectType::Copper || t == StageObjectType::DynamiteBox ||
         t == StageObjectType::DynamiteBoxTriggered || t == StageObjectType::DynamiteBoxCounted ||
         t == StageObjectType::DirectionalBox || t == StageObjectType::PopUpBox || t == StageObjectType::FadeInOutBox;
}
bool Explosion::source_is_box() const { return explosion_source && is_box_type(explosion_source->type()); }
bool Explosion::source_is_dynamite() const { return explosion_source && explosion_source->type() == StageObjectType::Dynamite; }

void Explosion::on_collide(QuadtreeContainable& obj, i32) {
  StageObject* o = static_cast<StageObject*>(&obj);
  if (!o->can_die_with_explosions()) return;
  bool is_snail = o->as_snail() != nullptr;
  if (!o->can_die_with_any_type_of_explosion()) {
    if (!(affected_objects & Objects) && !is_snail) return;
    if (!(affected_objects & Snails) && is_snail) return;
  }
  bool hit = radius_type == ExplosionRadiusType::Circle ? obj_collision_bs_.collides(o->quadtree_collision_bb())
                                                         : obj_collision_bb_.collides(o->quadtree_collision_bb());
  if (!hit) return;
  o->kill_by_explosion(this);
  if (is_snail && !o->as_snail()->is_evil_snail() && source_is_dynamite()) {
    if (++count_snails_exploded_ >= KILL_50_WITH_A_SINGLE_DYNAMITE_QUANTITY)
      if (AchievementsManager* am = services().achievements) am->notify(achievements_type::Kill50WithASingleDynamite);
  }
}

void Explosion::update(const BrainGameTime& t) {
  StageObject::update(t);
  if (smoking_) return;  // smoke does not kill
  if (exploded_) {
    do_quadtree_collisions(Stage::QUADTREE_STAGEOBJ_LIST_IDX);
    do_quadtree_collisions(Stage::QUADTREE_SNAIL_LIST_IDX);
    return;
  }
  if (affected_objects & Tiles) check_collision_with_tiles();
  bool liquid = is_under_liquid();
  Stage::current()->camera().shake(liquid ? CAMERA_SHAKE_TIME_LIQUID : CAMERA_SHAKE_TIME,
                                   liquid ? CAMERA_SHAKE_STRENGHT_LIQUID : CAMERA_SHAKE_STRENGHT);
  // Rumble (WithRumbble) comes with gamepad vibration.
  Ref<Sample> s = liquid ? underwater_sample_ : explosion_sample_[services().rand.next(3)];
  if (s) s->play();
  exploded_ = true;
}

void Explosion::check_collision_with_tiles() {
  Board& board = Stage::current()->board();
  TileCellCoords ul = board.coords_from_position(tiles_collision_bb_.upper_left);
  TileCellCoords lr = board.coords_from_position(tiles_collision_bb_.lower_right);
  if (ul.col_index < 0) ul.col_index = 0;
  if (ul.row_index < 0) ul.row_index = 0;
  for (i32 col = ul.col_index; col <= lr.col_index && col < board.columns(); ++col)
    for (i32 row = ul.row_index; row <= lr.row_index && row < board.rows(); ++row) {
      TileCell* cell = board.cell(row, col);
      if (!cell || !cell->tile || !(cell->tile->is_breakable() || destroy_unbreakable_tiles)) continue;
      BoundingSquare bb(Vector2((f32)(col * Stage::TILE_WIDTH), (f32)(row * Stage::TILE_HEIGHT)), Stage::TILE_WIDTH, Stage::TILE_HEIGHT);
      bool hit = radius_type == ExplosionRadiusType::Circle ? tiles_collision_bs_.collides(bb) : tiles_collision_bb_.collides(bb);
      if (!hit) continue;
      if (throw_particles) cell->break_tile();
      board.remove_tile_at(col, row);
    }
}

void Explosion::on_last_frame() {
  if (!smoking_) {
    smoking_ = true;
    current_frame = 0;
    set_sprite(smoke_sprite);
  } else {
    dispose_from_stage();
  }
}

// --- Dynamite ----------------------------------------------------------------------------------------

Dynamite::Dynamite() : MovingObject(StageObjectType::Dynamite) { frames_per_time_ = EXPLOSION_TIME; }

void Dynamite::copy(const StageObject& other) {
  MovingObject::copy(other);
  const Dynamite& d = static_cast<const Dynamite&>(other);
  fuse_sample_ = d.fuse_sample_;
  beep_sample_ = d.beep_sample_;
}

void Dynamite::load_content() {
  MovingObject::load_content();
  fuse_sample_ = rm().sample(audio_tags::FUSE, CACHE_TEMPORARY, this);
  beep_sample_ = rm().sample(audio_tags::DYNAMITE_BEEP, CACHE_TEMPORARY, this);
  radius_sprite_ = rm().sprite("spriteset/dynamite", "DynamiteRadius", CACHE_TEMPORARY);
  fuse_sprite_ = rm().sprite("spriteset/dynamite", "Fuse", CACHE_TEMPORARY);
  fuse_flame_sprite_ = rm().sprite("spriteset/dynamite", "Flame", CACHE_TEMPORARY);
}

void Dynamite::initialize() {
  MovingObject::initialize();
  blink_time_ = 300;
  blink_current_ = 0;
  radius_visible_ = true;
  burning_ = true;
  fuse_anim_ = make_ref<SpriteAnimation>(fuse_sprite_);
  fuse_anim_->on_last_frame.add(Event<>::Handler::bind<Dynamite, &Dynamite::fuse_on_last_frame>(this));
  fuse_flame_anim_ = make_ref<SpriteAnimation>(fuse_flame_sprite_);
}

void Dynamite::on_added_to_stage() {
  if (fuse_sample_) fuse_sample_->play(true);
}

void Dynamite::explode() {
  if (fuse_sample_) fuse_sample_->stop();
  StageObject::explode((i32)Explosion::ExplosionSize::Medium, (i32)Explosion::ExplosionSize::Medium,
                       (i32)Explosion::ExplosionRadiusType::Circle, Explosion::All, position(), false, nullptr, nullptr, true, false);
}

void Dynamite::stop_samples() {
  if (fuse_sample_) fuse_sample_->stop();
  MovingObject::stop_samples();
}

void Dynamite::update(const BrainGameTime& t) {
  MovingObject::update(t);
  if (!burning_) return;
  fuse_anim_->update(t);
  fuse_flame_anim_->update(t);
  blink_current_ += t.elapsed_game().total_ms();
  if (blink_current_ > blink_time_) {
    radius_visible_ = !radius_visible_;
    blink_current_ -= blink_time_;
    blink_time_ *= 0.92f;
    if (radius_visible_ && beep_sample_) beep_sample_->play();
    if (blink_time_ < 20) blink_time_ = 20;
  }
}

void Dynamite::draw(bool shadow) {
  MovingObject::draw(shadow);
  SpriteBatch& sb = Stage::current()->sprite_batch();
  if (fuse_anim_) fuse_anim_->draw(sb, position());
  if (burning_ && fuse_flame_anim_) fuse_flame_anim_->draw(sb, position());
}

void Dynamite::foreground_draw() {
  MovingObject::foreground_draw();
  if (radius_visible_ && radius_sprite_) radius_sprite_->draw(Stage::current()->sprite_batch(), position());
}

void Dynamite::on_enter_liquid(StageObject* liquid) {
  if (liquid->type() == StageObjectType::Water) {
    MovingObject::on_enter_liquid(liquid);
    if (fuse_sample_) fuse_sample_->stop();
    sprite_animation_active = false;
    extinguish();
  } else if (liquid->type() == StageObjectType::Acid) {
    explode();
  }
}

void Dynamite::extinguish() {
  radius_visible_ = false;
  blink_current_ = 0;
  if (fuse_flame_anim_) fuse_flame_anim_->visible = false;
  if (fuse_anim_) fuse_anim_->pause_play();
  burning_ = false;
}

}  // namespace snails
