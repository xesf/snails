#include "stages/stage.h"

#include <math.h>

#include "audio/audio_managers.h"
#include "core/log.h"
#include "tool_objects/tool_object.h"
#include "configuration/game_settings.h"
#include "resources/resource_manager.h"
#include "snails_game.h"
#include "stage_objects/snail.h"
#include "screens/gameplay_screen.h"
#include "stages/gameplay_input.h"
#include "stages/hud/stage_hud.h"
#include "stages/stage_cursor.h"
#include "screens/how_to_play_screen.h"
#include "stage_objects/tutorial_sign.h"
#include "tutorials/tutorial.h"
#include "stages/stage_data.h"
#include "stages/stage_object.h"

namespace snails {

Stage* Stage::current_ = nullptr;
Stage::StageLoadingContext Stage::loading_context = Stage::StageLoadingContext::Gameplay;

static PlayerProfile* profile() {
  SnailsGame* g = SnailsGame::instance();
  return g ? g->profiles().current_profile() : nullptr;
}

template <typename T>
static void remove_value(Array<T>& a, const T& v) {
  for (u32 i = 0; i < a.size(); ++i)
    if (a[i] == v) {
      a.remove_at(i);
      return;
    }
}

Stage::Stage(const LevelStage& ls)
    : level_stage(ls), gold_medal_criteria(this), silver_medal_criteria(this), bronze_medal_criteria(this), board_(new Board()),
      hud_(new StageHUD()), cursor_(new StageCursor()), camera_(this) {
  current_ = this;
  stage_area_ = BoundingSquare(Vector2(), Vector2((f32)services().screen_width, (f32)services().screen_height));
  hud_center_ = Vector2((f32)services().screen_width / 2, (f32)services().screen_height / 2);
}

Stage::~Stage() {
  for (ParticlesEffect* p : particles) delete p;
  // The objects reference the board's quadtree; drop them first.
  snails.clear();
  objects.clear();
  objects_add.clear();
  graveyard_.clear();
  delete hud_;
  delete cursor_;
  delete board_;
  if (current_ == this) current_ = nullptr;
}

StageData& Stage::stage_data() const { return *Levels::current()->stage_data(); }
SpriteBatch& Stage::sprite_batch() const { return *services().sprite_batch; }
Color Stage::shadow_color() const { return Levels::current_theme_settings ? Levels::current_theme_settings->shadow_color : Color(); }

void Stage::set_mission_state(MissionStateType s) {
  if (mission_state_ == s) return;
  mission_state_ = s;
  hud_->mission_state_changed();
}

Vector2 Stage::startup_camera_poi() const {
  return Vector2((startup_center.x - 1) * TILE_WIDTH + TILE_WIDTH / 2, (startup_center.y - 1) * TILE_HEIGHT + TILE_HEIGHT / 2);
}

void Stage::initialize() {
  if (time_multiplier) *time_multiplier = NORMAL_TIME_MULTIPLIER;
  stats = StageStats();
  stats.set_num_snails_to_save(level_stage.snails_to_save);
  if (level_stage.goal == GoalType::TimeAttack) stats.timer = level_stage.target_time;
  hud_->initialize();
  cursor_->initialize();
  camera_.initialize();
  if (SnailsGame* g = SnailsGame::instance()) g->set_active_camera(&camera_);
  for (const Ref<SnailsBackgroundLayer>& l : layers) l->initialize();
  stage_ended_timer_ = 0;
  mission_state_check_timer_ = 0;
  if (SnailsGame* g = SnailsGame::instance()) g->reset_game_time();
  startup_tutorial_topics.clear();
  if (!startup_topics_string.empty()) {
    StrView s = startup_topics_string;
    u32 start = 0;
    for (u32 i = 0; i <= s.len; ++i)
      if (i == s.len || s[i] == ',') {
        String part(s.sub(start, i - start));
        startup_tutorial_topics.push((i32)strtol(part.c_str(), nullptr, 10));
        start = i + 1;
      }
  }
}

void Stage::load_content() {
  hud_->load_content();
  cursor_->load_content();
  stage_area_ = hud_->stage_area;
  hud_center_ = hud_->hud_center;
  board_->load_content();
  stats.set_num_snails_to_release(total_snails_to_release());
  for (const Ref<SnailsBackgroundLayer>& l : layers) l->load_content(*services().resources);
  set_mission_state(MissionStateType::Starting);
  mission_failed_reason_ = MissionFailedReasonType::Incomplete;
  camera_.set_origin_to_hud_center(hud_center_);
  stage_completed_sound_ = services().resources->sample(audio_tags::STAGE_COMPLETED, CACHE_TEMPORARY);
}

i32 Stage::total_snails_to_release() const {
  i32 n = 0;
  for (const Ref<StageObject>& o : objects)
    if (o->type() == StageObjectType::StageEntrance) n += o->snails_to_release_for_stats();
  return n;
}

void Stage::on_open_transition_ended() {
  // A replay skips the start-up topics: the player dismissed them by hand in the original, and the
  // gameplay input (and the recorder's clock) does not run while they are up.
  if (gameplay_recorder.is_playing()) return;
  if (!startup_tutorial_topics.empty()) show_tutorial_topics(startup_tutorial_topics, true);
}

void Stage::show_tutorial_topics(const Array<i32>& ids, bool) {
  Tutorial* tut = Tutorial::instance();
  if (!tut) return;
  Array<TutorialTopic*> topics;
  tut->topics(ids, topics);
  HowToPlayScreen::pop_up(topics, true);
}

void Stage::start() {
  if (Levels* lv = Levels::current())
    if (StageSound* snd = lv->stage_sound()) snd->play_ambience();
  if (startup_camera_poi() != Vector2()) camera_.move_to(startup_camera_poi());
  else camera_.move_to_origin();
  if (settings().max_zoom_out != 1.0f) {
    camera_.full_zoom_out();
    camera_.center_in_stage();
  }
  state = StageState::Startup;
  hud_->show_incoming_message(IncomingMessage::MessageType::ClickToStart);
  query_gameplay_loading_recording();
}

void Stage::query_gameplay_loading_recording() {
  gameplay_recorder.enabled = false;
  gameplay_recorder.attach(gameplay_input);
  if (!GameplayRecorder::pending_recording.empty()) {
    gameplay_recorder.start_recording();
    gameplay_recorder.enabled = true;
  }
  if (!GameplayRecorder::pending_playback.empty()) {
    if (gameplay_recorder.load(GameplayRecorder::pending_playback.c_str())) gameplay_recorder.play();
    gameplay_recorder.enabled = true;
  }
  if (gameplay_recorder.enabled) GameplayRecorder::last_result = GameplayRecorder::Result();
  // Some stuff must be disabled or else gameplay recording may fail
  cursor_->end_pan_ease_out_enabled = !gameplay_recorder.enabled;
}

void Stage::startup_ended() {
  if (Levels* lv = Levels::current())
    if (StageSound* snd = lv->stage_sound()) snd->play_music();
  state = StageState::Playing;
  set_mission_state(MissionStateType::Running);
  hud_->on_stage_started();
  switch (level_stage.goal) {
    case GoalType::SnailDelivery: hud_->show_incoming_message(IncomingMessage::MessageType::DeliveryStart); break;
    case GoalType::SnailKiller: hud_->show_incoming_message(IncomingMessage::MessageType::SnailKillerStart); break;
    case GoalType::SnailKing: hud_->show_incoming_message(IncomingMessage::MessageType::SnailKingStart); break;
    case GoalType::TimeAttack: hud_->show_incoming_message(IncomingMessage::MessageType::TimeAttackStart); break;
  }
  camera_.stage_startup_zoom_in(startup_camera_poi());
  for (const Ref<StageObject>& o : objects) o->stage_startup_phase_ended();
}

void Stage::update_mission_state(const BrainGameTime& t) {
  if (mission_state_ == MissionStateType::Running) {
    mission_state_check_timer_ += t.elapsed_game().total_ms();
    if (mission_state_check_timer_ > STAGE_MISSION_CHECK_TIMER) {
      mission_state_check_timer_ = 0;
      MissionStateType prev = mission_state_;
      set_mission_state(check_mission_state(mission_failed_reason_));
      if (prev != mission_state_) {
        if (mission_state_ == MissionStateType::Completed) {
          if (stage_completed_sound_) stage_completed_sound_->play();
          hud_->show_incoming_message(IncomingMessage::MessageType::MissionCompleted);
          stage_completed_delay_ = stats.num_snails_active() > 0 ? STAGE_COMPLETION_DELAY_MORE_SNAILS : STAGE_COMPLETION_DELAY;
          hud_->stop_timer();
          stats.time_taken = stats.timer;
          if (level_stage.goal == GoalType::TimeAttack) stats.time_taken = TimeSpan{level_stage.target_time.ticks - stats.timer.ticks};
        } else if (mission_state_ == MissionStateType::Failed) {
          hud_->show_incoming_message(mission_failed_reason_ == MissionFailedReasonType::TimeExpired
                                          ? IncomingMessage::MessageType::TimeIsUp
                                          : IncomingMessage::MessageType::MissionFailed);
          stage_completed_delay_ = STAGE_FAILED_DELAY;
          hud_->stop_timer();
          state = StageState::Ended;
        }
      }
    }
  } else if ((stats.num_snails_active() == 0 && stats.num_snails_to_release() == 0) || mission_state_ == MissionStateType::Failed) {
    stage_ended_timer_ += t.elapsed_real().total_ms();
    if (stage_ended_timer_ > stage_completed_delay_) end_mission();
  }
}

void Stage::handle_events(const BrainGameTime&) {
  GameplayInput* in = gameplay_input;
  if (!in) return;
  Vector2 offset;
  if (settings().use_keyboard) {
    if (in->is(gameplay_buttons::CameraUp)) offset.y -= 5;
    if (in->is(gameplay_buttons::CameraDown)) offset.y += 5;
    if (in->is(gameplay_buttons::CameraLeft)) offset.x -= 5;
    if (in->is(gameplay_buttons::CameraRight)) offset.x += 5;
  } else if (settings().use_gamepad && in->camera_motion()) {
    offset.x += in->camera_motion_position.x * 7;
    offset.y += in->camera_motion_position.y * -7;  // y up on the stick
  }
  if (offset != Vector2()) camera_.move_by_offset(offset);
  if (in->action_pause() && !hud_->control_buttons_visible()) pause_game();
}

void Stage::update(const BrainGameTime& t) {
  if (state == StageState::Startup) {
    hud_->update_incoming_message(t);
    if (gameplay_input) {
      cursor_->controller_events(t);
      cursor_->update(t);
    }
    camera_.update(t);
    board_->update(t);
    for (const Ref<SnailsBackgroundLayer>& l : layers) l->update(&t, false);
    light_manager.update(t);
    return;
  }
  update_mission_state(t);
  hud_->update(t);
  if (gameplay_input) {
    cursor_->controller_events(t);
    cursor_->update(t);
  }
  for (const Ref<SnailsBackgroundLayer>& l : layers) l->update(&t, true);
  board_->update(t);
  for (u32 i = 0; i < objects.size(); ++i) objects[i]->update(t);  // indices: updates may append
  for (u32 i = 0; i < snails.size(); ++i) snails[i]->update(t);
  for (u32 i = 0; i < objects.size(); ++i) objects[i]->after_update(t);
  for (u32 i = 0; i < snails.size(); ++i) snails[i]->after_update(t);
  for (ParticlesEffect* p : particles)
    if (!p->ended) p->update(t);
  camera_.update(t);
  light_manager.update(t);
  process_objects_to_remove();
  process_particles_to_remove();
  process_objects_to_add();
  if (Levels* lv = Levels::current())
    if (StageSound* snd = lv->stage_sound()) snd->update(t);
  if (PlayerProfile* p = profile()) p->player_stats.total_playing_time.ticks += t.elapsed_real().ticks;
}

void Stage::begin_stage_batch() {
  SpriteBatchState st;  // Begin(Immediate, AlphaBlend, CurrentSampler, null, null, Camera.StageRenderEffect)
  st.sort = SpriteSortMode::Immediate;
  st.blend = BlendMode::AlphaBlend;
  st.transform = camera_.transform * services().render_transform;
  sprite_batch().begin(st);
}

void Stage::draw_layers(LayerType type) {
  for (const Ref<SnailsBackgroundLayer>& l : layers) {
    if (l->layer_type != type) continue;
    SpriteBatchState st;  // Begin(.., layer.BackgroundEffect)
    st.sort = SpriteSortMode::Immediate;
    st.blend = BlendMode::AlphaBlend;
    st.transform = l->world * services().render_transform;
    sprite_batch().begin(st);
    l->draw(sprite_batch());
    sprite_batch().end();
  }
}

void Stage::draw_objects(bool shadow, bool for_water_shade) {
  if (on_before_objects_draw) on_before_objects_draw(shadow, sprite_batch());
  for (StageObject* o : background_objects_draw_list) o->draw(shadow);
  for (const Ref<Snail>& s : snails) s->draw(shadow);
  board_->draw_background(shadow);
  for (StageObject* o : foreground_water_draw_list)
    if (!for_water_shade || !o->as_liquid()) o->draw(shadow);
  board_->draw(shadow);
  if (for_water_shade) return;
  for (StageObject* o : foreground_objects_draw_list) o->draw(shadow);
  for (StageObject* o : background_objects_draw_list) o->foreground_draw();
  for (ParticlesEffect* p : particles)
    if (!p->ended) p->draw(sprite_batch());
}

void Stage::draw() {
  draw_layers(LayerType::Background);
  begin_stage_batch();
  if (with_shadows) draw_objects(true, false);
  draw_objects(false, false);
  sprite_batch().end();
  draw_layers(LayerType::Foreground);
  light_manager.draw(camera_.transform * services().render_transform);
  SpriteBatchState st;  // Begin(Immediate, AlphaBlend, CurrentSampler, null, null, BrainGame.RenderEffect)
  st.sort = SpriteSortMode::Immediate;
  st.blend = BlendMode::AlphaBlend;
  st.transform = services().render_transform;
  sprite_batch().begin(st);
  hud_->draw(sprite_batch());
  cursor_->draw();
  sprite_batch().end();
}

void Stage::draw_board_view() {
  draw_layers(LayerType::Background);
  begin_stage_batch();
  if (with_shadows) draw_objects(true, false);
  draw_objects(false, false);
  sprite_batch().end();
  draw_layers(LayerType::Foreground);
}

void Stage::draw_for_thumbs() {
  camera_.move_to(startup_camera_poi());
  camera_.update_transform();
  for (const Ref<SnailsBackgroundLayer>& l : layers) l->update(nullptr, false);
  draw_layers(LayerType::Background);
  begin_stage_batch();
  draw_objects(false, false);
  sprite_batch().end();
  draw_layers(LayerType::Foreground);
}

Stage::MissionStateType Stage::check_mission_state(MissionFailedReasonType& reason) const {
  reason = MissionFailedReasonType::Incomplete;
  GoalType goal = level_stage.goal;
  if (goal == GoalType::SnailDelivery || goal == GoalType::SnailKiller || goal == GoalType::SnailKing) {
    if (stats.timer.total_seconds() / 60.0 >= 60) {
      reason = MissionFailedReasonType::TimeExpired;
      return MissionStateType::Failed;
    }
  }
  switch (goal) {
    case GoalType::SnailDelivery:
    case GoalType::TimeAttack:
      if (stats.num_snails_safe() >= stats.num_snails_to_save()) return MissionStateType::Completed;
      if (stats.num_snails_to_release() + stats.num_snails_safe() + stats.num_snails_active() < stats.num_snails_to_save()) {
        reason = MissionFailedReasonType::NotEnoughSnails;
        return MissionStateType::Failed;
      }
      if (goal == GoalType::TimeAttack && stats.timer.total_seconds() == 0) {
        reason = MissionFailedReasonType::TimeExpired;
        return MissionStateType::Failed;
      }
      break;
    case GoalType::SnailKiller:
      if (stats.num_snails_dead() >= level_stage.snails_to_release) return MissionStateType::Completed;
      break;
    case GoalType::SnailKing:
      if (stats.snail_king_delivered) return MissionStateType::Completed;
      if (stats.snail_king_dead) {
        reason = MissionFailedReasonType::KingIsDead;
        return MissionStateType::Failed;
      }
      break;
  }
  return MissionStateType::Running;
}

void Stage::process_objects_to_remove() {
  for (StageObject* obj : objects_remove) {
    if (Snail* s = obj->as_snail()) {
      remove_snail(s);
    } else {
      for (u32 i = 0; i < objects.size(); ++i)
        if (objects[i].get() == obj) {
          graveyard_.push(objects[i]);
          objects.remove_at(i);
          break;
        }
    }
    board_->remove_object_from_quadtree(obj);
    remove_object_links(obj);
  }
  objects_remove.clear();
}

void Stage::process_collision_detection() {
  for (const Ref<Snail>& s : snails) s->do_quadtree_collisions(QUADTREE_STAGEOBJ_LIST_IDX);
}

void Stage::process_particles_to_remove() {
  for (u32 i = 0; i < particles.size();) {
    if (particles[i]->ended) {
      delete particles[i];
      particles.remove_at(i);
    } else {
      ++i;
    }
  }
}

void Stage::add_snail(Ref<Snail> snail) {
  board_->add_object_to_quadtree(snail.get(), QUADTREE_SNAIL_LIST_IDX);
  snails.push(move(snail));
}

void Stage::release_snail_king(Vector2 pos, WalkDirection dir) {
  Ref<StageObject> o = stage_data().object(Snail::KING_ID);
  if (Snail* s = o ? o->as_snail() : nullptr) release_snail(Ref<Snail>(s), pos, dir);
}

void Stage::release_snail(Vector2 pos, WalkDirection dir, StrView snail_id) {
  Ref<StageObject> o = stage_data().object(snail_id);
  if (Snail* s = o ? o->as_snail() : nullptr) release_snail(Ref<Snail>(s), pos, dir);
}

void Stage::release_snail(Ref<Snail> snail, Vector2 pos, WalkDirection dir) {
  snail->set_x(pos.x + (f32)(board_->tile_width() / 2));
  snail->set_y(pos.y + (f32)board_->tile_height());
  snail->set_direction(dir);
  snail->update_bounding_box();
  if (snail->allow_stage_statistics) {
    stats.set_num_snails_released(stats.num_snails_released() + 1);
    stats.set_num_snails_to_release(stats.num_snails_to_release() - 1);
    stats.set_num_snails_active(stats.num_snails_active() + 1);
  }
  Snail* s = snail.get();
  add_snail(move(snail));
  s->on_enter_stage();
}

void Stage::process_objects_to_add() {
  Array<Ref<StageObject>> add = objects_add;
  objects_add.clear();
  for (const Ref<StageObject>& o : add) {
    o->update_bounding_box();  // a bounding box for new objects
    add_object(o, true);
  }
}

void Stage::add_object_in_runtime(Ref<StageObject> obj) { objects_add.push(move(obj)); }

void Stage::add_object(Ref<StageObject> obj, bool launch_on_add_event) {
  StageObject* o = obj.get();
  objects.push(obj);
  if (o->can_collide()) board_->add_object_to_quadtree(o, QUADTREE_STAGEOBJ_LIST_IDX);
  if (o->as_liquid()) {
    has_water = true;
    foreground_water_draw_list.push(o);
    liquid_objects.push(o);
  } else if (o->as_tile_object()) {
    foreground_water_draw_list.insert(0, o);
  } else if (o->draw_in_foreground) {
    foreground_objects_draw_list.push(o);
  } else {
    background_objects_draw_list.push(o);
  }
  if (launch_on_add_event) o->on_added_to_stage();
}

void Stage::remove_object(StageObject* obj) {
  obj->stop_samples();
  obj->dynamic_flags = dynamic_flags::IsDisposed;
  objects_remove.push(obj);
  if (obj->as_liquid()) {
    remove_value(liquid_objects, obj);
    remove_value(foreground_water_draw_list, obj);
  } else if (obj->as_tile_object()) {
    remove_value(foreground_water_draw_list, obj);
  } else if (obj->draw_in_foreground) {
    remove_value(foreground_objects_draw_list, obj);
  } else {
    remove_value(background_objects_draw_list, obj);
  }
  if (Snail* s = obj->as_snail()) {
    if (s->allow_stage_statistics && !s->inactive_accounted) {
      stats.set_num_snails_active(stats.num_snails_active() - 1);
      s->inactive_accounted = true;
    }
  }
  obj->on_stage_removed();
}

void Stage::remove_snail(Snail* snail) {
  for (u32 i = 0; i < snails.size(); ++i)
    if (snails[i].get() == snail) {
      graveyard_.push(Ref<StageObject>(snails[i].get()));
      snails.remove_at(i);
      break;
    }
  if (snail->allow_stage_statistics && !snail->death_accounted) {
    stats.set_num_snails_disposed(stats.num_snails_disposed() + 1);
    snail->death_accounted = true;
  }
  if (snail->is_snail_king()) stats.snail_king_dead = true;
}

void Stage::remove_object_links(StageObject* obj) {
  for (const Ref<StageObject>& o : objects)
    if (o->with_links() && o->is_linked_to(obj)) o->remove_linked_object(obj);
}

void Stage::set_object_links() {
  for (const Ref<StageObject>& o : objects) {
    StrView ls = o->link_string;
    if (!ls.len) continue;
    u32 start = 0;
    for (u32 i = 0; i <= ls.len; ++i) {
      if (i < ls.len && ls[i] != ';') continue;
      StageObject* linked = object_by_id(ls.sub(start, i - start));
      if (linked) o->add_linked_object(linked);
      start = i + 1;
    }
  }
}

StageObject* Stage::object_by_id(StrView uid) const {
  for (const Ref<StageObject>& o : objects)
    if (o->unique_id == uid) return o.get();
  return nullptr;
}

void Stage::dispose_object(StageObject* obj) {
  remove_object(obj);
  obj->static_flags = static_flags::None;
  obj->dynamic_flags = dynamic_flags::IsDisposed | dynamic_flags::IsDead;
}

void Stage::send_explosion_notification(Explosion* e) {
  for (u32 i = 0; i < objects.size(); ++i) {
    StageObject* o = objects[i].get();
    if (!o->is_dead() && !o->is_disposed()) o->on_explosion(e);
  }
}

void Stage::toggle_time_warp() {
  if (in_time_warp) {
    in_time_warp = false;
    if (services().samples) services().samples->change_playing_pitch(0);
    if (time_multiplier) *time_multiplier = NORMAL_TIME_MULTIPLIER;
  } else {
    if (time_multiplier) *time_multiplier = TIME_WARP_MULTIPLIER;
    in_time_warp = true;
    if (services().samples) services().samples->change_playing_pitch(0.7f);
  }
  if (state == StageState::Startup) startup_ended();
  hud_->time_warp_changed();
}

void Stage::pause_game() {
  if (is_paused) return;
  is_paused = true;
  if (services().samples) services().samples->pause_all();
  if (services().music) services().music->pause_music();
  if (GameplayScreen* g = GameplayScreen::instance()) g->pop_up(screen_type_name(ScreenType::InGameOptions), false);
  if (gameplay_recorder.enabled) gameplay_recorder.pause();
}

void Stage::snails_stage_stats_changed() { hud_->snails_stage_stats_changed(); }

i32 Stage::unused_tools_count() const { return hud_->tools_menu.total_tools(); }

void Stage::resume_game() {
  is_paused = false;
  if (services().samples) {
    services().samples->resume_all();
    services().samples->use_audible_bounding_square = true;
  }
  if (services().music) services().music->resume_music();
  if (services().cursor) services().cursor->set_visible(settings().cursor_shown());
  if (gameplay_recorder.enabled) gameplay_recorder.resume();
}

void Stage::quit_stage() {
  if (services().music) services().music->stop_music();
}

void Stage::end_mission() {
  if (services().samples) services().samples->stop_all();
  compute_stage_score();
  if (gameplay_recorder.enabled) {
    GameplayRecorder::Result& r = GameplayRecorder::last_result;
    r.ended = true;
    r.completed = mission_state_ == MissionStateType::Completed;
    r.medal_won = (i32)stats.medal_won;
    r.total_score = stats.total_score;
    r.time_taken = stats.time_taken;
    r.snails_safe = stats.num_snails_safe();
    r.snails_dead = stats.num_snails_dead();
    r.gold_coins = stats.num_gold_coins;
    r.silver_coins = stats.num_silver_coins;
    r.bronze_coins = stats.num_bronze_coins;
    r.snails_points = stats.snails_delivered_points_won;
    r.time_points = stats.time_points_won;
    r.coin_points = stats.coin_points_won;
    r.build_nr = build_nr;
  }
  if (gameplay_recorder.is_recording()) {
    gameplay_recorder.stop();
    if (!gameplay_recorder.save(GameplayRecorder::pending_recording.c_str(), "Recorded by the port"))
      BRAIN_LOG_ERROR("could not save the gameplay to %s", GameplayRecorder::pending_recording.c_str());
  }
  gameplay_recorder.enabled = false;
  if (SnailsGame* g = SnailsGame::instance()) g->profiles().save();
  state = StageState::Ended;
  GameplayScreen* g = GameplayScreen::instance();
  if (!g) return;  // the --stage development view
  if (mission_state_ == MissionStateType::Completed) {
    g->navigate_to(screen_type_name(ScreenType::StageCompleted));
  } else {
    g->navigator()->global_cache.set_int(global_cache_keys::MISSION_FAILED_REASON, (i64)mission_failed_reason_);
    g->navigate_to(screen_type_name(ScreenType::MissionFailed));
  }
}

void Stage::restart_mission() {
  if (services().samples) services().samples->stop_all();
  if (services().music) services().music->fade_music(0, 500);
  if (gameplay_recorder.enabled) gameplay_recorder.stop();
  GameplayScreen* g = GameplayScreen::instance();
  if (!g) return;
  ScreenGlobalCache& c = g->navigator()->global_cache;
  c.set_bool(global_cache_keys::SHOW_TIP_ON_LOADING, false);
  c.set_bool(global_cache_keys::STAGE_START_SHOW_STAGE_INFO, false);
  c.set_bool(global_cache_keys::STAGE_START_SHOW_XBOX_HELP, false);
  c.set_int(global_cache_keys::STAGE_START_SCREEN_CALLER, (i64)ScreenType::Gameplay);
  g->navigate_to(screen_type_name(ScreenType::StageStart), ScreenTransitions::leafs_closing, Ref<Transition>());
}

i32 Stage::coin_points() const {
  return stats.num_bronze_coins * BONUS_BRONZE_COINS + stats.num_silver_coins * BONUS_SILVER_COINS + stats.num_gold_coins * BONUS_GOLD_COINS;
}

i32 Stage::time_points() const {
  if (level_stage.goal == GoalType::TimeAttack) {
    TimeSpan ts = stats.timer;
    i64 secs = (i64)ts.hours() * 3600 + (i64)ts.minutes() * 60 + ts.seconds();
    if (ts.milliseconds() > 0) {
      if (ts.seconds() < 59) secs += 1;
      else secs = (i64)ts.hours() * 3600 + ((i64)ts.minutes() + 1) * 60;
    }
    return (i32)secs * BONUS_TIME_TAKEN;
  }
  return total_seconds_below_target_time() * BONUS_TIME_TAKEN;
}

i32 Stage::snails_delivered_points(i32& total) const {
  if (level_stage.goal == GoalType::SnailKiller) {
    total = stats.num_snails_dead();
    return stats.num_snails_dead() * BONUS_SNAILS_DELIVERED;
  }
  total = stats.num_snails_safe();
  return stats.num_snails_safe() * BONUS_SNAILS_DELIVERED;
}

i32 Stage::total_seconds_below_target_time() const {
  if (stats.timer.ticks < level_stage.target_time.ticks)
    return (i32)ceil(TimeSpan{level_stage.target_time.ticks - stats.timer.ticks}.total_seconds());
  return 0;
}

void Stage::compute_stage_score() {
  i32 total = 0;
  stats.time_points_won = time_points();
  stats.snails_delivered_points_won = snails_delivered_points(total);
  stats.coin_points_won = coin_points();
  stats.total_score = stats.snails_delivered_points_won + stats.time_points_won + stats.coin_points_won;
  stats.medal_won = MedalType::Bronze;
  f64 taken = floor(stats.time_taken.total_seconds());
  auto meets = [&](const MedalScoreCriteria& c, bool strict_time) {
    f64 need = floor(c.time_needed.total_seconds());
    return stats.total_score >= c.score() && total >= c.snails_needed && (strict_time ? taken < need : taken <= need) &&
           stats.num_bronze_coins >= c.bronze_coins_needed && stats.num_silver_coins >= c.silver_coins_needed &&
           stats.num_gold_coins >= c.gold_coins_needed;
  };
  if (meets(gold_medal_criteria, false)) stats.medal_won = MedalType::Gold;
  else if (meets(silver_medal_criteria, true)) stats.medal_won = MedalType::Silver;  // "<" for silver, as in the original
}

void Stage::game_lost_focus() {
  if (!settings().pause_game_when_focus_lost) return;
  cursor_->game_lost_focus();
  pause_game();
}

void Stage::init_from_record(const Record& r) {
  description = r.get_string("desc");
  id = r.get_string("id");
  build_nr = r.get_int("buildNr", 0);
  LevelStage ls;
  ls.snails_to_save = r.get_int("snailsToSave");
  ls.snails_to_release = r.get_int("snailsToRelease");
  ls.target_time = TimeSpan{r.get_time_ticks("targetTime")};
  ls.gold_medal_time = TimeSpan{r.get_time_ticks("goldMedalTime")};
  ls.gold_medal_score = r.get_int("goldMedalScore");
  ls.goal = (GoalType)r.get_int("goal");
  ls.available_in_demo = r.get_bool("availableInDemo");
  ls.theme_id = (ThemeType)r.get_int("theme");
  ls.stage_id = r.get_string("id");
  ls.stage_key = r.get_string("key");
  ls.is_custom_stage = false;  // GetLevelStageFromDataFileRecord, then reset as in the original
  level_stage = ls;
  light_manager.reset();
  light_manager.light_enabled = r.get_bool("lightEnabled", false);
  light_manager.light_color = r.get_color("lightColor", Color::black());
  with_shadows = r.get_bool("withShadows", false);
  startup_topics_string = r.get_string("startupTutorialTopics");
  startup_center = Vector2((f32)r.get_int("startupCenterX", 0), (f32)r.get_int("startupCenterY", 0));
  background_layers_offset = Vector2((f32)r.get_int("backLayersOffsetX", 0), (f32)r.get_int("backLayersOffsetY", 0));
  Array<const Record*> list;
  r.select("Tools\\Tool", list);
  for (const Record* tr : list) {
    const ToolObject* tmpl = stage_data().tool(tr->get_string("id"));
    ToolObject* tool = tmpl ? tmpl->clone() : nullptr;
    if (!tool) {
      BRAIN_LOG_WARN("tool %s is not available yet", tr->get_string("id").c_str());
      continue;
    }
    tool->init_from_record(*tr);
    hud_->tools_menu.add_tool(tool);
  }
  delete board_;
  board_ = new Board();
  if (const Record* b = r.select_record("Board")) board_->init_from_record(*b);
  with_liquids = false;
  r.select("Objects\\Object", list);
  for (const Record* orec : list) {
    Ref<StageObject> obj = stage_data().object_no_initialize(orec->get_string("id"));
    if (!obj) continue;
    obj->init_from_record(*orec);
    obj->previous_position = obj->position();
    obj->load_content();
    obj->initialize();
    obj->stage_initialize();
    if (!obj->sprite()) {  // the original threw on a missing sprite
      BRAIN_LOG_ERROR("stage object %s (%s) has no sprite; skipped", obj->unique_id.c_str(), obj->id.c_str());
      continue;
    }
    obj->update_bounding_box();
    obj->update_crate_collision_bounding_box();
    if (obj->as_liquid()) with_liquids = true;
    add_object(obj, false);
  }
  board_->compute_paths();
  for (u32 i = 0; i < objects.size(); ++i) objects[i]->after_board_initialize();
  layers.clear();
  r.select("Layers\\Layer", list);
  for (const Record* lr : list) {
    Ref<SnailsBackgroundLayer> l = stage_data().layer(lr->get_string("id"));
    if (!l) continue;
    l->init_from_record(*lr);
    layers.push(l);
  }
  set_object_links();
  gold_medal_criteria.init_from_record(r.select_record("goldMedalCriteria"));
  silver_medal_criteria.init_from_record(r.select_record("silverMedalCriteria"));
  bronze_medal_criteria.init_from_record(r.select_record("bronzeMedalCriteria"));
  // Unlock the tutorial topics of this stage's signs.
  bool topics_marked = false;
  if (PlayerProfile* p = profile())
    for (const Ref<StageObject>& o : objects)
      if (o->type() == StageObjectType::TutorialSign)
        for (i32 topic : static_cast<TutorialSign*>(o.get())->tutorial_topics)
          if (!p->is_tutorial_topic_read(topic)) {
            p->mark_tutorial_topic_as_read(topic);
            topics_marked = true;
          }
  if (topics_marked)
    if (SnailsGame* g = SnailsGame::instance()) g->profiles().save();
}

}  // namespace snails
