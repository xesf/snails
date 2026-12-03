#include "ui/screen.h"

#include "core/log.h"
#include "game_services.h"
#include "player/achievements.h"
#include "resources/resource_manager.h"
#include "settings.h"

namespace brain {

static InputBase::Config input_config() {
  InputBase::Config c;
  if (const BrainSettings* s = services().brain_settings) {
    c.use_mouse = s->use_mouse;
    c.use_keyboard = s->use_keyboard;
    c.use_gamepad = s->use_gamepad || s->live_input_switching;
    c.use_mouse = s->use_mouse || s->live_input_switching;
    c.use_touch = s->use_touch;
  }
  return c;
}

static SpriteBatchState screen_batch_state(BlendMode blend, StencilMode stencil = StencilMode::Disabled) {
  SpriteBatchState st;  // Begin(Immediate, blend, CurrentSampler, stencil, null, RenderEffect)
  st.sort = SpriteSortMode::Immediate;
  st.blend = blend;
  st.stencil = stencil;
  st.transform = services().render_transform;
  return st;
}

// --- Screen ----------------------------------------------------------------------------------------

Screen::~Screen() { delete input_; }

SpriteBatch& Screen::sprite_batch() const { return *services().sprite_batch; }

void Screen::initialize(ScreenNavigator* navigator) {
  navigator_ = navigator;
  delete input_;
  input_ = new InputBase(navigator->input_source());
  input_->initialize(input_config());
}

void Screen::load() {
  on_load();
  on_after_load();
}

void Screen::initialize_from_content() {
  if (name.empty() || !services().resources) return;
  const BrainSettings* st = services().brain_settings;
  String path = String::format("%s/%s", st ? st->navigator_content_folder.c_str() : "", name.c_str());
  screen_content_root_ = services().resources->record(path, CACHE_TEMPORARY);
}

void Screen::start() {
  starting = true;
  active_ = true;
  closed_ = false;
  skipped_ = false;
  started_ = true;
  on_start();
  on_after_start();
  starting = false;
}

void Screen::close() {
  closed_ = true;
  active_ = false;
  navigator_->pop_up_closed(this);
}

void Screen::navigate_to(StrView group, StrView screen) {
  active_ = false;
  navigator_->navigate_to(group, screen);
}
void Screen::navigate_to(StrView screen) {
  active_ = false;
  navigator_->navigate_to(screen);
}
void Screen::navigate_to(StrView screen, Ref<Transition> close, Ref<Transition> open) {
  active_ = false;
  navigator_->navigate_to(screen, close, open);
}
void Screen::navigate_to(StrView group, StrView screen, Ref<Transition> close, Ref<Transition> open) {
  active_ = false;
  navigator_->navigate_to(group, screen, close, open);
}
void Screen::pop_up(StrView screen, bool remain_active) {
  active_ = remain_active;
  navigator_->pop_up(screen);
}

void Screen::center_cursor() {
  Vector2 c((f32)(services().screen_width / 2), (f32)(services().screen_height / 2));
  input_->set_motion_position(c);
  if (services().cursor) services().cursor->position = c;
}

const Record* Screen::content_record(StrView path) const {
  if (!screen_content_root_) {
    BRAIN_LOG_ERROR("Screen.InitializeFromContent() not called for screen '%s'", id.c_str());
    return nullptr;
  }
  const Record* r = screen_content_root_->select_first(path);
  if (!r) BRAIN_LOG_ERROR("Screen content record with path [%.*s] not found", (int)path.len, path.ptr);
  return r;
}

const Record* Screen::content_record(StrView path, StrView field, StrView value) const {
  if (!screen_content_root_) {
    BRAIN_LOG_ERROR("Screen.InitializeFromContent() not called for screen '%s'", id.c_str());
    return nullptr;
  }
  Array<const Record*> found;
  screen_content_root_->select(path, found);
  for (const Record* r : found)
    if (r->field(field) && r->get_string(field) == value) return r;
  BRAIN_LOG_ERROR("Screen content record with path [%.*s] not found", (int)path.len, path.ptr);
  return nullptr;
}

// --- UIScreen --------------------------------------------------------------------------------------

UIScreen::UIScreen(ScreenNavigator* owner) : Screen(owner), controls_(this) {
  size = Size(pixels_to_units_x((f32)services().screen_width), pixels_to_units_y((f32)services().screen_height));
  cursor_mode = services().brain_settings ? services().brain_settings->menu_cursor_mode : CursorMode::Free;
  tmr_cursor_snap_ = make_ref<UITimer>(this, 225.0, false);
  tmr_cursor_snap_->on_timer.add(UIControl::UIEvent::Handler::bind<UIScreen, &UIScreen::on_snap_timer>(this));
  controls_.add(tmr_cursor_snap_);
}

UIScreen::~UIScreen() {
  focus_control_ = nullptr;
  controls_.clear();
}

bool UIScreen::cursor_inside() const {
  Size s = size_in_pixels();
  BoundingSquare bs(position_in_pixels(), s.width, s.height);
  return services().cursor && bs.contains(services().cursor->position);
}

void UIScreen::set_focus_control(UIControl* value) {
  if (focus_control_ == value) return;
  if (focus_control_ && (!value || focus_control_ != value->parent())) focus_control_->un_focus();
  UIControl* prev = focus_control_;
  focus_control_ = value;
  if (focus_control_ && (!prev || focus_control_ != prev->parent())) focus_control_->focus();
}

bool UIScreen::has_focus() const { return navigator_->active_screen() == this; }

bool UIScreen::is_fullscreen() const {
  Vector2 p = position_in_pixels();
  Size s = size_in_pixels();
  if (p.x != 0 && p.y != 0) return false;
  if (s.width != (f32)services().screen_width && s.height != (f32)services().screen_height) return false;
  return true;
}

Vector2 UIScreen::center_in_pixels() const {
  Size s = size_in_pixels();
  return position_in_pixels() + Vector2(s.width / 2, s.height / 2);
}

void UIScreen::load() {
  loading_ = true;
  on_load();
  for (Ref<UIControl>& c : controls_.snapshot()) c->internal_load();
  loading_ = false;
}

const Field* UIScreen::content_field(StrView name) const {
  if (!screen_content_root_) return nullptr;
  StrView mode = services().brain_settings ? services().brain_settings->presentation_mode.view() : StrView();
  const Field* out = nullptr;  // <Properties presentationMode=""> first, then the current mode's
  for (int pass = 0; pass < 2; ++pass)
    for (const Record& p : screen_content_root_->children) {
      if (p.name != StrView("Properties") || !p.field("presentationMode")) continue;
      String pm = p.get_string("presentationMode");
      if ((pass == 0 && pm.empty()) || (pass == 1 && !mode.empty() && pm == mode))
        if (const Field* f = p.field(name)) out = f;
    }
  return out;
}

Color UIScreen::content_color(StrView name, Color def) const {
  Color c;
  const Field* f = content_field(name);
  return f && legacy::to_color(f->value, c) ? c : def;
}

f32 UIScreen::content_float(StrView name, f32 def) const {
  f32 v;
  const Field* f = content_field(name);
  return f && legacy::to_float(f->value, v) ? v : def;
}

Vector2 UIScreen::content_vector2(StrView name, Vector2 def) const {
  Vector2 v;
  const Field* f = content_field(name);
  return f && legacy::to_vector2(f->value, v) ? v : def;
}

void UIScreen::initialize_from_content() {
  Screen::initialize_from_content();
  if (screen_content_root_) {
    blend_color_ = content_color("blendColor", blend_color_);
    invoke_initialize_from_content();
    controls_content_root = screen_content_root_->select_first("Controls");
  }
  for (Ref<UIControl>& c : controls_.snapshot()) c->initialize_from_content();
  on_after_initialize_from_content(nullptr);
  for (Ref<UIControl>& c : controls_.snapshot()) c->internal_after_initialize_from_content();
}

void UIScreen::start() {
  Screen::start();
  for (Ref<UIControl>& c : controls_.snapshot()) c->internal_on_screen_start();
}

void UIScreen::update(const BrainGameTime& t) {
  if (closed()) return;
  if (cursor_enabled && accept_controller_input_) {
    if (input_->has(InputBase::Accept)) on_accept(nullptr);
    if (input_->has(InputBase::Back)) on_back(nullptr);
    if (input_->has(InputBase::Cancel)) on_cancel(nullptr);
    if (cursor_mode == CursorMode::SnapToControl) check_control_snap();
  }
  for (Ref<UIControl>& c : controls_.snapshot()) {
    c->internal_update(t);
    if (closed()) return;
  }
  set_focus_control(get_focus_control(this));
  on_update(t);
}

void UIScreen::internal_language_changed() {
  for (Ref<UIControl>& c : controls_.snapshot()) c->internal_language_changed();
  Screen::internal_language_changed();
}

void UIScreen::internal_gameplay_mode_changed() {
  for (Ref<UIControl>& c : controls_.snapshot()) c->internal_gameplay_mode_changed();
  Screen::internal_gameplay_mode_changed();
}

void UIScreen::begin_draw(BlendMode blend) {
  last_blend_ = blend;
  sprite_batch().begin(screen_batch_state(blend, mask ? StencilMode::Equal : StencilMode::Disabled));
}

void UIScreen::end_draw() { sprite_batch().end(); }

Vector2 UIScreen::native_resolution(Vector2 v) const { return Vector2(native_resolution_x(v.x), native_resolution_y(v.y)); }
Size UIScreen::native_resolution(Size s) const { return Size(native_resolution_x(s.width), native_resolution_y(s.height)); }
f32 UIScreen::from_native_resolution_x(f32 v) const { return brain::from_native_resolution_x(v); }
f32 UIScreen::from_native_resolution_y(f32 v) const { return brain::from_native_resolution_y(v); }

void UIScreen::draw() {
  if (background_color != Color::transparent() || background_image) {
    begin_draw(background_color != Color::transparent() && background_color.a != 255 ? BlendMode::AlphaBlend
                                                                                     : BlendMode::Opaque);
    Vector2 p = position_in_pixels();
    Size s = size_in_pixels();
    if (background_color != Color::transparent())
      sprite_batch().draw(services().rect_texture, Rectangle((i32)p.x, (i32)p.y, (i32)s.width, (i32)s.height),
                          nullptr, background_color);
    if (background_image) {
      if (background_image_mode == ScreenBackgroundImageMode::Normal)
        background_image->draw_no_round(sprite_batch(), p, 0, 0, SPRITE_NONE, background_image_blend_color, 1);
      else
        background_image->draw(sprite_batch(), services().screen_rectangle, 0, background_image_blend_color);
    }
    end_draw();
  }
  begin_draw(BlendMode::AlphaBlend);
  on_before_controls_draw(nullptr);
  draw_controls();
  on_draw();
  end_draw();
}

void UIScreen::draw_controls() {
  for (Ref<UIControl>& c : controls_.snapshot()) c->internal_draw();
}

void UIScreen::check_control_snap() {
  if (!snap_input_time_elapsed_) return;
  Vector2 dir;
  InputBase& in = *input_;
  if (in.has(InputBase::CursorRight) && (cursor_snap_directions & snap::Right)) dir = Vector2(1, 0);
  else if (in.has(InputBase::CursorDown) && (cursor_snap_directions & snap::Down)) dir = Vector2(0, -1);
  else if (in.has(InputBase::CursorLeft) && (cursor_snap_directions & snap::Left)) dir = Vector2(-1, 0);
  else if (in.has(InputBase::CursorUp) && (cursor_snap_directions & snap::Up)) dir = Vector2(0, 1);
  else if (in.motion_position != Vector2() && !services().settings.use_mouse) {  // the stick, in gamepad mode
    dir = in.motion_position;
    if (dir.x > dir.y && dir.x > 0 && !(cursor_snap_directions & snap::Right)) dir = Vector2();
    if (dir.x > dir.y && dir.x < 0 && !(cursor_snap_directions & snap::Left)) dir = Vector2();
    if (dir.x < dir.y && dir.y > 0 && !(cursor_snap_directions & snap::Down)) dir = Vector2();
    if (dir.x < dir.y && dir.y < 0 && !(cursor_snap_directions & snap::Up)) dir = Vector2();
  }
  if (dir != Vector2()) {
    if (UIControl* c = find_control_to_snap(dir)) {
      set_focus_control(c);
      tmr_cursor_snap_->enabled = true;
      snap_input_time_elapsed_ = false;
    } else if (static u32 logged = 0; logged < 12) {
      ++logged;  // (a held d-pad repeats every frame)
      // No control in that direction: say what was there, so a control the pad cannot reach can be explained.
      Vector2 cur = services().cursor ? services().cursor->position : Vector2();
      BRAIN_LOG_INFO("snap: nothing %s of (%d,%d), focus '%s'", dir.x > 0 ? "right" : dir.x < 0 ? "left" : dir.y > 0 ? "up" : "down",
                     (i32)cur.x, (i32)cur.y, focus_control_ ? focus_control_->name.c_str() : "none");
      log_snap_candidates(controls_, 0);
    }
  }
}

void UIScreen::log_snap_candidates(ControlCollection& controls, i32 depth) {
  for (Ref<UIControl>& c : controls.snapshot()) {
    if (c->visible() && c->accept_controller_input() && !c->any_child_allows_focus()) {
      Vector2 p = c->center_in_pixels();
      BRAIN_LOG_INFO("snap:   '%s' at (%d,%d) can_focus=%d stop=%d%s", c->name.c_str(), (i32)p.x, (i32)p.y, c->can_focus() ? 1 : 0,
                     c->cursor_stop ? 1 : 0, c.get() == focus_control_ ? " (focused)" : "");
    }
    if (depth < 6) log_snap_candidates(c->controls(), depth + 1);
  }
}

UIControl* UIScreen::find_control_to_snap(Vector2 dir) {
  f32 near = 999999.0f;
  Vector2 cursor = services().cursor ? services().cursor->position : Vector2();
  return find_control_to_snap(cursor, controls_, dir, near);
}

UIControl* UIScreen::find_control_to_snap(Vector2 pos, ControlCollection& controls, Vector2 dir, f32& near) {
  Vector2 ray = pos + Vector2(dir.y, dir.x);  // as in the original: x and y swapped
  UIControl* nearest = nullptr;
  for (Ref<UIControl>& c : controls.snapshot()) {
    if (c.get() != focus_control_ && c->can_focus() && !c->any_child_allows_focus()) {
      BoundingSquare b = c->bounding_box();
      f32 c1 = mathematics::classify_point_in_ray(b.upper_left, pos, ray);
      f32 c2 = mathematics::classify_point_in_ray(b.upper_right, pos, ray);
      f32 c3 = mathematics::classify_point_in_ray(b.lower_left, pos, ray);
      f32 c4 = mathematics::classify_point_in_ray(b.lower_right, pos, ray);
      if (c1 < 0 && c2 < 0 && c3 < 0 && c4 < 0) {
        f32 len = (pos - c->center_in_pixels()).length();
        if (len < near && c->cursor_stop) {
          near = len;
          nearest = c.get();
        }
      }
    }
    if (c->can_focus())
      if (UIControl* inner = find_control_to_snap(pos, c->controls(), dir, near)) nearest = inner;
  }
  return nearest;
}

UIControl* UIScreen::get_focus_control(UIParent* control) {
  if (is_cursor_captured()) return focus_control_;
  if (!input_->is_motion_pointer_down()) return nullptr;
  if (control->cursor_inside() || control->can_focus()) {
    ControlCollection& cc = control->controls();
    for (i32 i = (i32)cc.count() - 1; i >= 0; --i) {
      UIControl* c = cc[(u32)i];
      if (c->check_cursor_inside() && c->can_focus()) {
        if (UIControl* child = get_focus_control(c)) return child;
        return c;
      }
    }
    return control->as_control();
  }
  return nullptr;
}

void UIScreen::on_snap_timer(UIControl*) { snap_input_time_elapsed_ = true; }

// --- ScreensData, global cache -----------------------------------------------------------------------

void ScreensData::init_from_record(const Record& r) {
  startup_group = r.get_string("StartupGroup");
  startup_screen = r.get_string("StartupScreen");
  groups.clear();
  for (const Record& g : r.children) {
    if (g.name != StrView("ScreenGroup")) continue;
    Group& grp = groups.push();
    grp.id = g.get_string("Id");
    for (const Record& s : g.children) {
      if (s.name != StrView("Screen")) continue;
      ScreenData& sd = grp.screens.push();
      sd.screen_id = s.get_string("Type");
      sd.skip_time = s.get_float("SkipTime");
    }
  }
}

const ScreensData::Group* ScreensData::group(StrView id) const {
  for (const Group& g : groups)
    if (g.id == id) return &g;
  return nullptr;
}

const ScreenGlobalCache::Value* ScreenGlobalCache::find(StrView key) const {
  for (const Item& it : items_)
    if (it.key == key) return &it.value;
  return nullptr;
}

ScreenGlobalCache::Value& ScreenGlobalCache::slot(StrView key) {
  for (Item& it : items_)
    if (it.key == key) return it.value;
  Item& it = items_.push();
  it.key = key;
  return it.value;
}

void ScreenGlobalCache::set_int(StrView k, i64 v) { Value& s = slot(k); s = Value(); s.type = Value::Type::Int; s.i = v; }
void ScreenGlobalCache::set_bool(StrView k, bool v) { Value& s = slot(k); s = Value(); s.type = Value::Type::Bool; s.b = v; }
void ScreenGlobalCache::set_string(StrView k, StrView v) { Value& s = slot(k); s = Value(); s.type = Value::Type::String; s.s = v; }
void ScreenGlobalCache::set_object(StrView k, Ref<RefCounted> v) { Value& s = slot(k); s = Value(); s.type = Value::Type::Object; s.object = v; }

void ScreenGlobalCache::set_vector2(StrView k, Vector2 v) { Value& s = slot(k); s = Value(); s.type = Value::Type::Vector2; s.v = v; }

void ScreenGlobalCache::remove(StrView key) {
  for (u32 i = 0; i < items_.size(); ++i)
    if (items_[i].key == key) {
      for (u32 k = i; k + 1 < items_.size(); ++k) items_[k] = move(items_[k + 1]);
      items_.pop();
      return;
    }
}

i64 ScreenGlobalCache::get_int(StrView k, i64 def) const { const Value* v = find(k); return v && v->type == Value::Type::Int ? v->i : def; }
bool ScreenGlobalCache::get_bool(StrView k, bool def) const { const Value* v = find(k); return v && v->type == Value::Type::Bool ? v->b : def; }
String ScreenGlobalCache::get_string(StrView k, StrView def) const {
  const Value* v = find(k);
  return v && v->type == Value::Type::String ? v->s : String(def);
}
RefCounted* ScreenGlobalCache::get_object(StrView k) const {
  const Value* v = find(k);
  return v && v->type == Value::Type::Object ? v->object.get() : nullptr;
}

Vector2 ScreenGlobalCache::get_vector2(StrView k, Vector2 def) const {
  const Value* v = find(k);
  return v && v->type == Value::Type::Vector2 ? v->v : def;
}

// --- Cursors ---------------------------------------------------------------------------------------

void Cursor::update(const BrainGameTime&) {
  const BrainSettings* st = services().brain_settings;
  ScreenNavigator* nav = services().navigator;
  if (!st || !nav) return;
  // With a pad and a touch screen together (Vita, Steam Deck), a touch panel without a finger reads as (0, 0): that
  // must not pull the cursor, which the pad moves by snapping to controls.
  // In pad mode motion_position is the stick when no finger is down, so only a real touch moves the cursor.
  Vector2 touch = nav->input().motion_position;
  if (st->use_touch && !(st->gamepad_mode() && !nav->input().touch_positioned)) position = touch;
  if (st->use_mouse) {
    Screen* active = nav->active_screen();
    UIScreen* s = active ? active->as_ui_screen() : nullptr;
    if (s && s->cursor_mode != CursorMode::SnapToControl) position = nav->input().motion_position;
  }
}

void SoftwareCursor::set_cursor(i32 id) {
  for (u32 i = 0; i < ids_.size(); ++i)
    if (ids_[i] == id) {
      cursor_sprite_ = sprites_[i];
      return;
    }
  BRAIN_LOG_ERROR("Cursor not loaded [%d]", id);
}

void SoftwareCursor::load_cursor(StrView resource, i32 id) {
  for (i32 existing : ids_)
    if (existing == id) return;
  if (!services().resources) return;
  ids_.push(id);
  sprites_.push(services().resources->sprite(resource, CACHE_STATIC));
}

void SoftwareCursor::draw(SpriteBatch& sb) {
  if (!visible() || !cursor_sprite_) return;
  sb.begin(screen_batch_state(BlendMode::AlphaBlend));
  cursor_sprite_->draw(sb, position, 0);
  sb.end();
}

// --- Transitions -----------------------------------------------------------------------------------

// new Color(R, G, B, float alpha) resolves to XNA's all-float constructor: byte channels clamp to 1.0.
static Color color_with_float_alpha(Color c, f32 alpha) {
  return Color::from_vector4(Vector4((f32)c.r, (f32)c.g, (f32)c.b, alpha));
}

static void fill_screen(Color c) {
  SpriteBatch& sb = *services().sprite_batch;
  sb.begin(screen_batch_state(BlendMode::AlphaBlend));  // a null BlendState is AlphaBlend
  sb.draw(services().rect_texture, Rectangle(0, 0, services().screen_width, services().screen_height), nullptr, c);
  sb.end();
}

void FadeInTransition::initialize() {
  Transition::initialize();
  alpha_ = alpha_max;
}

void FadeInTransition::update(const BrainGameTime& t) {
  if (ended_) return;
  alpha_ -= speed_ * (f32)t.elapsed_real().total_ms();
  if (alpha_ < alpha_min) {
    alpha_ = alpha_min;
    ended_ = true;
  }
}

void FadeInTransition::draw() { fill_screen(color_with_float_alpha(color_, alpha_)); }

void FadeOutTransition::initialize() {
  Transition::initialize();
  alpha_ = alpha_min;
}

void FadeOutTransition::update(const BrainGameTime& t) {
  if (ended_) return;
  alpha_ += speed_ * (f32)t.elapsed_real().total_ms();
  if (alpha_ > alpha_max) {
    alpha_ = alpha_max;
    ended_ = true;
  }
}

void FadeOutTransition::draw() { fill_screen(color_with_float_alpha(color_, alpha_)); }

GrayoutTransition::GrayoutTransition(UIScreen* screen, bool, i32 iterations, f64 iteration_time)
    : screen_(screen), draw_rect_(0, 0, services().screen_width, services().screen_height), iterations_(iterations),
      iteration_time_(iteration_time) {
  reset();
}

void GrayoutTransition::reset() {
  Transition::reset();
  alpha_ = 1;
  ended = false;
  time_ = 0;
  fading_out_ = false;
  strength_counter_ = 0;
}

void GrayoutTransition::update(const BrainGameTime& t) {
  if (ended) {
    if (fading_out_) {
      alpha_ -= 0.01f * (f32)t.elapsed_real().total_ms();
      if (alpha_ < 0) {
        fading_out_ = false;
        is_transition_out = true;
        invoke_transition_ended();
      }
    }
    return;
  }
  time_ += (f32)t.elapsed_real().total_ms();
  if (time_ > iteration_time_) {
    strength_counter_++;
    time_ = 0;
    if (strength_counter_ > iterations_) {
      ended = true;
      is_transition_out = false;
      invoke_transition_ended();
    }
  }
}

void GrayoutTransition::draw() {
  SpriteBatch& sb = screen_->sprite_batch();
  services().device->set_viewport(services().viewport);
  sb.begin(screen_batch_state(BlendMode::AlphaBlend));
  sb.draw(texture_to_blur, draw_rect_, nullptr, Color::from_vector4(Vector4(alpha_, alpha_, alpha_, alpha_)));
  sb.end();
  if (background_color != Color::transparent() && background_color.a != 255) {
    sb.begin(screen_batch_state(BlendMode::AlphaBlend));
    sb.draw(services().rect_texture, draw_rect_, nullptr, background_color);
    sb.end();
  }
}

BlurTransition::BlurTransition(UIScreen* screen, bool is_gray, i32 iterations, f64 iteration_time)
    : screen_(screen), is_gray_(is_gray), draw_rect_(0, 0, services().screen_width, services().screen_height),
      iterations_(iterations), iteration_time_(iteration_time) {
  reset();
}

BlurTransition::~BlurTransition() {
  if (blur_ready_ && services().device) blur_.release(*services().device);
}

void BlurTransition::load_content() {
  if (!blur_ready_ && services().device) {
    blur_.init(*services().device, (u32)services().screen_width, (u32)services().screen_height, is_gray_);
    blur_ready_ = true;
  }
}

void BlurTransition::reset() {
  Transition::reset();
  load_content();
  alpha_ = 1;
  ended = false;
  time_ = 0;
  fading_out_ = false;
  strength_counter_ = 0;
}

TextureId BlurTransition::blur_once(TextureId src) {
  // GaussianBlur.Draw(texture) also cleared and drew the result to the backbuffer from Update; the
  // navigator clears the backbuffer before drawing, so only the blurred texture matters.
  if (!blur_ready_) return src;
  return blur_.perform(*services().device, *services().sprite_batch, src, services().current_target);
}

void BlurTransition::update(const BrainGameTime& t) {
  if (ended) {
    if (fading_out_) {
      alpha_ -= 0.01f * (f32)t.elapsed_real().total_ms();
      if (alpha_ < 0) {
        fading_out_ = false;
        is_transition_out = true;
        invoke_transition_ended();
      }
    }
    return;
  }
  time_ += (f32)t.elapsed_real().total_ms();
  if (time_ > iteration_time_) {
    strength_counter_++;
    time_ = 0;
    if (strength_counter_ > iterations_) {
      ended = true;
      is_transition_out = false;
      invoke_transition_ended();
    } else if (texture_to_blur) {
      texture_to_blur = blur_once(texture_to_blur);
    }
  }
}

void BlurTransition::draw() {
  SpriteBatch& sb = screen_->sprite_batch();
  services().device->set_viewport(services().viewport);
  sb.begin(screen_batch_state(BlendMode::AlphaBlend));
  sb.draw(texture_to_blur, draw_rect_, nullptr, Color::from_vector4(Vector4(alpha_, alpha_, alpha_, alpha_)));
  sb.end();
}

void BlurTransition::perform_blur() {
  for (i32 i = 0; i < iterations_; ++i) texture_to_blur = blur_once(texture_to_blur);
  ended = true;
}

// --- ScreenNavigator -------------------------------------------------------------------------------

ScreenNavigator::ScreenNavigator(InputSource& input, ScreenFactory factory) : input_source_(input), factory_(factory) {
  input_ = new InputBase(input);
  input_->initialize(input_config());
}

ScreenNavigator::~ScreenNavigator() {
  for (Ref<Screen>& s : screens_) s->on_unload();
  active_screens_.clear();
  screens_.clear();
  delete input_;
}

Screen* ScreenNavigator::active_screen() const {
  return active_screens_.empty() ? nullptr : active_screens_.back();
}

bool ScreenNavigator::load_content(ResourceManager& rm) {
  const BrainSettings* st = services().brain_settings;
  if (!st || st->navigator_content_id.empty() || st->navigator_content_folder.empty()) {
    BRAIN_LOG_ERROR("Error loading Navigator data: NavigatorContentId/NavigatorContentFolder not set");
    return false;
  }
  String path = String::format("%s/%s", st->navigator_content_folder.c_str(), st->navigator_content_id.c_str());
  const Record* r = rm.record(path, CACHE_STATIC);
  if (!r) return false;
  screens_data_.init_from_record(*r);
  return true;
}

void ScreenNavigator::load_group(StrView group) {
  unload_current_group();
  const ScreensData::Group* g = screens_data_.group(group);
  if (!g) {
    BRAIN_LOG_ERROR("screen group '%.*s' not found", (int)group.len, group.ptr);
    return;
  }
  String missing;  // one line for the whole group, not one error per screen
  for (const ScreensData::ScreenData& sd : g->screens) {
    Screen* s = factory_ ? factory_(this, sd.screen_id) : nullptr;
    if (!s) {
      if (!missing.empty()) missing.append(", ");
      missing.append(sd.screen_id.view());
      continue;
    }
    Ref<Screen> screen(s);
    screen->id = sd.screen_id;
    screen->skip_time_ = sd.skip_time;
    screen->initialize(this);
    screen->load();
    screen->initialize_from_content();
    screens_.push(screen);
  }
  if (!missing.empty())
    BRAIN_LOG_INFO("screens not available yet (the factory returned none): %s", missing.c_str());
  current_group_ = group;
  has_group_ = true;
}

void ScreenNavigator::unload_current_group() {
  if (!has_group_) return;
  for (Ref<Screen>& s : screens_) s->on_unload();
  active_screens_.clear();
  screens_.clear();
  if (services().resources) services().resources->unload(CACHE_TEMPORARY);
  has_group_ = false;
  current_group_ = String();
}

void ScreenNavigator::navigate_to_startup() { navigate_to(screens_data_.startup_group, screens_data_.startup_screen); }
void ScreenNavigator::navigate_to(StrView screen) { navigate_to(current_group_, screen); }
void ScreenNavigator::navigate_to(StrView screen, Ref<Transition> close, Ref<Transition> open) {
  navigate_to(current_group_, screen, close, open);
}

void ScreenNavigator::navigate_to(StrView group, StrView screen, Ref<Transition> close, Ref<Transition> open) {
  if (close) queued_.push(Action{ActionType::CloseTransition, String(screen), String(), close, true});
  queued_.push(Action{ActionType::GroupLoad, String(screen), String(group), Ref<Transition>(), true});
  queued_.push(Action{ActionType::NavigateTo, String(screen), String(group), Ref<Transition>(), false});
  if (open) queued_.push(Action{ActionType::OpenTransition, String(screen), String(), open, true});
  queued_.push(Action{ActionType::RemoveTransition, String(screen), String(), open, false});
}

void ScreenNavigator::navigate_to(StrView group, StrView screen) {
  queued_.push(Action{ActionType::GroupLoad, String(screen), String(group), Ref<Transition>(), true});
  queued_.push(Action{ActionType::NavigateTo, String(screen), String(group), Ref<Transition>(), false});
}

void ScreenNavigator::pop_up(StrView screen) {
  queued_.push(Action{ActionType::PopUp, String(screen), String(), Ref<Transition>(), true});
}

void ScreenNavigator::process_queued_actions(BrainGameTime& t) {
  for (Ref<Screen>& s : screens_)
    if (s->closed_)
      for (u32 i = 0; i < active_screens_.size(); ++i)
        if (active_screens_[i] == s.get()) {
          for (u32 k = i; k + 1 < active_screens_.size(); ++k) active_screens_[k] = active_screens_[k + 1];
          active_screens_.pop();
          s->on_close();
          break;
        }
  // Synchronous actions end the pass; the next one runs on a later update.
  while (!queued_.empty()) {
    Action a = queued_[0];
    for (u32 k = 0; k + 1 < queued_.size(); ++k) queued_[k] = queued_[k + 1];
    queued_.pop();
    process_action(a, t);
    if (a.synchronous) break;
  }
}

Screen* ScreenNavigator::find_screen(StrView id) const {
  for (const Ref<Screen>& s : screens_)
    if (s->id == id) return s.get();
  return nullptr;
}

void ScreenNavigator::pop_up_closed(Screen* popup) {
  for (u32 i = 0; i < active_screens_.size(); ++i)
    if (active_screens_[i] == popup) {
      if (i >= 1) {
        active_screens_[i - 1]->active_ = true;
        active_screens_[i - 1]->invoke_popup_closed();
      }
      return;
    }
}

void ScreenNavigator::send_screen_mode_changed_to_screens() {
  for (Screen* s : active_screens_)
    if (s->active_) s->screen_mode_changed();
}

void ScreenNavigator::language_changed() {
  for (Ref<Screen>& s : screens_) s->internal_language_changed();
}

void ScreenNavigator::gameplay_mode_changed() {
  for (Ref<Screen>& s : screens_) s->internal_gameplay_mode_changed();
}

void ScreenNavigator::game_window_activated() {
  for (Screen* s : active_screens_)
    if (s->active_) s->game_got_focus();
}

void ScreenNavigator::input_mode_changed() {
  const BrainSettings* st = services().brain_settings;
  if (!st) return;
  for (Ref<Screen>& s : screens_)
    if (UIScreen* ui = s->as_ui_screen()) ui->cursor_mode = st->menu_cursor_mode;
}

void ScreenNavigator::game_window_deactivated() {
  for (Screen* s : active_screens_)
    if (s->active_) s->game_lost_focus();
}

void ScreenNavigator::update(BrainGameTime& t) {
  if (!enabled_) return;
  if (services().game_active) {
    input_->update(t);
    if (services().cursor) services().cursor->update(t);
  }
  const BrainSettings* st = services().brain_settings;
  AchievementsManager* am = services().achievements;
  if (st && st->use_achievements && am && am->has_achievements_in_queue()) am->update(t);
  if (transition_) {
    Ref<Transition> tr = transition_;
    tr->update(t);
    if (tr->ended_) {
      if (last_screen_idx() >= 0 && transition_is_open_) active_screens_.back()->launch_on_open_transition_ended();
      process_queued_actions(t);
    }
    return;
  }
  process_queued_actions(t);
  if (last_screen_idx() < 0) return;
  if (services().game_active) active_screens_.back()->input_->update(t);
  Array<Screen*> screens = active_screens_;  // screens may navigate while updating
  for (Screen* s : screens) {
    if (!s->active_) continue;
    if (!s->skipped_ && s->skip_time_ != 0) {
      s->elapsed_time_ += (f32)t.elapsed_game().total_ms();
      if (s->elapsed_time_ >= s->skip_time_) {
        s->elapsed_time_ = 0;
        s->skipped_ = true;
      }
    }
    t.set_multiplier(s->time_multiplier);
    services().game_time_multiplier = t.multiplier();
    s->update(t);
    s->input_->reset();
  }
}

void ScreenNavigator::process_action(Action& a, BrainGameTime& t) {
  switch (a.type) {
    case ActionType::PopUp: {
      Screen* p = find_screen(a.screen_id);
      if (!p) {
        BRAIN_LOG_WARN("screen %s is not available yet", a.screen_id.c_str());
        return;
      }
      p->started_ = false;
      p->active_ = true;
      if (!active_screens_.empty()) active_screens_.back()->active_ = false;
      active_screens_.push(p);
      p->input_->reset();
      p->start();
      break;
    }
    case ActionType::GroupLoad:
      if (!has_group_ || a.group != current_group_.view()) load_group(a.group);
      break;
    case ActionType::NavigateTo: {
      Screen* s = find_screen(a.screen_id);
      if (!s) {
        BRAIN_LOG_WARN("screen %s is not available yet", a.screen_id.c_str());
        return;
      }
      if (Screen* cur = active_screen()) cur->on_close();
      active_screens_.clear();
      active_screens_.push(s);
      s->start();
      s->update(t);
      break;
    }
    case ActionType::OpenTransition:
      transition_ = a.transition;
      transition_->initialize();
      transition_is_open_ = true;
      transition_->on_start();
      break;
    case ActionType::CloseTransition:
      transition_ = a.transition;
      transition_->initialize();
      transition_is_open_ = false;
      transition_->on_start();
      break;
    case ActionType::RemoveTransition:
      transition_ = Ref<Transition>();
      break;
    case ActionType::Close:
      break;
  }
}

bool ScreenNavigator::is_screen_active_below(const Screen* s) const {
  for (Screen* a : active_screens_) {
    if (a == s) return false;
    if (a->started_) return true;
  }
  return false;
}

void ScreenNavigator::draw() {
  if (!draw_enabled || !enabled_) return;
  GfxDevice& dev = *services().device;
  dev.clear(services().clear_color, true, false, 0);  // BrainGame.ClearColor
  for (Screen* s : active_screens_)
    if (s->started_) s->draw();
  if (transition_) transition_->draw();
  const BrainSettings* st = services().brain_settings;
  AchievementsManager* am = services().achievements;
  SpriteBatch& sb = *services().sprite_batch;
  if (st && st->use_achievements && am && am->has_achievements_in_queue()) {
    sb.begin(screen_batch_state(BlendMode::AlphaBlend));
    am->draw(sb);
    sb.end();
  }
  if (services().cursor && services().cursor->visible()) services().cursor->draw(sb);
}

}  // namespace brain
