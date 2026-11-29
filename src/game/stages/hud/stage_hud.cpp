#include "stages/hud/stage_hud.h"

#include "configuration/game_settings.h"
#include "consts.h"
#include "formater.h"
#include "localization/language_manager.h"
#include "resources/resource_manager.h"
#include "brain_game.h"
#include "stages/gameplay_input.h"
#include "stages/stage.h"
#include "stages/stage_cursor.h"
#include "stages/stage_data.h"

namespace snails {

static ResourceManager& rm() { return *services().resources; }
static Stage& stage() { return *Stage::current(); }

// --- HUD items ---------------------------------------------------------------------------------------

void HUDItem::load_content() { font_ = rm().text_font(font_resources::MAIN_FONT_MEDIUM, CACHE_STATIC); }

void HUDItemGoal::initialize(Vector2 p) {
  HUDItem::initialize(p);
  sprite_position_ = p + Vector2(0, 5);
  width = 50;
}
void HUDItemGoal::load_content() { sprite_ = rm().sprite("spriteset/StageHUD", "GoalIcons", CACHE_TEMPORARY); }
void HUDItemGoal::draw(SpriteBatch& sb) {
  if (sprite_) sprite_->draw(sb, sprite_position_, (i32)stage().level_stage.goal);
}

void HUDItemSnailsCounter::initialize(Vector2 p) {
  HUDItem::initialize(p);
  sprite_position_ = p + Vector2(0, 10);
  string_position_ = p + Vector2(45, 10);
  update_text();
  width = 85;
}
void HUDItemSnailsCounter::load_content() {
  HUDItem::load_content();
  sprite_ = rm().sprite("spriteset/StageHUD", "SnailIcon", CACHE_TEMPORARY);
}
void HUDItemSnailsCounter::draw(SpriteBatch& sb) {
  if (sprite_) sprite_->draw(sb, sprite_position_);
  if (font_) font_->draw(sb, text_, string_position_, Vector2(1, 1), colors::StageHUDInfoColor);
}
void HUDItemSnailsCounter::update_text() { text_ = String::format("%d", stage().stats.total_snails()); }

void HUDItemSnailsDelivered::initialize(Vector2 p) {
  HUDItem::initialize(p);
  sprite_position_ = p + Vector2(0, 5);
  string_position_ = p + Vector2(50, 10);
  update_string();
  width = 120;
  frame_nr_ = (i32)stage().level_stage.theme_id;
}
void HUDItemSnailsDelivered::load_content() {
  HUDItem::load_content();
  sprite_ = rm().sprite("spriteset/StageHUD", "DeliveredIcon", CACHE_TEMPORARY);
}
void HUDItemSnailsDelivered::draw(SpriteBatch& sb) {
  if (sprite_) sprite_->draw(sb, sprite_position_, frame_nr_);
  if (font_) font_->draw(sb, delivered_, string_position_, Vector2(1, 1), colors::StageHUDInfoColor);
}
void HUDItemSnailsDelivered::update_string() {
  delivered_ = String::format("%d/%d", stage().stats.num_snails_safe(), stage().stats.num_snails_to_save());
}

void HUDItemMissionStatus::initialize(Vector2 p) {
  HUDItem::initialize(p);
  status_position_ = p + Vector2(0, 10);
  width = 300;
}
void HUDItemMissionStatus::update(const BrainGameTime& t) {
  if (!visible) return;
  blink_ += t.elapsed_real().total_ms();
  if (blink_ > MISSION_STATUS_BLINK_TIME) {
    blink_ -= MISSION_STATUS_BLINK_TIME;
    blink_visible_ = !blink_visible_;
  }
  if (expires_) {
    expiration_ -= t.elapsed_real().total_ms();
    if (expiration_ <= 0) visible = false;
  }
}
void HUDItemMissionStatus::draw(SpriteBatch& sb) {
  if (blink_visible_ && visible && font_) font_->draw(sb, text_, status_position_, Vector2(1, 1), color_);
}
void HUDItemMissionStatus::mission_state_changed() {
  visible = false;
  blink_ = 0;
  blink_visible_ = false;
  expiration_ = 0;
  expires_ = false;
  switch (stage().mission_state()) {
    case Stage::MissionStateType::Starting:
    case Stage::MissionStateType::Running:
      visible = true;
      text_ = formater::format_goal_description(stage().level_stage, true);
      color_ = colors::HudItem_GoalDescription;
      expiration_ = 5000;
      expires_ = stage().mission_state() == Stage::MissionStateType::Running;
      blink_visible_ = true;
      break;
    case Stage::MissionStateType::Completed:
      visible = true;
      text_ = language_manager::get_string("MSG_MISSION_COMPLETED");
      color_ = colors::HudItem_MsgStatusCompleted;
      break;
    case Stage::MissionStateType::Failed:
      visible = true;
      text_ = language_manager::get_string("MSG_MISSION_FAILED");
      color_ = colors::HudItem_MsgStatusFailed;
      break;
    default: break;
  }
}

void HUDItemTimer::initialize(Vector2 p) {
  HUDItem::initialize(p);
  timer_position_ = p + Vector2(0, 10);
  string_position_ = p + Vector2(40, 10);
  time_warp_position_ = p + Vector2(60, 20);
  update_string();
  width = 125;
  timer_color_ = colors::StageHUDInfoColor;
}
void HUDItemTimer::load_content() {
  HUDItem::load_content();
  sprite_timer_ = make_ref<SpriteAnimation>(rm().sprite("spriteset/StageHUD", "Timer", CACHE_TEMPORARY));
  sprite_time_warp_ = rm().sprite("spriteset/StageHUD", "TimeWarp", CACHE_TEMPORARY);
  tick_sample_ = rm().sample(audio_tags::TIMER_TICK, CACHE_TEMPORARY);
  timer_up_sample_ = rm().sample(audio_tags::TIME_UP, CACHE_TEMPORARY);
}
void HUDItemTimer::update(const BrainGameTime& t) {
  Stage& st = stage();
  if (st.in_time_warp) {
    time_warp_rotation_ -= 0.5f * (f32)t.elapsed_real().total_ms();
    if (time_warp_rotation_ < 0) time_warp_rotation_ += 360;
  }
  bool time_attack = st.level_stage.goal == GoalType::TimeAttack;
  if (!stopped_) {
    if (time_attack) {
      if (st.stats.timer.total_seconds() > 0) {
        st.stats.timer.ticks -= t.elapsed_game().ticks;
        if (st.stats.timer.total_seconds() <= 0) {
          stop_timer();
          st.stats.timer = TimeSpan{0};
          if (timer_up_sample_) timer_up_sample_->play();
        }
      }
    } else {
      st.stats.timer.ticks += t.elapsed_game().ticks;
    }
  }
  timer_elapsed_ -= t.elapsed_game().total_ms();
  if (timer_elapsed_ < 0) {
    f64 secs = st.stats.timer.total_ms() / 1000;
    if (!stopped_) {  // not first: the string must update after the timer stops
      if (time_attack) {
        if (secs < 10) {
          timer_color_ = colors::StageHUDTimerLowColor;
          if (st.stats.timer.total_seconds() > 0 && tick_sample_) tick_sample_->play();
        }
        sprite_timer_->decrement_frame();
      } else {
        sprite_timer_->increment_frame();
      }
      timer_elapsed_ = 1000 + timer_elapsed_;
    }
    update_string();
  }
}
void HUDItemTimer::draw(SpriteBatch& sb) {
  if (stage().in_time_warp && sprite_time_warp_) sprite_time_warp_->draw(sb, time_warp_position_, 0, time_warp_rotation_);
  if (sprite_timer_) sprite_timer_->draw(sb, timer_position_);
  if (font_) font_->draw(sb, timer_string_, string_position_, Vector2(1, 1), timer_color_);
}
void HUDItemTimer::update_string() {
  TimeSpan ts = stage().stats.timer;
  timer_string_ = String::format("%02d:%02d", ts.minutes(), ts.seconds());
  if (ts.hours() > 0) timer_string_ = "60:00";  // the displayed time only; the timer keeps going
}

// --- HUDItemControls ---------------------------------------------------------------------------------

static constexpr f32 CTRL_MARGIN = 10, CTRL_ITEM_SPACING = 20, CTRL_MARGIN_TOP = 5;
static constexpr Color CTRL_SELECTED_ICON_COLOR{125, 125, 20, 255};

void HUDItemControls::add_button(ButtonType type, void (HUDItemControls::*fn)(), u64 hot_key) {
  ControlButton& b = buttons_[button_count_++];
  b.type = type;
  b.color = colors::StageHUDInfoColor;
  b.on_select = fn;
  b.hot_key = hot_key;
}

void HUDItemControls::initialize(Vector2) {
  button_count_ = 0;
  add_button(ButtonType::Restart, &HUDItemControls::button_restart, gameplay_buttons::RestartStage);
  add_button(ButtonType::Pause, &HUDItemControls::button_pause, gameplay_buttons::Pause);
  warp_button_ = (i32)button_count_;
  add_button(ButtonType::FastForward, &HUDItemControls::button_fast_forward, gameplay_buttons::TimeWarp);
  end_stage_button_ = (i32)button_count_;
  add_button(ButtonType::EndStage, &HUDItemControls::button_end_mission, gameplay_buttons::None);
  buttons_[end_stage_button_].visible = false;
  scale_ = 1;
  inside_ = false;
  update_controller_bb();
}

void HUDItemControls::load_content() { sprite_icon_ = rm().sprite("spriteset/StageHUD", "GameplayControls", CACHE_TEMPORARY); }

void HUDItemControls::stage_area_changed(const BoundingSquare& area) {
  if (!sprite_icon_) return;
  item_size_ = Vector2(sprite_icon_->frames[0].rect.width * scale_, sprite_icon_->frames[0].rect.height * scale_);
  position = Vector2(CTRL_MARGIN * scale_, area.bottom() - item_size_.y - CTRL_MARGIN * scale_);
  Vector2 p = position;
  for (u32 i = 0; i < button_count_; ++i) {
    buttons_[i].position = p + Vector2(0, CTRL_MARGIN_TOP);
    buttons_[i].bs = sprite_icon_->bounding_circles[0].transform(p);
    buttons_[i].bs.radius *= scale_;
    p = p + Vector2(item_size_.x + CTRL_ITEM_SPACING * scale_, 0);
  }
  update_controller_bb();
}

void HUDItemControls::update_controller_bb() {
  f32 top = buttons_[0].bs.center.y - buttons_[0].bs.radius;
  f32 left = buttons_[0].bs.center.x - buttons_[0].bs.radius;
  f32 right = 0, bottom = 0;
  for (u32 i = 0; i < button_count_; ++i) {
    const ControlButton& b = buttons_[i];
    if (!b.visible) continue;
    if (right < b.bs.center.x + b.bs.radius) right = b.bs.center.x + b.bs.radius;
    if (bottom < b.bs.center.y + b.bs.radius) bottom = b.bs.center.y + b.bs.radius;
  }
  bb_controller_ = BoundingSquare(Vector2(left, top), Vector2(right, bottom));
}

void HUDItemControls::select(ControlButton& b) {
  b.timer_ms = 50;
  b.color = CTRL_SELECTED_ICON_COLOR;
}

void HUDItemControls::update(const BrainGameTime& t) {
  Stage& st = stage();
  GameplayInput* in = st.input();
  inside_ = in && bb_controller_.contains(in->motion_position);
  if (inside_ && !st.cursor().is_interacting_with_object()) st.cursor().set_interacting_object(this);
  for (u32 i = 0; i < button_count_; ++i) {
    ControlButton& b = buttons_[i];
    if (!b.visible) continue;
    if (in && b.hot_key != gameplay_buttons::None && in->is(b.hot_key)) select(b);
    if (b.timer_ms >= 0) {
      b.timer_ms -= t.elapsed_real().total_ms();
      if (b.timer_ms < 0) {
        b.color = colors::StageHUDInfoColor;
        (this->*b.on_select)();
      }
    }
  }
}

void HUDItemControls::draw(SpriteBatch& sb) {
  sb.draw(services().rect_texture, bb_controller_.to_rect(), nullptr, Color{0, 0, 0, 150});
  if (!sprite_icon_) return;
  for (u32 i = 0; i < button_count_; ++i) {
    const ControlButton& b = buttons_[i];
    if (b.visible) sprite_icon_->draw(sb, b.position, (i32)b.type, 0, SPRITE_NONE, b.color, scale_);
  }
}

void HUDItemControls::button_pause() { stage().pause_game(); }
void HUDItemControls::button_restart() { stage().restart_mission(); }
void HUDItemControls::button_end_mission() { stage().end_mission(); }

void HUDItemControls::toggle_time_warp() {
  stage().toggle_time_warp();
  buttons_[warp_button_].type = stage().in_time_warp ? ButtonType::Play : ButtonType::FastForward;
}

void HUDItemControls::mission_state_changed() {
  Stage& st = stage();
  if (st.mission_state() == Stage::MissionStateType::Completed &&
      st.stats.num_snails_active() + st.stats.num_snails_to_release() > 0) {
    buttons_[end_stage_button_].visible = true;
    update_controller_bb();
  }
}

HUDItemControls::ControlButton* HUDItemControls::button_at(Vector2 p) {
  for (u32 i = 0; i < button_count_; ++i)
    if (buttons_[i].bs.contains(p) && buttons_[i].visible) return &buttons_[i];
  return nullptr;
}

CursorType HUDItemControls::query_cursor() { return CursorType::Select; }

void HUDItemControls::cursor_action_pressed(Vector2) {
  GameplayInput* in = stage().input();
  if (!in) return;
  if (ControlButton* b = button_at(in->motion_position)) select(*b);
}

// --- IncomingMessage ---------------------------------------------------------------------------------

static constexpr f32 MSG_SPEED = 2;
static constexpr f64 MSG_BLINK_TIME = 300;

void IncomingMessage::load_content() {
  font_medium_ = rm().text_font(font_resources::MAIN_FONT_MEDIUM, CACHE_STATIC);
  font_big_ = rm().text_font(font_resources::MAIN_FONT_BIG, CACHE_STATIC);
  inc_start_sample_ = rm().sample(audio_tags::INCOMMING_START, CACHE_TEMPORARY);
  inc_end_sample_ = rm().sample(audio_tags::INCOMMING_END, CACHE_TEMPORARY);
}

void IncomingMessage::update(const BrainGameTime& t) {
  f64 ms = t.elapsed_real().total_ms();
  switch (state_) {
    case State::Entering:
      position_.x += MSG_SPEED * (f32)ms;
      if (position_.x >= text_stop_position_) {
        position_.x = text_stop_position_;
        state_ = State::Active;
        pause_ = 0;
      }
      break;
    case State::Active:
      if (with_animation_) {
        pause_ += ms;
        if (pause_ > message_pause_) {
          state_ = State::Leaving;
          visible_ = true;
          if (inc_end_sample_) inc_end_sample_->play();
        }
      } else {
        blink_time_ += ms;
        if (blink_time_ > MSG_BLINK_TIME * (visible_ ? 5 : 1)) {
          blink_time_ = 0;
          visible_ = !visible_;
        }
      }
      break;
    case State::Leaving:
      position_.x += MSG_SPEED * (f32)ms;
      if (position_.x >= (f32)services().screen_width) state_ = State::Inactive;
      break;
    default: break;
  }
}

void IncomingMessage::draw(SpriteBatch& sb) {
  if (!visible_ || !font_) return;
  if (background_color.a != 0) sb.draw(services().rect_texture, bounding_rect_, nullptr, background_color);
  for (u32 i = 0; i < lines_.size(); ++i) font_->draw(sb, lines_[i], position_ + line_offsets_[i], Vector2(1, 1), color_);
}

void IncomingMessage::show(StrView text, Color color, bool with_animation, const TextFont* font, PositionType pos, Color back) {
  background_color = back;
  font_ = font;
  lines_.clear();
  line_offsets_.clear();
  if (!font_) return;
  u32 start = 0;
  for (u32 i = 0; i <= text.len; ++i)
    if (i == text.len || text[i] == '|') {  // UILabel.LINE_SEPARATOR
      lines_.push(String(text.sub(start, i - start)));
      start = i + 1;
    }
  f32 total_height = 0, max_width = 0, min_x = 99999;
  for (const String& l : lines_) {
    f32 w = font_->measure(l), h = font_->measure_height(l);
    if (w > max_width) max_width = w;
    Vector2 off(-(w / 2), total_height);
    if (off.x < min_x) min_x = off.x;
    line_offsets_.push(off);
    total_height += h;
  }
  f32 sx = (f32)services().screen_rectangle.x;
  if (pos == PositionType::Center)
    position_ = Vector2(stage_area_.left() - max_width * 2 + sx, stage_area_.top() + stage_area_.height() / 2 - total_height);
  else
    position_ = Vector2(stage_area_.left() - max_width * 2 + sx, stage_area_.bottom() - total_height - 30);
  state_ = State::Entering;
  color_ = color;
  text_stop_position_ = stage_area_.left() + stage_area_.width() / 2 + sx;
  message_pause_ = 1500;
  visible_ = true;
  with_animation_ = with_animation;
  blink_time_ = 0;
  if (!with_animation_) {
    state_ = State::Active;
    position_ = Vector2(text_stop_position_, position_.y);
  } else if (inc_start_sample_) {
    inc_start_sample_->play();
  }
  bounding_rect_ = Rectangle((i32)(position_.x + min_x) - 10, (i32)position_.y, (i32)max_width + 20, (i32)total_height);
}

void IncomingMessage::show(MessageType m) {
  switch (m) {
    case MessageType::ClickToStart:
      show(language_manager::get_string("INCOMING_MSG_CLICK_TO_START"), Color{255, 165, 0, 255}, false, font_medium_,
           PositionType::Bottom, Color{0, 0, 0, 150});
      break;
    case MessageType::DeliveryStart:
    case MessageType::TimeAttackStart:
    case MessageType::SnailKillerStart:
    case MessageType::SnailKingStart:
      show(formater::format_goal_description(stage().level_stage, true), colors::IncomingMessageInfo, true, font_big_,
           PositionType::Center, Color::transparent());
      break;
    case MessageType::MissionFailed:
      show(language_manager::get_string("INCOMING_MSG_MISSION_FAILED"), colors::IncomingMessageError, true, font_big_,
           PositionType::Center, Color::transparent());
      break;
    case MessageType::MissionCompleted:
      show(language_manager::get_string("INCOMING_MSG_STAGE_COMPL"), colors::IncomingMessageInfo, true, font_big_,
           PositionType::Center, Color::transparent());
      break;
    case MessageType::TimeIsUp:
      show(language_manager::get_string("INCOMING_MSG_TIME_UP"), colors::IncomingMessageError, true, font_big_,
           PositionType::Center, Color::transparent());
      break;
  }
}

// --- ToolsMenu ---------------------------------------------------------------------------------------

ToolsMenu::~ToolsMenu() {
  for (ToolObject* t : tools_) delete t;
  for (ToolObject* t : removed_) delete t;
}

void ToolsMenu::controller_events() {
  if (!settings().with_tool_selection_shortcut_keys) return;
  for (u32 i = 0; i < tools_.size(); ++i)
    if (tools_[i]->is_selectable() && tools_[i]->is_tool_shortcut_pressed()) {
      selected_ = (i32)i;
      select_tool();
      break;
    }
}

ToolObject* ToolsMenu::any_tool_shortcut_key_pressed() {
  if (!settings().with_tool_selection_shortcut_keys) return nullptr;
  for (ToolObject* t : tools_)
    if (t->is_selectable() && t->is_tool_shortcut_pressed()) {
      controller_events();
      return t;
    }
  return nullptr;
}

void ToolsMenu::load_content() {
  const Record* root = rm().record("screens/gameplay", CACHE_TEMPORARY);
  const Record* settings_rec = nullptr;
  if (root) {
    Array<const Record*> list;
    root->select("ToolsMenu\\Settings", list);
    for (const Record* r : list)
      if (r->get_string("presentation") == StrView(settings().presentation_mode)) settings_rec = r;
    if (!settings_rec && !list.empty()) settings_rec = list[0];
  }
  if (settings_rec) {
    tools_area_sprite_bb_idx_ = settings_rec->get_int("toolsAreaSpriteBBIdx");
    tools_area_margins_ = settings_rec->get_vector2("toolsAreaMargins");
    tool_bottom_margin_ = settings_rec->get_float("toolBottomMargin");
  }
  sprite_ = rm().sprite("spriteset/StageHUD", "Menu", CACHE_TEMPORARY);
  for (ToolObject* t : tools_) t->load_content();
  if (!sprite_) return;
  position_ = Vector2((f32)(services().screen_width - sprite_->width - services().screen_rectangle.x), 0);
  tools_area = sprite_->bounding_boxes[(u32)tools_area_sprite_bb_idx_].transform(position_);
  compute_tool_positions();
  update_tools_index();
}

void ToolsMenu::update_tools_index() {
  for (u32 i = 0; i < tools_.size(); ++i) tools_[i]->toolbox_index = (i32)i;
}

void ToolsMenu::compute_tool_positions() {
  f32 x = tools_area.left() + tools_area_margins_.x;
  f32 y = tools_area.top() + tools_area_margins_.y;
  for (ToolObject* t : tools_) {
    if (!t->sprite()) continue;
    t->set_tool_position(Vector2(x, y));
    t->update_bounding_box();
    y += t->height() + tool_bottom_margin_;
  }
}

void ToolsMenu::set_increment_selection(i32 v) {
  if (!has_tools_to_select()) return;
  selected_ += v;
  if (selected_ >= (i32)tools_.size()) selected_ = 0;
  if (selected_ < 0) selected_ = (i32)tools_.size() - 1;
  if (tools_[(u32)selected_]->is_selectable()) select_tool();
  else set_increment_selection(v);  // at least one tool is selectable
}

void ToolsMenu::update(const BrainGameTime& t) {
  controller_events();
  for (ToolObject* tool : tools_) tool->update(t);
}

void ToolsMenu::draw() {
  SpriteBatch& sb = Stage::current()->sprite_batch();
  if (sprite_) {
    sprite_->draw(sb, position_);
    // Extended view (a canvas taller than 720): continue the panel down with its lowest strip,
    // repeated rather than stretched, so the paper keeps its grain.
    const Rectangle& fr = sprite_->frames[0].rect;
    i32 bottom = (i32)position_.y + fr.height, gap = services().screen_height - bottom;
    for (i32 y = bottom; gap > 0;) {
      i32 h = gap < fr.height / 2 ? gap : fr.height / 2;
      Rectangle src(fr.x, fr.y + fr.height - h, fr.width, h);
      sprite_->draw(sb, src, Rectangle((i32)position_.x, y, fr.width, h), Color::white());
      y += h;
      gap -= h;
    }
  }
  for (ToolObject* t : tools_) t->draw();
}

void ToolsMenu::add_tool(ToolObject* tool) {
  tools_.push(tool);
  compute_tool_positions();
  update_tools_index();
}

bool ToolsMenu::has_tools_to_select() const {
  for (ToolObject* t : tools_)
    if (t->is_selectable()) return true;
  return false;
}

void ToolsMenu::remove_tool(ToolObject* tool) {
  tool->set_selected(false);
  selected_ = previous_selected_ = -1;
  for (u32 i = 0; i < tools_.size(); ++i)
    if (tools_[i] == tool) {
      tools_.remove_at(i);
      removed_.push(tool);
      break;
    }
  compute_tool_positions();
  update_tools_index();
  Stage::current()->cursor().set_selected_tool(selected_tool());
}

ToolObject* ToolsMenu::selected_tool() const {
  return selected_ < 0 || selected_ >= (i32)tools_.size() ? nullptr : tools_[(u32)selected_];
}

void ToolsMenu::select_tool() {
  if (selected_ == previous_selected_) return;
  previous_selected_ = selected_;
  if (selected_ == -1) return;
  Stage& st = *Stage::current();
  if (st.state == Stage::StageState::Startup) st.startup_ended();
  tools_[(u32)selected_]->on_select();
  for (u32 t = 0; t < tools_.size(); ++t) {
    tools_[t]->set_selected((i32)t == selected_);
    if (tools_[t]->selected()) st.cursor().set_selected_tool(tools_[t]);
  }
}

void ToolsMenu::click_over_tool(Vector2 p) {
  for (u32 t = 0; t < tools_.size(); ++t)
    if (!tools_[t]->selected() && tools_[t]->is_selectable() && tools_[t]->selection_frame.contains(p)) {
      selected_ = (i32)t;
      select_tool();
    }
}

ToolObject* ToolsMenu::find(ToolObjectType type) const {
  for (ToolObject* t : tools_)
    if (t->type == type) return t;
  return nullptr;
}

bool ToolsMenu::allow_tool_pick_up(ToolObjectType type) const {
  return (i32)tools_.size() < settings().max_tools || find(type);
}

bool ToolsMenu::allow_add_tool_quantity(ToolObjectType type, i32 quantity) {
  ToolObject* tool = find(type);
  bool can_add = (i32)tools_.size() < settings().max_tools || tool;
  if (!can_add) return false;
  if (!tool) {
    const ToolObject* tmpl = Stage::current()->stage_data().tool(ToolObject::tool_type_to_string(type));
    tool = tmpl ? tmpl->clone() : nullptr;
    if (!tool) return false;
    tool->load_content();
    add_tool(tool);
  }
  tool->set_quantity(tool->quantity() + quantity);
  return true;
}

i32 ToolsMenu::total_tools() const {
  i32 q = 0;
  for (ToolObject* t : tools_) q += t->quantity();
  return q;
}

// --- FastForwardStrips -------------------------------------------------------------------------------

void FastForwardStrips::load_content(const BoundingSquare& area) {
  sprite_ = rm().sprite("spriteset/StageHUD/FastForward", CACHE_TEMPORARY);
  stage_right_ = area.right();
  f32 x = 0;
  for (i32 i = 0; i < VERTICAL_STRIP_COUNT; ++i) {
    x_[i] = x;
    rects_[i] = Rectangle((i32)x_[i], 0, sprite_ ? sprite_->frames[0].rect.width : 0, (i32)area.height());
    x += area.width() / VERTICAL_STRIP_COUNT;
  }
  blink_ = make_ref<ColorEffect>(Color::from_vector4(Vector4(1, 1, 1, 0.4f)), Color::from_vector4(Vector4(0.7f, 0.7f, 0.7f, 0.2f)), 0.1f, true);
}

void FastForwardStrips::update(const BrainGameTime& t) {
  if (!visible) return;
  blink_->update(t);
  for (i32 i = 0; i < VERTICAL_STRIP_COUNT; ++i) {
    x_[i] += STRIPS_SPEED * (f32)t.elapsed_real().milliseconds();
    rects_[i].x = (i32)x_[i];
    if (x_[i] > stage_right_) x_[i] = -10;
  }
}

void FastForwardStrips::draw(SpriteBatch& sb) {
  if (!visible || !sprite_) return;
  for (i32 i = 0; i < VERTICAL_STRIP_COUNT; ++i) sprite_->draw(sb, sprite_->frames[0].rect, rects_[i], blink_->current_color());
}

// --- StageHUD ----------------------------------------------------------------------------------------

StageHUD::StageHUD() = default;

StageHUD::~StageHUD() {
  clear_items();
  delete incoming_message_;
}

void StageHUD::clear_items() {
  for (HUDItem* i : info_items_) delete i;
  info_items_.clear();
  delete item_controls_;
  item_controls_ = nullptr;
  item_timer_ = nullptr;
}

void StageHUD::initialize() {
  clear_items();
  GoalType goal = Stage::current()->level_stage.goal;
  if (goal == GoalType::SnailDelivery || goal == GoalType::TimeAttack) info_items_.push(new HUDItemSnailsDelivered());
  else if (goal == GoalType::SnailKiller) info_items_.push(new HUDItemSnailsCounter());
  item_timer_ = new HUDItemTimer();
  info_items_.push(item_timer_);
  info_items_.push(new HUDItemGoal());
  info_items_.push(new HUDItemMissionStatus());
  Vector2 p(10.0f + services().screen_rectangle.x, 10.0f + services().screen_rectangle.y);
  for (HUDItem* i : info_items_) {
    i->initialize(p);
    if (i->auto_position) p = p + Vector2(i->width, 0);
  }
  item_controls_ = new HUDItemControls();
  item_controls_->initialize(Vector2());
  item_controls_->visible = false;
}

void StageHUD::load_content() {
  sprite_xbox_help_ = rm().sprite("spriteset/StageHUD", "ControllsHelp", CACHE_TEMPORARY);
  for (HUDItem* i : info_items_) i->load_content();
  tools_menu.load_content();
  stage_area = BoundingSquare(Vector2(), tools_menu.tools_area.left(), (f32)services().screen_height);
  delete incoming_message_;
  incoming_message_ = new IncomingMessage(stage_area);
  incoming_message_->load_content();
  item_controls_->load_content();
  ff_strips_.load_content(stage_area);
  item_controls_->stage_area_changed(stage_area);
  hud_center = Vector2((f32)(i32)(stage_area.left() + stage_area.width() / 2), (f32)(i32)(stage_area.top() + stage_area.height() / 2));
}

void StageHUD::update(const BrainGameTime& t) {
  for (HUDItem* i : info_items_) {
    i->handle_input(t);
    i->update(t);
  }
  tools_menu.update(t);
  update_incoming_message(t);
  if (item_controls_->visible) item_controls_->update(t);
  ff_strips_.update(t);
}

void StageHUD::update_incoming_message(const BrainGameTime& t) {
  if (incoming_message_ && incoming_message_->is_active()) incoming_message_->update(t);
}

void StageHUD::draw(SpriteBatch& sb) {
  if (incoming_message_ && incoming_message_->is_active()) incoming_message_->draw(sb);
  tools_menu.draw();
  for (HUDItem* i : info_items_) i->draw(sb);
  if (item_controls_->visible) item_controls_->draw(sb);
  ff_strips_.draw(sb);
}

void StageHUD::snails_stage_stats_changed() {
  for (HUDItem* i : info_items_) i->snails_stage_stats_changed();
}

void StageHUD::mission_state_changed() {
  for (HUDItem* i : info_items_) i->mission_state_changed();
  if (item_controls_) item_controls_->mission_state_changed();
}

void StageHUD::show_incoming_message(IncomingMessage::MessageType m) {
  if (incoming_message_ && !incoming_message_->is_active()) incoming_message_->show(m);
}

void StageHUD::on_stage_started() {
  if (incoming_message_) incoming_message_->hide();
  if (item_controls_) item_controls_->visible = true;
}

void StageHUD::time_warp_changed() {
  for (HUDItem* i : info_items_) i->time_warp_changed();
}

}  // namespace snails
