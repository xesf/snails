#include "stage_objects/switches.h"

#include <math.h>
#include <stdlib.h>
#include <strings.h>

#include "consts.h"
#include "game_services.h"
#include "resources/resource_manager.h"
#include "stage_objects/basic_objects.h"
#include "stage_objects/explosion.h"
#include "stage_objects/snail.h"
#include "stages/stage.h"

namespace snails {

static ResourceManager& rm() { return *services().resources; }
static constexpr f32 DEG = 3.14159265358979f / 180.0f;
static Ref<SpriteAnimation> anim(const char* res) { return make_ref<SpriteAnimation>(rm().sprite(res, CACHE_TEMPORARY)); }

// --- Switch ------------------------------------------------------------------------------------------

void Switch::copy(const StageObject& other) {
  switch_on_action = static_cast<const Switch&>(other).switch_on_action;
  StageObject::copy(other);
}

void Switch::switch_on() {
  for (StageObject* o : linked_objects) {
    Switchable* s = o->as_switchable();
    if (!s || !o->is_visible() || o->is_dead() || o->is_disposed()) continue;
    switch (switch_on_action) {
      case SwitchOnActionType::SwitchOn: s->switch_on(); break;
      case SwitchOnActionType::SwitchOff: s->switch_off(); break;
      case SwitchOnActionType::Invert:
        if (s->is_on()) s->switch_off();
        else s->switch_on();
        break;
    }
  }
  state = SwitchState::On;
}

void Switch::switch_off() {
  for (StageObject* o : linked_objects) {
    Switchable* s = o->as_switchable();
    if (s && o->is_visible() && !o->is_dead() && !o->is_disposed()) s->switch_off();
  }
  state = SwitchState::Off;
}

void Switch::update_bounding_box() {
  StageObject::update_bounding_box();
  snail_collision_bb_ = aa_bounding_box;
}

void Switch::on_collide(QuadtreeContainable& obj, i32) {
  if (Snail* s = static_cast<StageObject*>(&obj)->as_snail()) on_snail_collided(s);
}

void Switch::init_from_record(const Record& r) {
  StageObject::init_from_record(r);
  String a = r.get_string("switchOnAction");
  if (strcasecmp(a.c_str(), "SwitchOn") == 0) switch_on_action = SwitchOnActionType::SwitchOn;
  else if (strcasecmp(a.c_str(), "SwitchOff") == 0) switch_on_action = SwitchOnActionType::SwitchOff;
  else if (strcasecmp(a.c_str(), "Invert") == 0) switch_on_action = SwitchOnActionType::Invert;
}

// --- SnailTriggerSwitch ------------------------------------------------------------------------------

static constexpr f32 HANDLE_ANGLE = 45, HANDLE_SPEED = 30;

void SnailTriggerSwitch::load_content() {
  Switch::load_content();
  handle_sprite_ = rm().sprite("spriteset/simple-switch/Handle", CACHE_TEMPORARY);
  light_sprite_ = rm().sprite("spriteset/simple-switch/Lights", CACHE_TEMPORARY);
  lever_moving_sound_ = rm().sample(audio_tags::SWITCH_LEVER_MOVING, CACHE_TEMPORARY, this);
  lever_activating_sound_ = rm().sample(audio_tags::SWITCH_LEVER_ACTIVATING, CACHE_TEMPORARY, this);
}

void SnailTriggerSwitch::initialize() {
  Switch::initialize();
  crate_collision_bb_ = current_frame_rect_transformed();
  handle_position_ = transform_sprite_frame_bb(1).to_bounding_square().upper_left;
  light_position_ = transform_sprite_frame_bb(2).to_bounding_square().upper_left;
  handle_rotation_ = is_off() ? -HANDLE_ANGLE : HANDLE_ANGLE;
  handle_direction_ = is_off() ? 1 : -1;
}

i32 SnailTriggerSwitch::activation_direction() const {
  if (is_horizontally_flipped()) return is_on() ? 1 : -1;  // Clockwise : CounterClockwise
  return is_off() ? 1 : -1;
}

bool SnailTriggerSwitch::collides_with_snail(Snail* s) const { return s->check_collision_with_head(snail_collision_bb_); }

void SnailTriggerSwitch::update(const BrainGameTime& t) {
  Switch::update(t);
  do_quadtree_collisions(Stage::QUADTREE_SNAIL_LIST_IDX);
  if (lever_ != LeverState::Idle) {
    handle_rotation_ += (f32)t.elapsed_game().total_ms() / 100 * handle_direction_ * HANDLE_SPEED;
    if (fabsf(handle_rotation_) > HANDLE_ANGLE) {
      handle_rotation_ = HANDLE_ANGLE * handle_direction_;
      handle_direction_ *= -1;
      if (lever_ == LeverState::SwitchingOff) switch_off();
      else switch_on();
      if (lever_activating_sound_) lever_activating_sound_->play();
      lever_ = LeverState::Idle;
    }
  }
  for (u32 i = 0; i < snails_inside_.size(); ++i)
    if (!collides_with_snail(snails_inside_[i])) snails_inside_.remove_at(i--);
}

void SnailTriggerSwitch::draw(bool shadow) {
  f32 angle = is_horizontally_flipped() ? -handle_rotation_ : handle_rotation_;
  Vector2 off;
  Color color = blend_color();
  if (shadow) {
    off = generic_consts::SHADOW_DEPTH;
    color = shadow_color();
  }
  SpriteBatch& sb = Stage::current()->sprite_batch();
  if (handle_sprite_) handle_sprite_->draw(sb, handle_position_ + off, 0, angle + rotation(), sprite_effect, color, 1);
  Switch::draw(shadow);
  if (light_sprite_) light_sprite_->draw(sb, light_position_, (i32)state);
}

void SnailTriggerSwitch::on_snail_collided(Snail* snail) {
  bool inside = false;
  for (Snail* s : snails_inside_)
    if (s == snail) inside = true;
  if (lever_ == LeverState::Idle && snail->can_activate_switch() && (i32)snail->direction == activation_direction() &&
      collides_with_snail(snail) && !inside) {
    if (lever_moving_sound_) lever_moving_sound_->play();
    lever_ = is_off() ? LeverState::SwitchingOn : LeverState::SwitchingOff;
  }
  if (lever_ != LeverState::Idle && !inside) snails_inside_.push(snail);
}

void SnailTriggerSwitch::init_from_record(const Record& r) {
  Switch::init_from_record(r);
  state = strcasecmp(r.get_string("state", "On").c_str(), "Off") == 0 ? SwitchState::Off : SwitchState::On;
}

// --- SnailSacrificeSwitch ----------------------------------------------------------------------------

static constexpr i32 SOOP_HEIGHT_PER_SNAIL = 7;

void SnailSacrificeSwitch::copy(const StageObject& other) {
  Switch::copy(other);
  snails_to_sacrifice = static_cast<const SnailSacrificeSwitch&>(other).snails_to_sacrifice;
}

void SnailSacrificeSwitch::load_content() {
  Switch::load_content();
  const Sprite* s = sprite();
  if (!s || s->bounding_boxes.size() < 20) return;
  auto bb = [&](i32 i) { return s->bounding_boxes[(u32)i].upper_left; };
  suck_sound_ = rm().sample(audio_tags::SNAILS_SWITCH_SUCK, CACHE_TEMPORARY, this);
  processing_sound_ = rm().sample(audio_tags::SNAILS_SWITCH_PROCESSING, CACHE_TEMPORARY, this);
  throw_sound_ = rm().sample(audio_tags::SNAIL_THROW, CACHE_TEMPORARY, this);
  soup_sound_ = rm().sample(audio_tags::SNAILS_SWITCH_SOUP, CACHE_TEMPORARY, this);
  animations_ = SpriteAnimationQueue(false, false);
  snail_item_ = animations_.add_item(anim("spriteset/snails-switch/Snail"), bb(15), false, false);
  animations_.add_item(anim("spriteset/snails-switch/SnailSucking"), bb(8), true, true, suck_sound_.get());
  animations_.add_item(anim("spriteset/snails-switch/SuckTube1"), bb(3), true, true);
  animations_.add_item(anim("spriteset/snails-switch/SuckTube2"), bb(4), true, true);
  animations_.add_item(anim("spriteset/snails-switch/SuckTube3"), bb(5), true, true);
  animations_.add_item(anim("spriteset/snails-switch/SuckTube4"), bb(6), true, true);
  animations_.add_item(anim("spriteset/snails-switch/SuckTube5"), bb(7), true, true);
  animations_.add_item(anim("spriteset/snails-switch/Lights"), bb(9), true, true, processing_sound_.get(),
                       Delegate<void()>::bind<SnailSacrificeSwitch, &SnailSacrificeSwitch::buttons_animation_ended>(this));
  animations_.add_item(anim("spriteset/snails-switch/ShellDiscard"), bb(2), true, false, throw_sound_.get());
  animations_.add_item(anim("spriteset/snails-switch/Tube"), bb(1), true, false);
  animations_.add_item(anim("spriteset/snails-switch/Flow"), bb(10), false, false, soup_sound_.get());
  soop_item_ = animations_.add_item(anim("spriteset/snails-switch/SoopWaves"), Vector2(), false, true);
  animations_.reset();
  animations_.on_animation_ended.add(Event<>::Handler::bind<SnailSacrificeSwitch, &SnailSacrificeSwitch::animations_on_ended>(this));
  storage_position_ = bb(11);
  storage_sprite_ = rm().sprite("spriteset/snails-switch/Storage", CACHE_TEMPORARY);
  bs_soop_ = s->bounding_boxes[12];
  soop_sprite_ = rm().sprite("spriteset/snails-switch/Soop", CACHE_TEMPORARY);
  on_text_anim_ = anim("spriteset/snails-switch/On");
  red_light_sprite_ = rm().sprite("spriteset/snails-switch/RedLight", CACHE_TEMPORARY);
  red_light_position_ = bb(13);
  green_light_sprite_ = rm().sprite("spriteset/snails-switch/GreenLight", CACHE_TEMPORARY);
  green_light_position_ = bb(14);
  compute_soop_rect();
  font_ = rm().text_font("fonts/snails-switch", CACHE_TEMPORARY);
  switch_sound_ = rm().sample(audio_tags::SWITCH, CACHE_TEMPORARY, this);
  update_counter_string();
}

void SnailSacrificeSwitch::initialize() {
  Switch::initialize();
  if (!sprite() || sprite()->bounding_boxes.size() < 20) return;
  bs_collision_right_ = transform_sprite_frame_bb(17).to_bounding_square();
  bs_collision_left_ = transform_sprite_frame_bb(18).to_bounding_square();
  rc_counter_ = transform_sprite_frame_bb(19).to_bounding_square().to_rect();
  if (on_text_anim_) on_text_anim_->position = Vector2((f32)rc_counter_.left(), (f32)rc_counter_.top());
}

void SnailSacrificeSwitch::on_snail_collided(Snail* snail) {
  if (is_on() || animations_.active() || !snail->can_be_sucked_by_switch() || !snail_item_) return;
  if (snail->direction == WalkDirection::Clockwise) {
    if (!snail->check_collision_with_head(bs_collision_right_)) return;
    snail_item_->animation->sprite_effect = SPRITE_NONE;
  } else {
    if (!snail->check_collision_with_head(bs_collision_left_)) return;
    snail_item_->animation->sprite_effect = SPRITE_FLIP_H;
  }
  animations_.activate();
  snail->kill_by_sacrifice_switch();
  current_snail_ = snail;
  num_sacrifices_++;
  update_counter_string();
  if (num_sacrifices_ >= snails_to_sacrifice) {
    switch_on();
    if (switch_sound_) switch_sound_->play();
  }
}

void SnailSacrificeSwitch::buttons_animation_ended() {
  Ref<Prop> shell = Prop::create_shell(position() + sprite()->bounding_boxes[16].upper_left);
  shell->draw_in_foreground = true;
  Stage::current()->add_object_in_runtime(shell);
  shell->project_with_rotation(mathematics::randomize_vector(services().rand, 70, 110), 50.0f, 30.0f);
  if (current_snail_) current_snail_->dispose_from_stage();
}

void SnailSacrificeSwitch::update(const BrainGameTime& t) {
  Switch::update(t);
  animations_.update(t);
  if (is_on()) {
    if (on_text_anim_) on_text_anim_->update(t);
  } else {
    do_quadtree_collisions(Stage::QUADTREE_SNAIL_LIST_IDX);
  }
}

void SnailSacrificeSwitch::draw(bool shadow) {
  Switch::draw(shadow);
  Vector2 off;
  Color color = blend_color();
  Rectangle rc = rc_soop_;
  if (shadow) {
    off = generic_consts::SHADOW_DEPTH;
    color = shadow_color();
    rc.x += (i32)off.x;
    rc.y += (i32)off.y;
  }
  SpriteBatch& sb = Stage::current()->sprite_batch();
  animations_.draw(sb, position() + off, color);
  if (soop_sprite_) soop_sprite_->draw(sb, rc, 0, color);
  if (storage_sprite_) storage_sprite_->draw(sb, position() + storage_position_ + off, 0, 0, SPRITE_NONE, color);
  if (is_off()) {
    if (red_light_sprite_) red_light_sprite_->draw(sb, position() + red_light_position_);
  } else if (green_light_sprite_) {
    green_light_sprite_->draw(sb, position() + green_light_position_);
  }
  if (!is_on()) {
    if (font_) font_->draw(sb, counter_string_, rc_counter_, TextFont::HAlign::Center);
  } else if (on_text_anim_) {
    on_text_anim_->draw(sb);
  }
}

void SnailSacrificeSwitch::compute_soop_rect() {
  f32 h = (f32)(num_sacrifices_ * SOOP_HEIGHT_PER_SNAIL);
  rc_soop_ = Rectangle((i32)(x() + bs_soop_.left()), (i32)(y() + (bs_soop_.top() + bs_soop_.height() - h)), (i32)bs_soop_.width(), (i32)h);
  if (soop_item_) soop_item_->position = Vector2(bs_soop_.left(), rc_soop_.top() - y());
}

void SnailSacrificeSwitch::init_from_record(const Record& r) {
  Switch::init_from_record(r);
  snails_to_sacrifice = r.get_int("snailsToSacrifice", snails_to_sacrifice);
}

// --- Fire --------------------------------------------------------------------------------------------

void Fire::initialize() {
  StageObject::initialize();
  crate_collision_bb_ = current_frame_rect_transformed();
}

void Fire::on_collide(QuadtreeContainable& obj, i32) {
  StageObject* o = static_cast<StageObject*>(&obj);
  if (o->can_die_with_fire()) o->kill_by_fire();
}

void Fire::update(const BrainGameTime& t) {
  StageObject::update(t);
  do_quadtree_collisions(Stage::QUADTREE_SNAIL_LIST_IDX);
  do_quadtree_collisions(Stage::QUADTREE_STAGEOBJ_LIST_IDX);
}

// --- Spikes ------------------------------------------------------------------------------------------

void Spikes::copy(const StageObject& other) {
  const Spikes& s = static_cast<const Spikes&>(other);
  activation_time = s.activation_time;
  startup_delay = s.startup_delay;
  StageObject::copy(other);
}

void Spikes::load_content() {
  StageObject::load_content();
  idle_sprite_ = sprite();
  up_sprite_ = rm().sprite("spriteset/stage-objects", "SpikesUp", CACHE_TEMPORARY);
  down_sprite_ = rm().sprite("spriteset/stage-objects", "SpikesDown", CACHE_TEMPORARY);
  spike_sample_ = rm().sample(audio_tags::SPIKES, CACHE_TEMPORARY, this);
  hit_snail_sound_ = rm().sample(audio_tags::SPIKES_HIT_SNAIL, CACHE_TEMPORARY, this);
  closing_sound_ = rm().sample(audio_tags::SPIKES_CLOSING, CACHE_TEMPORARY, this);
}

void Spikes::initialize() {
  StageObject::initialize();
  crate_collision_bb_ = transform_bounding_box(sprite()->bounding_box()).to_bounding_square();
}

void Spikes::update(const BrainGameTime& t) {
  StageObject::update(t);
  f64 ms = t.elapsed_game().total_ms();
  switch (state_) {
    case SpikesState::StartingUp:
      if (is_on()) {
        elapsed_to_activate_ += ms;
        if (elapsed_to_activate_ > startup_delay) {
          state_ = SpikesState::Idle;
          elapsed_to_activate_ = activation_time + (elapsed_to_activate_ - startup_delay);
        }
      }
      break;
    case SpikesState::Idle:
      if (is_on()) {
        elapsed_to_activate_ += ms;
        if (elapsed_to_activate_ > activation_time) {
          elapsed_to_activate_ = 0;
          current_frame = 0;
          set_sprite(up_sprite_);
          state_ = SpikesState::Activated;
          do_quadtree_collisions(Stage::QUADTREE_SNAIL_LIST_IDX);
          elapsed_to_release_ = elapsed_to_activate_ - activation_time;  // keeps the excess, as in the original
        }
      }
      break;
    case SpikesState::Activated:
      if (is_on()) {
        state_ = SpikesState::WaitToRelease;
        if (spike_sample_ && !spike_sample_->is_playing()) spike_sample_->play();
        do_quadtree_collisions(Stage::QUADTREE_SNAIL_LIST_IDX);
      }
      break;
    case SpikesState::WaitToRelease:
      elapsed_to_release_ += ms;
      if (elapsed_to_release_ > RETREAT_TIME) {
        current_frame = 0;
        set_sprite(down_sprite_);
        state_ = SpikesState::Releasing;
        elapsed_to_activate_ = elapsed_to_release_ - RETREAT_TIME;
        if (closing_sound_) closing_sound_->play();
      }
      break;
    case SpikesState::Releasing:
      if (empaled_snail_) place_snail_on_spikes();
      break;
    default: break;
  }
}

void Spikes::on_last_frame() {
  StageObject::on_last_frame();
  if (state_ != SpikesState::Releasing) return;
  current_frame = 0;
  set_sprite(idle_sprite_);
  state_ = SpikesState::Idle;
  if (empaled_snail_) {
    empaled_snail_->unempale_from_spikes();
    empaled_snail_ = nullptr;
  }
}

void Spikes::on_collide(QuadtreeContainable& obj, i32) {
  if (empaled_snail_) return;
  Snail* snail = static_cast<StageObject*>(&obj)->as_snail();
  if (!snail) return;
  snail->kill_by_spikes(rotation());
  empaled_snail_ = snail;
  place_snail_on_spikes();
  if (hit_snail_sound_) hit_snail_sound_->play();
}

void Spikes::place_snail_on_spikes() {
  BoundingSquare bs = transform_current_frame_bb().to_bounding_square();
  const BoundingSquare& sb = empaled_snail_->sprite()->bounding_box();
  switch ((i32)rotation()) {
    case 0: empaled_snail_->set_position(Vector2(bs.left() - sb.left(), bs.top() - sb.top() - sb.height())); break;
    case 90: empaled_snail_->set_position(Vector2(bs.left() + bs.width() + sb.top() + sb.height(), bs.top() - sb.left())); break;
    case 180: empaled_snail_->set_position(Vector2(bs.left() - sb.left(), bs.top() + sb.top() + sb.height() + bs.height())); break;
    case 270: empaled_snail_->set_position(Vector2(bs.left() - sb.top() - sb.height(), bs.top() - sb.left())); break;
    default: break;
  }
}

void Spikes::init_from_record(const Record& r) {
  StageObject::init_from_record(r);
  activation_time = r.get_int("activationTime", ACTIVATION_TIME);
  startup_delay = r.get_int("startupDelay", STARTUP_DELAY);
  turned_on = r.get_bool("on", true);
}

// --- PopUpBox ----------------------------------------------------------------------------------------

void PopUpBox::initialize() {
  StageObject::initialize();
  effects_blender.add(make_ref<ScaleEffect>(Vector2(1, 1), 0.5f, Vector2(0.9f, 0.9f), true));
  sprite_animation_active = false;
  scale_direction_ = 1;
  scale_ = 1;
  current_frame = (i32)box_type_;
}

void PopUpBox::update(const BrainGameTime& t) {
  StageObject::update(t);
  scale_ += (f32)t.elapsed_game().total_ms() / 1000 * scale_direction_;
  if (scale_ < 0.5f) {
    scale_direction_ = 1;
    scale_ = 0.5f;
  } else if (scale_ > 1) {
    scale_direction_ = -1;
    scale_ = 1;
  }
  scale = Vector2(scale_, scale_);
}

void PopUpBox::switch_on() {
  Box* box = Box::create_and_deploy(box_type_, position());
  if (box)
    for (StageObject* linked : linked_objects)
      if (linked->as_switchable()) box->add_switchable_object(linked);
  dispose_from_stage();
}

void PopUpBox::init_from_record(const Record& r) {
  StageObject::init_from_record(r);
  box_type_ = (Box::BoxType)r.get_int("boxType", (i32)Box::BoxType::WoodBox);
}

// --- FadeInOutBox ------------------------------------------------------------------------------------

static constexpr f32 FADING_SPEED = 3;

void FadeInOutBox::load_content() {
  Box::load_content();
  fade_in_sound_ = rm().sample(audio_tags::FADE_BOX_IN, CACHE_TEMPORARY, this);
  fade_out_sound_ = rm().sample(audio_tags::FADE_BOX_OUT, CACHE_TEMPORARY, this);
}

void FadeInOutBox::initialize() {
  Box::initialize();
  current_frame = services().rand.next((i32)sprite()->frame_count());
}

void FadeInOutBox::stage_initialize() {
  Box::stage_initialize();
  if (state == FadeState::FadedIn) {
    alpha_ = 1;
    box_deployed(Stage::loading_context == Stage::StageLoadingContext::Gameplay, false, false);
  } else {
    alpha_ = 0;
  }
}

void FadeInOutBox::update(const BrainGameTime& t) {
  Box::update(t);
  f32 d = FADING_SPEED * (f32)t.elapsed_game().total_ms() / 1000.0f;
  if (state == FadeState::FadingOut) {
    alpha_ -= d;
    set_blend_color(Color::from_vector4(Vector4(alpha_, alpha_, alpha_, alpha_)));
    if (alpha_ < 0) {
      alpha_ = 0;
      state = FadeState::FadedOut;
      Stage::current()->board().remove_tile_at(board_x(), board_y());
    }
  } else if (state == FadeState::FadingIn) {
    alpha_ += d;
    set_blend_color(Color::from_vector4(Vector4(alpha_, alpha_, alpha_, alpha_)));
    if (alpha_ > 1) {
      alpha_ = 1;
      state = FadeState::FadedIn;
    }
  }
}

void FadeInOutBox::draw(bool shadow) {
  if (state != FadeState::FadedOut) Box::draw(shadow);
}

void FadeInOutBox::switch_changed() {
  switch (state) {
    case FadeState::FadedOut:
      if (Stage::current()->board().tile_at(board_y(), board_x())) return;  // a tile is already there
      if (fade_in_sound_) fade_in_sound_->play();
      state = FadeState::FadingIn;
      box_deployed(true, true, true);
      break;
    case FadeState::FadedIn:
      state = FadeState::FadingOut;
      if (fade_out_sound_) fade_out_sound_->play();
      break;
    default: break;
  }
}

void FadeInOutBox::init_from_record(const Record& r) {
  Box::init_from_record(r);
  String s = r.get_string("state", "FadedIn");
  if (strcasecmp(s.c_str(), "FadedOut") == 0) state = FadeState::FadedOut;
  else if (strcasecmp(s.c_str(), "FadingIn") == 0) state = FadeState::FadingIn;
  else if (strcasecmp(s.c_str(), "FadingOut") == 0) state = FadeState::FadingOut;
  else state = FadeState::FadedIn;
}

// --- InformationSign ---------------------------------------------------------------------------------

Array<InformationSign::SignItem> InformationSign::items_;
static constexpr f32 SIGN_MAX_ANGLE = 75, SIGN_AMPLITUDE = 0.1f, SIGN_SPEED = 0.3f;

void InformationSign::copy(const StageObject& other) {
  StageObject::copy(other);
  sign_id = static_cast<const InformationSign&>(other).sign_id;
}

void InformationSign::load_content() {
  StageObject::load_content();
  for (const SignItem& i : items_)
    if (i.id == sign_id.view()) sign_sprite_ = rm().sprite(i.resource, i.sprite, CACHE_TEMPORARY);
  pool_sprite_ = rm().sprite("spriteset/signs/Pool", CACHE_TEMPORARY);
}

void InformationSign::initialize() {
  StageObject::initialize();
  pool_position_ = transform_sprite_frame_bb(0).to_bounding_square().center();
  angle_ = -SIGN_MAX_ANGLE + services().rand.next((i32)SIGN_MAX_ANGLE * 2);
  direction_ = 1;
}

void InformationSign::update(const BrainGameTime& t) {
  StageObject::update(t);
  f32 speed = cosf(angle_ * DEG) * direction_ * SIGN_SPEED;
  angle_ += speed * (f32)t.elapsed_game().total_ms();
  if (fabsf(angle_) >= SIGN_MAX_ANGLE) {
    angle_ = SIGN_MAX_ANGLE * direction_;
    direction_ *= -1;
  }
  pool_rotation_ = angle_ * SIGN_AMPLITUDE;
}

void InformationSign::draw(bool shadow) {
  SpriteBatch& sb = Stage::current()->sprite_batch();
  Vector2 p = shadow ? pool_position_ + generic_consts::SHADOW_DEPTH : pool_position_;
  Color c = shadow ? shadow_color() : Color::white();
  if (pool_sprite_) pool_sprite_->draw(sb, p, 0, pool_rotation_, SPRITE_NONE, c, 1);
  if (sign_sprite_) sign_sprite_->draw(sb, p, 0, pool_rotation_, SPRITE_NONE, c, 1);
  StageObject::draw(shadow);
}

void InformationSign::init_from_record(const Record& r) {
  StageObject::init_from_record(r);
  sign_id = r.get_string("signId");
  Array<const Record*> recs;
  r.select("Signs\\Sign", recs);
  if (recs.empty()) return;
  items_.clear();
  for (const Record* sr : recs) items_.push(SignItem{sr->get_string("id"), sr->get_string("res"), sr->get_string("sprite")});
}

// --- C4 ----------------------------------------------------------------------------------------------

void C4::load_content() {
  MovingObject::load_content();
  light_sprite_ = rm().sprite("spriteset/stage-objects", "C4Light", CACHE_TEMPORARY);
  beep_sound_ = rm().sample(audio_tags::C4_BEEP, CACHE_TEMPORARY, this);
}

void C4::initialize() {
  MovingObject::initialize();
  if (sprite() && sprite()->bounding_boxes.size() > 1) light_position_ = sprite()->bounding_boxes[1].center();
  light_effect_ = make_ref<BlinkEffect>(250, 2000, beep_sound_, 0, 0);
}

void C4::update(const BrainGameTime& t) {
  MovingObject::update(t);
  if (is_dead() || is_disposed()) return;
  if (!Stage::current()->board().tile_at(board_y(), board_x())) {  // the tile under it is gone: it falls
    dynamic_flags = dynamic_flags::IsVisible;
    static_flags = static_flags::CanFall | static_flags::CanDieWithAnyTypeOfExplosion | static_flags::CanDieWithExplosions;
    dettach_from_path();
  }
  light_effect_->update(t);
}

void C4::draw(bool shadow) {
  MovingObject::draw(shadow);
  if (light_effect_->visible() && light_sprite_) light_sprite_->draw(Stage::current()->sprite_batch(), position() + light_position_, 1);
}

void C4::explode_c4() {
  StageObject::explode((i32)Explosion::ExplosionSize::Small, (i32)Explosion::ExplosionSize::Medium,
                       (i32)Explosion::ExplosionRadiusType::Circle, Explosion::All, position(), true, nullptr, nullptr, true, false);
}

}  // namespace snails
