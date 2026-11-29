#include "stage_objects/salt_trampoline_pickable.h"

#include <math.h>
#include <strings.h>

#include "configuration/game_settings.h"
#include "consts.h"
#include "player/player_profile.h"
#include "resources/resource_manager.h"
#include "snails_game.h"
#include "stage_objects/snail.h"
#include "stages/gameplay_input.h"
#include "stages/stage.h"
#include "stages/stage_cursor.h"
#include "tool_objects/tool_object.h"

namespace snails {

static ResourceManager& rm() { return *services().resources; }
static constexpr f32 DEG = 3.14159265358979f / 180.0f;

// --- Salt --------------------------------------------------------------------------------------------

void Salt::load_content() {
  MovingObject::load_content();
  dissolving_sprite_ = rm().sprite("spriteset/stage-objects", "SaltDissolving", CACHE_TEMPORARY);
}

void Salt::initialize() {
  MovingObject::initialize();
  dissolving_ = false;
}

void Salt::after_board_initialize() {
  MovingObject::after_board_initialize();
  BoardPathNode* node = Stage::current()->board().path_collides_with_object(this);
  if (!node) return;
  SaltPosition p = SaltPosition::None;
  switch (node->value->wall_type()) {
    case PathSegment::SegmentType::Ceiling: p = SaltPosition::Ceiling; break;
    case PathSegment::SegmentType::Floor: p = SaltPosition::Floor; break;
    case PathSegment::SegmentType::LeftWall: p = SaltPosition::Left; break;
    case PathSegment::SegmentType::RightWall: p = SaltPosition::Right; break;
    default: break;
  }
  place_on_path(x(), y(), p, node);
}

void Salt::on_last_frame() {
  MovingObject::on_last_frame();
  if (dissolving_) dispose_from_stage();
}

void Salt::on_collide(QuadtreeContainable& obj, i32) {
  Snail* snail = static_cast<StageObject*>(&obj)->as_snail();
  if (!snail || !snail->can_be_affected_by_salt()) return;  // not on a path yet
  if (snail->check_collision_with_head(aa_bounding_box)) snail->collided_with_salt(aa_bounding_box);
}

void Salt::update(const BrainGameTime& t) {
  MovingObject::update(t);
  if (dissolving_) return;
  do_quadtree_collisions(Stage::QUADTREE_SNAIL_LIST_IDX);
  if (!is_attached_to_path() && can_collide()) static_flags &= ~static_flags::CanCollide;
}

void Salt::on_enter_liquid(StageObject* liquid) {
  MovingObject::on_enter_liquid(liquid);
  set_sprite(dissolving_sprite_);
  dissolving_ = true;
  move_to_background();
}

void Salt::place_on_path(f32 px, f32 py, SaltPosition pos, BoardPathNode* node) {
  tile_position = pos;
  attach_to_path(node);
  set_rotation(node->value->rotation());
  set_position(Vector2(px, py));
  adjust_object_to_path(0.0f);
  update_bounding_box();
  place_object_inside_path();
  if (settings().use_touch && path_node_->next && path_node_->next->value->wall_type() != path_node_->value->wall_type() &&
      path_node_->previous && path_node_->previous->value->wall_type() != path_node_->value->wall_type()) {
    if ((path_node_->value->center() - position()).length() < 10) {
      set_position(path_node_->value->center());
      adjust_object_to_path(0.0f);
      update_bounding_box();
      place_object_inside_path();
    }
  }
}

// --- Trampoline --------------------------------------------------------------------------------------

Trampoline::Trampoline() : MovingObject(StageObjectType::Trampoline) {
  draw_in_foreground = true;
  sprite_playback_mode = PlaybackMode::PlayOnce;
}

void Trampoline::copy(const StageObject& other) {
  MovingObject::copy(other);
  const Trampoline& o = static_cast<const Trampoline&>(other);
  angle_ = o.angle_;
  jump_speed_ = o.jump_speed_;
  jump_speed_percent_ = o.jump_speed_percent_;
  base_sprite_ = o.base_sprite_;
  power_sprite_ = o.power_sprite_;
  dots_sprite_ = o.dots_sprite_;
  shoot_sprite_ = o.shoot_sprite_;
  hot_spot_sprite_ = o.hot_spot_sprite_;
  traj_dots_sprite_ = o.traj_dots_sprite_;
  bs_controller_ = o.bs_controller_;
}

void Trampoline::load_content() {
  MovingObject::load_content();
  power_sprite_ = rm().sprite(resource_id, "Power", CACHE_TEMPORARY);
  base_sprite_ = rm().sprite(resource_id, "Base", CACHE_TEMPORARY);
  shoot_sprite_ = rm().sprite(resource_id, "TriggerShoot", CACHE_TEMPORARY);
  hot_spot_sprite_ = rm().sprite(resource_id, "HotSpot", CACHE_TEMPORARY);
  dots_sprite_ = rm().sprite(resource_id, "Dots", CACHE_TEMPORARY);
  traj_dots_sprite_ = rm().sprite(resource_id, "TrajectoryDot", CACHE_TEMPORARY);
  idle_sprite_ = sprite();
  jump_sample_ = rm().sample(audio_tags::TRAMPOLINE_JUMP, CACHE_TEMPORARY, this);
  throw_sample_ = rm().sample(audio_tags::SNAIL_THROW, CACHE_TEMPORARY, this);
}

void Trampoline::initialize() {
  MovingObject::initialize();
  hot_spot_offset_len_ = 0;
  if (power_sprite_ && !power_sprite_->bounding_circles.empty())
    bs_controller_ = power_sprite_->bounding_circles[settings().use_touch && power_sprite_->bounding_circles.size() > 1 ? 1 : 0];
  power_base_vector_ = bs_controller_.center;
  power_base_len_ = power_base_vector_.length();
  power_base_vector_.y *= -1;
  compute_jump_speed();
  update_controller_bb();
  hot_spot_rotation_ = 0;
  jump_speed_percent_ = 50;
}

void Trampoline::update_bounding_box() {
  MovingObject::update_bounding_box();
  update_controller_bb();
}

void Trampoline::update_controller_bb() {
  if (power_base_len_ == 0) return;
  f32 len = jump_speed_percent_ * power_base_len_ / 100.0f;
  Vector2 v = power_base_vector_.normalized() * (len + hot_spot_offset_len_);
  v = Matrix::rotation_z(angle_ * DEG).transform(v);
  bs_controller_transf_ = BoundingCircle(position() - v, bs_controller_.radius);
  dots_position_ = position() - v.normalized() * len;
}

void Trampoline::compute_jump_speed() {
  jump_speed_ = jump_speed_percent_ * MAX_SPEED / 100;
  power_sprite_scale_ = jump_speed_percent_ / 100.0f;
}

bool Trampoline::cursor_inside() const {
  Stage& st = *Stage::current();
  if (st.cursor().screen_position() == Vector2()) return false;
  return bs_controller_transf_.contains(st.cursor().position());
}

CursorType Trampoline::query_cursor() { return CursorType::Select; }

void Trampoline::update(const BrainGameTime& t) {
  MovingObject::update(t);
  Stage& st = *Stage::current();
  if (!shooting_) do_quadtree_collisions(Stage::QUADTREE_SNAIL_LIST_IDX);
  if (st.input() && cursor_inside() && !st.cursor().is_interacting_with_object()) st.cursor().set_interacting_object(this);
  f32 ms = (f32)t.elapsed_game().total_ms();
  hot_spot_rotation_ += 0.03f * ms;
  traj_frame_elapsed_ += ms;
  if (traj_frame_elapsed_ > 25) {
    traj_frame_elapsed_ = 0;
    if (++traj_frame_idx_ >= last_dot_) traj_frame_idx_ = 0;
  }
  if (query_interacting() || dots_fade_ == DotsFade::StartFading) {
    compute_trajectory_dots();
  } else {
    if (dots_fade_ == DotsFade::Computing) dots_fade_ = DotsFade::StartFading;
    if (dots_fade_ == DotsFade::StartFading) {  // (unreachable: StartFading recomputes above, as in the original)
      traj_fade_elapsed_ += ms;
      if (traj_fade_elapsed_ > TRAJECTORY_DOTS_START_FADE_TIME) {
        traj_fade_elapsed_ = 0;
        dots_fade_ = DotsFade::Fading;
      }
    }
  }
  if (dots_fade_ == DotsFade::Fading) {
    Vector4 c = traj_dot_color_.to_vector4();
    c.w -= 0.025f;
    c.x -= 0.025f;
    c.y -= 0.025f;
    c.z -= 0.025f;
    if (c.w < 0) {
      c.w = 0;
      dots_fade_ = DotsFade::Idle;
    }
    traj_dot_color_ = Color::from_vector4(c);
  }
}

void Trampoline::on_last_frame() {
  if (!shooting_) return;
  shooting_ = false;
  set_sprite(idle_sprite_);
  current_frame = 0;
}

void Trampoline::on_collide(QuadtreeContainable& obj, i32) {
  if (shooting_) return;
  Snail* snail = static_cast<StageObject*>(&obj)->as_snail();
  if (!snail || !snail->can_jump_trampoline()) return;
  BoundingSquare bb = transform_sprite_frame_bb(1).to_bounding_square();
  if (!snail->check_collision_with_trampolim(bb)) return;
  if (jump_sample_) jump_sample_->play();
  if (throw_sample_) throw_sample_->play();
  snail->jump_on_trampoline(angle_, jump_speed_);
  shooting_ = true;
  set_sprite(shoot_sprite_);
  current_frame = 0;
}

void Trampoline::draw(bool shadow) {
  SpriteBatch& sb = Stage::current()->sprite_batch();
  Vector2 off;
  Color color = Color::white();
  if (shadow) {
    off = generic_consts::SHADOW_DEPTH;
    color = shadow_color();
  }
  if (power_sprite_) power_sprite_->draw_scaled(sb, position() + off, 0, angle_, 1.0f, power_sprite_scale_, color);
  if (base_sprite_) base_sprite_->draw(sb, position() + off, 0, 0, SPRITE_NONE, color, 1);
  MovingObject::draw(shadow);
  if (hot_spot_sprite_) hot_spot_sprite_->draw(sb, bs_controller_transf_.center, 0, hot_spot_rotation_);
  if (hot_spot_offset_len_ != 0 && dots_sprite_) dots_sprite_->draw(sb, dots_position_, 0, angle_);
}

void Trampoline::draw_trajectory_dots() {
  if (!traj_dots_sprite_) return;
  SpriteBatch& sb = Stage::current()->sprite_batch();
  for (i32 i = 0; i <= last_dot_; ++i)
    traj_dots_sprite_->draw(sb, traj_dots_[i], i == traj_frame_idx_ ? 1 : 0, 0, SPRITE_NONE, traj_dot_color_, 1);
}

void Trampoline::foreground_draw() {
  MovingObject::foreground_draw();
  if (query_interacting() || dots_fade_ == DotsFade::StartFading || dots_fade_ == DotsFade::Computing) {
    traj_dot_color_ = Color::white();
    draw_trajectory_dots();
  } else if (dots_fade_ == DotsFade::Fading) {
    draw_trajectory_dots();
  }
}

void Trampoline::compute_trajectory_dots() {
  dots_fade_ = DotsFade::Computing;
  f32 s = sinf((90.0f - angle_) * DEG), c = cosf((90.0f - angle_) * DEG);
  Vector2 v0 = Vector2(c, -s) * jump_speed_;
  f64 tt = 1;
  last_dot_ = NUM_TRAJECTORY_DOTS - 1;
  Board& board = Stage::current()->board();
  for (i32 i = 0; i < NUM_TRAJECTORY_DOTS; ++i) {
    tt += 0.75f;
    f32 dx = v0.x * (f32)tt;
    f32 dy = (f32)(v0.y * tt + 0.5f * settings().gravity * (tt * tt));
    Vector2 dot(x() + dx, y() + dy);
    if (i == 0) {
      traj_dots_[i] = dot;
      continue;
    }
    if (!board.path_collides_with_vector(traj_dots_[i - 1], dot)) {
      traj_dots_[i] = dot;
      continue;
    }
    last_dot_ = i - 1;
    break;  // the first dot that hits a path ends the trajectory
  }
}

void Trampoline::cursor_action_pressed(Vector2 cursor_pos) {
  Stage& st = *Stage::current();
  if (!cursor_down_) {
    st.cursor().set_cursor_position(bs_controller_transf_.center - st.camera().upper_left_screen_corner());
    cursor_down_ = true;
    return;
  }
  if ((bs_controller_transf_.center - cursor_pos).length() < 1.5f) return;  // it did not move at least 2 pixels
  Vector2 v1 = position() - cursor_pos;
  f32 len = v1.length() - hot_spot_offset_len_;
  if (len > power_base_len_) len = power_base_len_;
  jump_speed_percent_ = len * 100.0f / power_base_len_;
  if (jump_speed_percent_ > 100) jump_speed_percent_ = 100;
  if (jump_speed_percent_ < MIN_SPEED_PERCENT) jump_speed_percent_ = MIN_SPEED_PERCENT;
  angle_ = mathematics::angle_between_normalized_vectors(v1.normalized(), power_base_vector_.normalized());
  if (angle_ < MIN_ANGLE) angle_ = MIN_ANGLE;
  if (angle_ > MAX_ANGLE) angle_ = MAX_ANGLE;
  compute_jump_speed();
  update_controller_bb();
  st.cursor().set_cursor_position(bs_controller_transf_.center - st.camera().upper_left_screen_corner());
}

void Trampoline::init_from_record(const Record& r) {
  MovingObject::init_from_record(r);
  angle_ = r.get_float("angle", angle_);
}

// --- PickableObject ----------------------------------------------------------------------------------

static const char* PICKABLE_NAMES[] = {"Proxy", "GoldCoin", "SilverCoin", "CopperCoin", "Dynamite", "Vitamin", "Apple",
                                       "Box", "Copper", "DynamiteBoxTriggered", "DynamiteBox", "Trampoline", "Salt"};

bool PickableObject::is_tool(PickableType t) {
  switch (t) {
    case PickableType::Apple:
    case PickableType::Dynamite:
    case PickableType::Vitamin:
    case PickableType::Copper:
    case PickableType::Box:
    case PickableType::Trampoline:
    case PickableType::DynamiteBox:
    case PickableType::DynamiteBoxTriggered:
    case PickableType::Salt: return true;
    default: return false;
  }
}

void PickableObject::copy(const StageObject& other) {
  MovingObject::copy(other);
  const PickableObject& p = static_cast<const PickableObject&>(other);
  pickable_type = p.pickable_type;
  quantity = p.quantity;
  bubble_sprite_ = p.bubble_sprite_;
  is_coin_ = p.is_coin_;
  is_tool_ = p.is_tool_;
}

void PickableObject::init_sprite_set() {
  resource_id = "spriteset/pickable-objects";
  sprite_id = PICKABLE_NAMES[(i32)pickable_type];
  tool_sprite_ = rm().sprite(resource_id, sprite_id, CACHE_TEMPORARY);
  set_sprite(tool_sprite_);
  picked_sprite_ = rm().sprite(resource_id, is_coin_ ? "CoinPickUp" : "BubblePickUp", CACHE_TEMPORARY);
}

void PickableObject::load_content() {
  MovingObject::load_content();
  is_tool_ = is_tool(pickable_type);
  is_coin_ = is_coin();
  animate_quantity_ = is_tool_;
  init_sprite_set();
  if (is_tool_) {
    bubble_sprite_ = rm().sprite(resource_id, "Bubble", CACHE_TEMPORARY);
    bubble_anim_ = make_ref<SpriteAnimation>(bubble_sprite_);
  }
  font_ = rm().text_font(font_resources::MAIN_FONT_SMALL, CACHE_STATIC);
  quantity_string_ = String::format("%d", quantity);
  if (font_)
    font_position_ = Vector2(aa_bounding_box.left() + aa_bounding_box.width() / 2 - font_->measure(quantity_string_) / 2,
                             aa_bounding_box.top() + aa_bounding_box.height() / 2 - font_->measure_height(quantity_string_));
  tool_found_sample_ = rm().sample(audio_tags::TOOL_FOUND, CACHE_TEMPORARY, this);
  coin_found_sample_ = rm().sample(audio_tags::COIN_FOUND, CACHE_TEMPORARY, this);
}

void PickableObject::initialize() {
  MovingObject::initialize();
  if (sprite()) current_frame = services().rand.next((i32)sprite()->frame_count());
}

void PickableObject::on_last_frame() {
  MovingObject::on_last_frame();
  if (!picked_up_) return;
  if (!animate_quantity_) Stage::current()->dispose_object(this);
  dynamic_flags &= ~dynamic_flags::IsVisible;
}

void PickableObject::update(const BrainGameTime& t) {
  MovingObject::update(t);
  if (is_dead() || is_disposed()) return;
  if (!picked_up_) {
    if (bubble_anim_) bubble_anim_->update(t);
    do_quadtree_collisions(Stage::QUADTREE_SNAIL_LIST_IDX);
  } else if (animate_quantity_ && quantity > 1) {
    font_position_.y -= (f32)(t.elapsed_game().total_ms() * 0.05f);
    quantity_anim_time_ += t.elapsed_game().total_ms();
    if (quantity_anim_time_ > QUANTITY_ANIMATION_TIME) dispose_from_stage();
  }
}

void PickableObject::on_collide(QuadtreeContainable& obj, i32 list_idx) {
  if (picked_up_) return;
  StageObject* o = static_cast<StageObject*>(&obj);
  if (list_idx == Stage::QUADTREE_SNAIL_LIST_IDX) {
    Snail* snail = o->as_snail();
    if (!snail || !snail->can_pickup_object()) return;
    Stage& st = *Stage::current();
    if (is_tool_) {
      ToolObjectType tt = parse_tool_object_type(PICKABLE_NAMES[(i32)pickable_type]);
      if (st.hud().tools_menu.allow_add_tool_quantity(tt, quantity)) {
        if (tool_found_sample_ && !tool_found_sample_->is_playing()) {
          tool_found_sample_->play();
          fade_out(1.0f);
        }
        picked_up_ = true;
      }
    } else if (is_coin_) {
      if (coin_found_sample_ && !coin_found_sample_->is_playing()) coin_found_sample_->play();
      SnailsGame* g = SnailsGame::instance();
      PlayerProfile* p = g ? g->profiles().current_profile() : nullptr;
      switch (pickable_type) {
        case PickableType::CopperCoin:
          st.stats.num_bronze_coins++;
          if (p) p->player_stats.set_total_bronze_coins(p->player_stats.total_bronze_coins() + 1);
          break;
        case PickableType::SilverCoin:
          st.stats.num_silver_coins++;
          if (p) p->player_stats.set_total_silver_coins(p->player_stats.total_silver_coins() + 1);
          break;
        case PickableType::GoldCoin:
          st.stats.num_gold_coins++;
          if (p) p->player_stats.set_total_gold_coins(p->player_stats.total_gold_coins() + 1);
          break;
        default: break;
      }
      picked_up_ = true;
    }
    if (picked_up_) {
      set_sprite(picked_sprite_);
      current_frame = 0;
    }
  } else if (o->as_tile_object()) {
    is_tool_ = false;  // drops the bubble ("should be PickedUp", as the original notes)
    static_flags &= ~static_flags::CanCollide;
    static_flags |= static_flags::CanFall;
  }
}

void PickableObject::draw(bool shadow) {
  MovingObject::draw(shadow);
  SpriteBatch& sb = Stage::current()->sprite_batch();
  if (is_tool_ && !picked_up_ && bubble_anim_) bubble_anim_->draw(sb, position());
  if (quantity > 1 && font_) font_->draw(sb, quantity_string_, font_position_, Vector2(1, 1), blend_color());
}

void PickableObject::init_from_record(const Record& r) {
  MovingObject::init_from_record(r);
  String t = r.get_string("pickableType");
  if (!t.empty()) {
    for (i32 i = 0; i < (i32)(sizeof(PICKABLE_NAMES) / sizeof(PICKABLE_NAMES[0])); ++i)
      if (strcasecmp(PICKABLE_NAMES[i], t.c_str()) == 0) pickable_type = (PickableType)i;
    if (t[0] >= '0' && t[0] <= '9') pickable_type = (PickableType)atoi(t.c_str());  // saved as a number
  }
  quantity = r.get_int("quantity", 1);
}

}  // namespace snails
