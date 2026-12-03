#include "stages/stage_cursor.h"

#include "configuration/game_settings.h"
#include "consts.h"
#include "resources/resource_manager.h"
#include "stages/gameplay_input.h"
#include "stages/hud/stage_hud.h"
#include "stages/stage.h"
#include "ui/screen.h"

namespace snails {

static ResourceManager& rm() { return *services().resources; }
static constexpr Color TOOL_OPACITY{180, 180, 180, 150};

Vector2 StageCursor::screen_position() const { return services().cursor ? services().cursor->position : Vector2(); }
void StageCursor::set_screen_position(Vector2 p) {
  if (services().cursor) services().cursor->position = p;
}

bool StageCursor::can_use_tools() const { return Stage::current()->state == Stage::StageState::Playing; }

void StageCursor::initialize() {
  tool_action_is_valid_ = false;
  if (settings().use_gamepad && !settings().use_mouse) set_position_in_screen_middle();
  set_cursor(CursorType::Select);
  show_invalid_action_sign_ = settings().use_touch;
}

void StageCursor::load_content() {
  sprite_default_ = rm().sprite(sprite_resources::PLAYER_CURSOR_DEFAULT, CACHE_STATIC);
  set_sprite(sprite_default_);
  sprite_dropping_ = rm().sprite(sprite_resources::PLAYER_CURSOR_DROP, CACHE_STATIC);
  sprite_pan_ = rm().sprite(sprite_resources::PLAYER_CURSOR_CAM_PAN, CACHE_STATIC);
  tool_invalid_sample_ = rm().sample(audio_tags::TOOL_INVALID, CACHE_TEMPORARY);
  tool_invalid_anim_ = make_ref<SpriteAnimation>(rm().sprite(sprite_resources::TOOL_INVALID_FEEDBACK, CACHE_TEMPORARY));
  tool_invalid_anim_->autohide = true;
  invalid_tool_effect_ = make_ref<ColorEffect>(Color::white(), Color{0, 0, 0, 0}, 0.03f, false);
  invalid_tool_effect_->use_real_time = true;
}

void StageCursor::controller_events(const BrainGameTime& t) {
  Stage& st = *Stage::current();
  GameplayInput* in = st.input();
  if (!in) return;
  StageHUD& hud = st.hud();
  Vector2 pos;
  // The last device used decides (live switching): with a pad and a touch screen both present, use_touch alone
  // must not shut the pad out.
  if (!settings().gamepad_mode() && (settings().use_mouse || settings().use_touch)) {
    set_screen_position(in->motion_position);
    pos = screen_position();
  } else if (settings().use_gamepad) {
    pos = screen_position();
    if (in->cursor_motion()) {
      pos.x += in->motion_position.x * 7;
      pos.y += in->motion_position.y * -7;  // y up on the stick
    } else {
      if (in->is(gameplay_buttons::CursorUp)) pos.y -= (f32)st.board().tile_height();
      if (in->is(gameplay_buttons::CursorDown)) pos.y += (f32)st.board().tile_height();
      if (in->is(gameplay_buttons::CursorLeft)) pos.x -= (f32)st.board().tile_width();
      if (in->is(gameplay_buttons::CursorRight)) pos.x += (f32)st.board().tile_width();
    }
  }
  Vector2 cam_move;  // scrolls the map when the cursor leaves the screen
  f32 sw = (f32)services().screen_width, sh = (f32)services().screen_height;
  if (pos.x < 0) {
    cam_move = Vector2(pos.x, 0);
    pos.x = 0;
  } else if (pos.x > sw) {
    cam_move = Vector2(pos.x - sw, 0);
    pos.x = sw;
  }
  if (pos.y < 0) {
    cam_move = Vector2(cam_move.x, pos.y);
    pos.y = 0;
  } else if (pos.y > sh) {
    cam_move = Vector2(cam_move.x, pos.y - sh);
    pos.y = sh;
  }
  if (cam_move != Vector2() && settings().use_gamepad && !settings().use_mouse) st.camera().move_by_offset(cam_move);
  set_screen_position(pos);
  InGameCamera& cam = st.camera();
  set_position(Vector2((pos.x - cam.origin.x) / cam.scale.x, (pos.y - cam.origin.y) / cam.scale.y) + cam.position);
  update_bounding_box();

  Vector2 sp = screen_position();
  switch (state_) {
    case State::Normal:
      if (in->map_pinch_started()) {
        if (hud.stage_area.contains(sp)) {
          state_ = State::PinchingMap;
          pinch_time_ = 0;
          start_pinch_scale_ = cam.scale.x;
        }
      } else if (in->map_pan_started()) {
        if (hud.stage_area.contains(sp)) {
          state_ = State::PanningMap;
          pan_elapsed_ = 0;
          pan_distance_ = 0;
          pan_last_position_ = sp;
          sprite_before_pan_ = sprite();
          set_sprite(sprite_pan_);
          cursor_before_panning_ = cursor_type_;
          set_cursor(CursorType::PanningMap);
        }
        break;  // nothing else once a pan starts
      }
      // The Steam release: a tool hotkey also starts the stage.
      if (st.state == Stage::StageState::Startup && hud.stage_area.contains(sp) &&
          (in->stage_start_selected() || hud.tools_menu.any_tool_shortcut_key_pressed()))
        st.startup_ended();
      if (in->tool_up_clicked() && hud.tools_menu.has_tools_to_select()) hud.tools_menu.decrement_selection();
      if (in->tool_down_clicked() && hud.tools_menu.has_tools_to_select()) hud.tools_menu.increment_selection();
      if (in->action_pressed() && hud.tools_menu.is_over(sp)) {
        if (services().cursor) services().cursor->set_cursor(game_cursors::Default);
        hud.tools_menu.click_over_tool(sp);
      }
      if (!hud.tools_menu.is_over(sp)) check_tool_action();
      break;
    case State::InteractingWithObject: process_interacting_object_input(); break;
    case State::PanningMap: {
      pan_elapsed_ += t.elapsed_real().total_ms();
      const BoundingSquare& a = hud.stage_area;
      if (sp.x < a.left()) in->set_motion_position(Vector2(a.left(), sp.y));
      else if (sp.x >= a.left() + a.width()) in->set_motion_position(Vector2(a.left() + a.width(), sp.y));
      if (sp.y < a.top()) in->set_motion_position(Vector2(sp.x, a.top()));
      else if (sp.y >= a.top() + a.height()) in->set_motion_position(Vector2(sp.x, a.top() + a.height()));
      if (in->map_pan_ended()) end_pan();
      break;
    }
    case State::TutorialOpened: break;
    case State::PinchingMap:
      cam.zoom(in->pinch_scale);
      if (in->map_pinch_ended()) {
        cam.end_pinch(start_pinch_scale_, pinch_time_);
        state_ = State::Normal;
      }
      pinch_time_ += t.elapsed_real().total_ms();
      break;
  }
}

void StageCursor::process_interacting_object_input() {
  GameplayInput* in = Stage::current()->input();
  if (!interacting_object_ || !in || !interacting_object_->can_accept_cursor_interaction()) return;
  if (in->action_down()) interacting_object_->cursor_action_pressed(position());
  if (in->action_released()) interacting_object_->cursor_action_released();
  if (in->action_clicked()) interacting_object_->cursor_action_selected();
}

void StageCursor::check_tool_action() {
  Stage& st = *Stage::current();
  if (!st.input()->action_clicked()) return;  // on release: the player can still cancel
  if (action_status_ != StageCursorActionStatus::None || !tool_ || !tool_->with_enough_quantity() ||
      st.hud().tools_menu.is_over(screen_position()))
    return;
  if (check_current_tool_is_valid()) {
    action_status_ = StageCursorActionStatus::Action;
    return;
  }
  if (show_invalid_action_sign_) {
    tool_invalid_anim_->visible = true;
    tool_invalid_anim_->position = screen_position();
    tool_invalid_anim_->reset();
    tool_invalid_anim_->effects_blender.clear();
    invalid_tool_effect_->reset();
    tool_invalid_anim_->effects_blender.add(invalid_tool_effect_);
  }
  if (tool_invalid_sample_) tool_invalid_sample_->play();
}

bool StageCursor::check_current_tool_is_valid() { return tool_->is_valid_at_position(position()); }

void StageCursor::update(const BrainGameTime& t) {
  Stage& st = *Stage::current();
  ToolsMenu& menu = st.hud().tools_menu;
  switch (state_) {
    case State::Normal:
      if (!menu.is_over(screen_position())) {
        switch (action_status_) {
          case StageCursorActionStatus::None:
            if (settings().cursor_shown() && tool_ && !is_interacting_with_object()) {
              tool_action_is_valid_ = check_current_tool_is_valid();
              is_out_of_stock_ = false;
              set_cursor(CursorType::ToolCursor);
            }
            break;
          case StageCursorActionStatus::Action:
            if (tool_->with_enough_quantity()) {
              tool_->action(position());
              action_status_ = StageCursorActionStatus::DroppingObject;
              set_cursor(CursorType::Dropping);
              timer_ = 0;
              if (tool_->quantity() <= 0) {
                menu.remove_tool(tool_);  // also clears tool_ through set_selected_tool
                set_cursor(CursorType::OutOfStock);
                action_status_ = StageCursorActionStatus::None;
                is_out_of_stock_ = true;
              }
            }
            break;
          case StageCursorActionStatus::DroppingObject:
            timer_ += t.elapsed_game().total_ms();
            if (timer_ > 250) {
              timer_ = 0;
              action_status_ = StageCursorActionStatus::None;
              set_cursor(CursorType::NoAction);
            }
            break;
        }
      } else if (is_out_of_stock_) {
        is_out_of_stock_ = false;
        set_cursor(CursorType::NoAction);
      } else {
        set_cursor(CursorType::Select);
      }
      break;
    case State::InteractingWithObject:
      if (interacting_object_ && interacting_object_->query_interacting()) {
        set_cursor(interacting_object_->query_cursor());
        return;  // the object drives the cursor
      }
      interacting_object_ = nullptr;
      state_ = State::Normal;
      break;
    case State::PanningMap:
      pan_last_offset_ = pan_last_position_ - screen_position();
      if (pan_last_offset_ != Vector2()) st.camera().move_by_offset(pan_last_offset_);
      pan_distance_ += pan_last_offset_.length();
      pan_last_position_ = screen_position();
      break;
    default: break;
  }
  if (tool_) tool_->update(t);
  if (tool_invalid_anim_->visible) tool_invalid_anim_->update(t, true);
  Object2D::update(t);
}

void StageCursor::draw() {
  Stage& st = *Stage::current();
  if (settings().cursor_shown() && is_cursor_tool_active() && !st.hud().tools_menu.is_over(screen_position()) &&
      state_ != State::PanningMap && tool_ && action_status_ == StageCursorActionStatus::None) {
    if (tool_->snap_it) draw_selected_tool_objects_snapped();
    else draw_selected_tool_objects();
  }
  if (tool_invalid_anim_->visible) tool_invalid_anim_->draw(st.sprite_batch());
}

bool StageCursor::is_cursor_tool_active() const {
  return !is_interacting_with_object() && !Stage::current()->hud().is_interacting_with_cursor;
}

void StageCursor::draw_selected_tool_objects() {
  Vector2 p = position() - Stage::current()->camera().upper_left_screen_corner();
  tool_->draw_cursor(p, tool_action_is_valid_);
}

void StageCursor::draw_selected_tool_objects_snapped() {
  Stage& st = *Stage::current();
  // HUD space: the camera scale is not applied, as in the original.
  Vector2 ul = st.camera().upper_left_screen_corner();
  i32 ax = board_x() * st.board().tile_width() - (i32)ul.x;
  i32 ay = board_y() * st.board().tile_height() - (i32)ul.y;
  if (tool_->object_sprite)
    tool_->object_sprite->draw(st.sprite_batch(), Vector2((f32)ax, (f32)ay), 0, 0, SPRITE_NONE, tool_->cursor_draw_blend_color);
}

void StageCursor::end_pan() {
  state_ = State::Normal;
  if (sprite_before_pan_) set_sprite(sprite_before_pan_);
  set_cursor(cursor_before_panning_);
  Vector2 v = pan_last_offset_;
  if (pan_last_offset_ != Vector2() && end_pan_ease_out_enabled && pan_elapsed_ > 0) {
    f32 speed = pan_distance_ / (f32)pan_elapsed_;
    v = v.normalized() * speed;
    Stage::current()->camera().do_flick(v);
  }
}

void StageCursor::game_lost_focus() {
  if (state_ == State::PanningMap) end_pan();
  state_ = State::Normal;
}

void StageCursor::tutorial_topic_opened() {
  if (state_ == State::PanningMap) end_pan();
  set_cursor(CursorType::Select);
  state_ = State::TutorialOpened;
}

void StageCursor::tutorial_topic_closed() {
  set_cursor(CursorType::Select);
  state_ = State::Normal;
}

void StageCursor::set_position_in_screen_middle() {
  Stage& st = *Stage::current();
  // ScreenWidth for both: the original's slip, kept.
  f32 sx = (f32)((services().screen_width / 2) / st.board().tile_width());
  f32 sy = (f32)((services().screen_width / 2) / st.board().tile_height());
  set_screen_position(Vector2(sx, sy));
  set_position(Vector2(sx, sy));
}

void StageCursor::set_interacting_object(CursorInteractable* obj) {
  if (state_ == State::PanningMap) return;
  state_ = State::InteractingWithObject;
  interacting_object_ = obj;
  set_cursor(obj->query_cursor());
  process_interacting_object_input();
}

void StageCursor::set_cursor_position(Vector2 p) {
  set_screen_position(p);
  set_position(p + Stage::current()->camera().position);
  if (GameplayInput* in = Stage::current()->input()) in->set_motion_position(p);
}

void StageCursor::set_cursor(CursorType c) {
  cursor_type_ = c;
  Cursor* gc = services().cursor;
  switch (c) {
    case CursorType::Select:
    case CursorType::OutOfStock:
      if (gc) gc->set_cursor(game_cursors::Select);
      break;
    case CursorType::NoAction:
      if (gc) gc->set_cursor(game_cursors::Forbidden);
      break;
    case CursorType::Dropping: set_sprite(sprite_dropping_); break;
    case CursorType::ToolCursor:
      if (tool_) tool_->set_cursor_on_board(tool_action_is_valid_);
      break;
    case CursorType::PanningMap:
      if (gc) gc->set_cursor(game_cursors::MapPanCursor);
      break;
  }
}

void StageCursor::set_selected_tool(ToolObject* tool) {
  tool_ = tool;
  if (!tool) return;
  Vector4 c = tool->blend_color().to_vector4();
  f32 a = (f32)TOOL_OPACITY.a / 255.0f;
  tool->cursor_draw_blend_color = Color::from_vector4(Vector4(c.x * a, c.y * a, c.z * a, c.w * a));
}

i32 StageCursor::board_x() const { return (i32)(x() / (f32)Stage::current()->board().tile_width()); }
i32 StageCursor::board_y() const { return (i32)(y() / (f32)Stage::current()->board().tile_height()); }

}  // namespace snails
