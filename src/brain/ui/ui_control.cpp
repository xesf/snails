#include "ui/ui_control.h"

#include "game_services.h"
#include "localization/language_manager.h"
#include "resources/resource_manager.h"
#include "settings.h"
#include "ui/screen.h"

namespace brain {

f32 units_to_pixels_x(f32 v) { return v * (f32)services().screen_width / (f32)MAX_SCREEN_UNITS; }
f32 units_to_pixels_y(f32 v) { return v * (f32)services().screen_height / (f32)MAX_SCREEN_UNITS; }
f32 pixels_to_units_x(f32 v) { return v * (f32)MAX_SCREEN_UNITS / (f32)services().screen_width; }
f32 pixels_to_units_y(f32 v) { return v * (f32)MAX_SCREEN_UNITS / (f32)services().screen_height; }

static f32 native_w() {
  const BrainSettings* st = services().brain_settings;
  return st && st->native_screen_width ? (f32)st->native_screen_width : (f32)services().screen_width;
}
static f32 native_h() {
  const BrainSettings* st = services().brain_settings;
  return st && st->native_screen_height ? (f32)st->native_screen_height : (f32)services().screen_height;
}
f32 native_resolution_x(f32 v) { return v * native_w() / (f32)services().screen_width; }
f32 native_resolution_y(f32 v) { return v * native_h() / (f32)services().screen_height; }
f32 from_native_resolution_x(f32 v) { return v * (f32)services().screen_width / native_w(); }
f32 from_native_resolution_y(f32 v) { return v * (f32)services().screen_height / native_h(); }

// --- ControlCollection ---------------------------------------------------------------------------

void ControlCollection::add(Ref<UIControl> c) {
  if (!c) return;
  if (UIControl* owner = owner_->as_control())
    if (!owner->invoke_on_before_control_added(c.get())) return;
  c->set_parent(owner_);
  items_.push(move(c));
}

void ControlCollection::remove(UIControl* c) {
  if (!c) return;
  for (u32 i = 0; i < items_.size(); ++i)
    if (items_[i].get() == c) {
      remove_at(i);
      return;
    }
}

void ControlCollection::remove_at(u32 idx) {
  Ref<UIControl> c = items_[idx];
  for (u32 k = idx; k + 1 < items_.size(); ++k) items_[k] = items_[k + 1];
  items_.pop();
  c->set_parent(nullptr);
}

void ControlCollection::insert(u32 idx, Ref<UIControl> c) {
  if (!c) return;
  items_.push(Ref<UIControl>());
  for (u32 k = items_.size() - 1; k > idx; --k) items_[k] = items_[k - 1];
  c->set_parent(owner_);
  items_[idx] = move(c);
}

void ControlCollection::clear() {
  for (Ref<UIControl>& c : items_) c->set_parent(nullptr);
  items_.clear();
}

bool ControlCollection::contains(const UIControl* c) const {
  for (const Ref<UIControl>& x : items_)
    if (x.get() == c) return true;
  return false;
}

// --- Margin --------------------------------------------------------------------------------------

#define MARGIN_SETTER(name, field) \
  void Margin::name(f32 v) {       \
    if (field != v) {              \
      field = v;                   \
      owner_->margin_changed();    \
    }                              \
  }
MARGIN_SETTER(set_left, left_)
MARGIN_SETTER(set_top, top_)
MARGIN_SETTER(set_right, right_)
MARGIN_SETTER(set_bottom, bottom_)
#undef MARGIN_SETTER

// --- UIControl -----------------------------------------------------------------------------------

UIControl::UIControl(UIScreen* owner) : screen_owner(owner), margins(this), controls_(this) {
  size_ = Size(1000, 1000);
  shadow_color = Color::from_vector4(Vector4(0, 0, 0, 0.3f));
}

UIControl::~UIControl() {
  if (screen_owner && screen_owner->focus_control() == this) screen_owner->set_focus_control(nullptr);
  if (current_effect_) current_effect_->on_end = Delegate<void(void*)>();
  if (on_accept_effect) on_accept_effect->on_end = Delegate<void(void*)>();
}

SpriteBatch& UIControl::sprite_batch() const { return screen_owner->sprite_batch(); }

void UIControl::set_parent(UIParent* p) {
  if (parent_ != p) {
    parent_ = p;
    parent_changed();
  }
}

void UIControl::set_position(Vector2 p) {
  if (position_ != p) {
    position_ = p;
    need_update_layout_ = true;
  }
}

void UIControl::set_client_rect(const Rectangle& r) {
  client_rect_ = r;
  Vector2 pos = units_to_pixels(Vector2((f32)r.x, (f32)r.y));
  Vector2 sz = units_to_pixels(Vector2((f32)r.width, (f32)r.height));
  client_rect_in_pixels_ = Rectangle((i32)pos.x, (i32)pos.y, (i32)sz.x, (i32)sz.y);
}

bool UIControl::accept_controller_input() const {
  if (parent_) {
    if (parent_->accept_controller_input()) return accept_controller_input_;
    return parent_->accept_controller_input();
  }
  return accept_controller_input_;
}

bool UIControl::can_focus() const {
  if (screen_owner->is_cursor_captured() && screen_owner->cursor_capture_control != this) return false;
  return visible() && enabled && accept_controller_input() && active();
}

bool UIControl::has_focus() const { return screen_owner && screen_owner->focus_control() == this; }

void UIControl::set_parent_alignment(AlignModes a) {
  if (parent_alignment_ != a) {
    parent_alignment_ = a;
    need_update_layout_ = true;
  }
}

Color UIControl::blend_color() const {
  if (parent_ && blend_color_with_parent)
    return Color::from_vector4(blend_color_.to_vector4() * parent_->blend_color().to_vector4());
  return blend_color_;
}

Vector2 UIControl::scale() const {
  if (parent_ && blend_scale_with_parent) return scale_ * parent_->scale();
  return scale_;
}

void UIControl::set_scale(Vector2 s) {
  if (scale_ != s) {
    scale_ = s;
    need_update_layout_ = true;
    invalidate_childs_layout();
  }
}

// As in the original: the value is assigned before the comparison, so OnHide never fires from here.
void UIControl::set_visible(bool v) { visible_ = v; }

void UIControl::set_effect(Ref<TransformEffect> e) {
  effects_blender.clear();
  if (e) effects_blender.add(e);
}

UnitsType UIControl::unit_type() const { return screen_owner ? screen_owner->unit_type : unit_type_; }

Size UIControl::size_scaled() const { return Size(size_.width * scale().x, size_.height * scale().y); }

void UIControl::set_size(Size s) {
  if (size_.height != s.height || size_.width != s.width) {
    size_ = s;
    need_update_layout_ = true;
    invalidate_childs_layout();
    if (launch_on_size_changed) on_size_changed(this);
  }
}

Vector2 UIControl::center_in_pixels() const {
  Size s = size_in_pixels_scaled();
  return absolute_position_in_pixels() + Vector2(s.width / 2, s.height / 2);
}

Vector2 UIControl::center() const {
  Size s = size_scaled();
  return absolute_position() + Vector2(s.width / 2, s.height / 2);
}

BoundingSquare UIControl::bounding_box() const {
  Size s = size_in_pixels_scaled();
  return BoundingSquare(absolute_position_in_pixels(), s.width, s.height);
}

Vector2 UIControl::absolute_position() const {
  if (!parent_) return position_;
  Vector2 ps = parent_->scale();
  switch (parent_alignment_) {
    case align::None: return parent_->absolute_position() + position_ * ps;
    case align::Horizontaly:
    case align::Left:
    case align::Right: return parent_->absolute_position() + position_ * Vector2(1, ps.y);
    case align::Vertically:
    case align::Bottom:
    case align::Top: return parent_->absolute_position() + position_ * Vector2(ps.x, 1);
    default: return parent_->absolute_position() + position_;
  }
}

bool UIControl::with_focus() const {
  if (screen_owner->cursor_mode == CursorMode::Free) return cursor_inside_;
  return screen_owner->focus_control() == this;
}

void UIControl::set_text_resource_id(StrView id) {
  text_resource_id_ = id;
  set_text(language_manager::get_string(id));
}

void UIControl::internal_load() {
  update_layout();
  for (Ref<UIControl>& c : controls_.snapshot()) c->internal_load();
  load();
}

void UIControl::initialize_from_content(StrView content_name) {
  const BrainSettings* st = services().brain_settings;
  initialize_from_content(st ? st->navigator_control_content_folder().view() : StrView(), content_name);
}

void UIControl::initialize_from_content(StrView folder, StrView content_name) {
  String path = String::format("%.*s/%.*s", (int)folder.len, folder.ptr, (int)content_name.len, content_name.ptr);
  control_content_root_ = services().resources ? services().resources->record(path, CACHE_STATIC) : nullptr;
  initialize_from_record();
}

void UIControl::initialize_from_content() {
  if (screen_owner->controls_content_root && !name.empty()) {
    const Record* found = nullptr;
    for (const Record& c : screen_owner->controls_content_root->children)  // SelectRecordByField("Control", "name", Name)
      if (c.name == StrView("Control") && c.field("name") && c.get_string("name") == name.view()) {
        found = &c;
        break;
      }
    control_content_root_ = found;
    if (found) initialize_from_record();
  }
  on_after_initialize_from_content(this);
  for (Ref<UIControl>& c : controls_.snapshot()) c->initialize_from_content();
}

void UIControl::internal_after_initialize_from_content() {
  on_after_initialize_from_content(this);
  for (Ref<UIControl>& c : controls_.snapshot()) c->internal_after_initialize_from_content();
}

static AlignModes parse_align(StrView s, AlignModes def) {
  // Enum.Parse with [Flags]: comma-separated names, case-insensitive.
  struct { const char* name; AlignModes v; } names[] = {
      {"None", align::None}, {"Horizontaly", align::Horizontaly}, {"Vertically", align::Vertically},
      {"HorizontalyVertically", align::HorizontalyVertically}, {"Right", align::Right}, {"Bottom", align::Bottom},
      {"Top", align::Top}, {"Left", align::Left}};
  AlignModes r = 0;
  u32 start = 0;
  bool any = false;
  for (u32 i = 0; i <= s.len; ++i)
    if (i == s.len || s[i] == ',') {
      StrView part = s.sub(start, i - start).trim();
      bool found = false;
      for (auto& n : names)
        if (part.equals_nocase(n.name)) { r |= n.v; found = true; }
      if (!found) return def;
      any = true;
      start = i + 1;
    }
  return any ? r : def;
}

void UIControl::initialize_from_record() {
  blend_color_ = content_color("blendColor", blend_color_);
  set_position(content_vector2("position", position_));
  String align_name;
  if (const Field* f = content_property("parentAlignment")) set_parent_alignment(parse_align(legacy::to_string(f->value), parent_alignment_));
  set_scale(content_vector2("scale", scale_));
  Vector2 sz = content_vector2("size", Vector2(size_.width, size_.height));  // GetContentPropertyValue<Size>
  set_size(Size(sz.x, sz.y));
  background_color = content_color("backColor", background_color);
  set_size(Size(content_float("width", size_.width), size_.height));
  set_size(Size(size_.width, content_float("height", size_.height)));
  margins.set_bottom(content_float("bottomMargin", margins.bottom()));
  on_initialize_from_content(this);
}

const Field* UIControl::content_property(StrView prop) const {
  if (!control_content_root_) return nullptr;
  const Field* found = nullptr;
  StrView mode = services().brain_settings ? services().brain_settings->presentation_mode.view() : StrView();
  for (const Record& p : control_content_root_->children) {  // presentationMode "" first, then the current one
    if (p.name != StrView("Properties") || !p.field("presentationMode")) continue;
    if (p.get_string("presentationMode").empty())
      if (const Field* f = p.field(prop)) found = f;
  }
  for (const Record& p : control_content_root_->children) {
    if (p.name != StrView("Properties") || !p.field("presentationMode")) continue;
    if (!mode.empty() && p.get_string("presentationMode") == mode)
      if (const Field* f = p.field(prop)) found = f;
  }
  return found;
}

#define CONTENT_GETTER(Ret, fn, conv)                         \
  Ret UIControl::fn(StrView n, Ret def) const {               \
    const Field* f = content_property(n);                     \
    Ret out;                                                  \
    return (f && legacy::conv(f->value, out)) ? out : def;    \
  }
CONTENT_GETTER(f32, content_float, to_float)
CONTENT_GETTER(i32, content_int, to_int)
CONTENT_GETTER(bool, content_bool, to_bool)
CONTENT_GETTER(Color, content_color, to_color)
CONTENT_GETTER(Vector2, content_vector2, to_vector2)
#undef CONTENT_GETTER

String UIControl::content_string(StrView n, StrView def) const {
  const Field* f = content_property(n);
  return f ? legacy::to_string(f->value) : String(def);
}

void UIControl::internal_update(const BrainGameTime& t) {
  if (screen_owner->closed()) return;
  Ref<UIControl> keep(this);  // callbacks may remove this control
  update_layout();
  if (visible()) {
    update_effects(t);
    if (use_blend_color_on_background) background_color = blend_color();
    update(t);
    update_layout();
    for (Ref<UIControl>& c : controls_.snapshot()) c->internal_update(t);
  }
  if (!enabled || !visible()) {
    cursor_inside_ = false;  // or OnEnter might not run later
    return;
  }
  if (screen_owner) {
    if (can_focus() && check_cursor_inside()) {
      if (!cursor_inside_) {
        cursor_inside_ = true;
        on_enter(this);
      }
    } else if (cursor_inside_) {
      cursor_inside_ = false;
      on_leave(this);
    }
  }
  if (!active()) return;
  if (accept_controller_input()) process_controller();
  update_layout();
}

void UIControl::internal_draw() {
  if (!visible() || hidden) return;
  update_layout();
  begin_draw();
  if (background_color != Color::transparent())
    sprite_batch().draw(services().rect_texture, bounding_box().to_rect(), nullptr, background_color);
  for (Ref<UIControl>& c : controls_.snapshot()) c->internal_draw();
  draw();
  end_draw();
}

void UIControl::internal_language_changed() {
  if (!text_resource_id_.empty()) set_text(language_manager::get_string(text_resource_id_));
  on_language_changed(this);
  for (Ref<UIControl>& c : controls_.snapshot()) c->internal_language_changed();
}

void UIControl::internal_gameplay_mode_changed() {
  on_gameplay_mode_changed(this);
  for (Ref<UIControl>& c : controls_.snapshot()) c->internal_gameplay_mode_changed();
}

void UIControl::invalidate_childs_layout() {
  for (u32 i = 0; i < controls_.count(); ++i) {
    UIControl* c = controls_[i];
    if (c->parent_alignment_ != align::None) {
      c->need_update_layout_ = true;
      c->invalidate_childs_layout();
    }
  }
}

void UIControl::internal_on_screen_start() {
  on_screen_start(this);
  for (Ref<UIControl>& c : controls_.snapshot()) c->internal_on_screen_start();
}

bool UIControl::any_child_allows_focus() {
  for (u32 i = 0; i < controls_.count(); ++i) {
    if (controls_[i]->accept_controller_input()) return true;
    if (controls_[i]->any_child_allows_focus()) return true;
  }
  return false;
}

void UIControl::update_layout() {
  if (!need_update_layout_) return;
  set_client_rect(Rectangle((i32)position_.x, (i32)position_.y, (i32)size_.width, (i32)size_.height));
  if (parent_alignment_ == align::None) return;  // as in the original, the flag stays set
  f32 x = position_.x, y = position_.y;
  Size ps = parent_->size_scaled(), ss = size_scaled();
  const Rectangle& sr = services().screen_rectangle;
  if (parent_alignment_ & align::Horizontaly) x = ps.width / 2 - ss.width / 2;
  if (parent_alignment_ & align::Vertically) y = ps.height / 2 - ss.height / 2;
  if (parent_alignment_ & align::Right) x = ps.width - ss.width - (f32)(i32)margins.right();
  if (parent_alignment_ & align::Bottom) y = ps.height - ss.height - (f32)(i32)margins.bottom();
  if (parent_alignment_ & align::Left) x = (f32)sr.x + (f32)(i32)margins.left();
  if (parent_alignment_ & align::Top) y = (f32)sr.y + (f32)(i32)margins.top();
  x += parent_alignment_offset.x;
  y += parent_alignment_offset.y;
  set_position(Vector2(x, y));
  set_client_rect(Rectangle((i32)x, (i32)y, (i32)size_.width, (i32)size_.height));
  need_update_layout_ = false;
  invalidate_childs_layout();
}

void UIControl::process_controller() {
  InputBase& in = *screen_owner->input();
  if ((cursor_inside_ && with_focus() &&
       (in.has(InputBase::Accept) ||
        (!in.is_motion_pointer_down() && in.was_motion_pointer_down() && invoke_on_accept_on_motion_up))) ||
      (controller_action_code & (i32)in.actions) != 0) {
    invoke_on_accept_begin();
    if (on_accept_effect) {
      events_effects_blender_.delete_effects(ONACCEPT_EFFECT_IDX);
      on_accept_effect->reset();
      on_accept_effect->on_end = Delegate<void(void*)>::bind<UIControl, &UIControl::on_accept_effect_ended>(this);
      events_effects_blender_.add(on_accept_effect, ONACCEPT_EFFECT_IDX);
    } else {
      invoke_on_accept();
    }
  }
  if (cursor_inside_ && with_focus() && in.has(InputBase::AcceptDown)) {
    cursor_down_on_control_ = true;
    on_motion_pointer_down(this);
  }
  if (cursor_down_on_control_ && in.has(InputBase::AcceptUp) && !on_motion_pointer_up.empty()) {
    cursor_down_on_control_ = false;
    on_motion_pointer_up(this);
  }
  if (cursor_inside_ && in.has(InputBase::Back)) on_back(this);
  if (cursor_inside_ && in.has(InputBase::Cancel)) on_cancel(this);
  if (controller_action_code != 0 && (controller_action_code & (i32)in.actions) != 0) on_controller_action(this);
}

void UIControl::hide_effect_ended() {
  current_effect_ = Ref<TransformEffect>();
  busy_ = false;
  current_effect_context_ = EffectContext::None;
  visible_ = false;
  on_hide(this);
}

void UIControl::show_effect_ended() {
  current_effect_ = Ref<TransformEffect>();
  busy_ = false;
  current_effect_context_ = EffectContext::None;
  on_show(this);
}

void UIControl::on_accept_effect_ended(void*) { on_accept(this); }

// As in the original, both branches test the same thing.
bool UIControl::check_cursor_inside() {
  Vector2 cursor = services().cursor ? services().cursor->position : Vector2();
  return bounding_box().contains(cursor);
}

void UIControl::update_current_effect(const BrainGameTime& t) {
  if (!current_effect_) return;
  Ref<TransformEffect> e = current_effect_;
  e->update(t);
  apply_single_effect(e.get());
  if (e->ended()) {
    if (current_effect_context_ == EffectContext::Hidding) hide_effect_ended();
    else if (current_effect_context_ == EffectContext::Showing) show_effect_ended();
  }
}

void UIControl::update_effects(const BrainGameTime& t) {
  if (current_effect_) {
    update_current_effect(t);
    return;
  }
  if (effects_blender.with_active_effects()) {
    effects_blender.update(t);
    blend_color_ = effects_blender.color();
    set_position_in_pixels(position_in_pixels() + effects_blender.position_v2());
    set_scale(scale_ + effects_blender.scale);
  }
  if (events_effects_blender_.with_active_effects()) {
    events_effects_blender_.update(t);
    blend_color_ = events_effects_blender_.color();
    set_position_in_pixels(position_in_pixels() + events_effects_blender_.position_v2());
    set_scale(scale_ + events_effects_blender_.scale);
  }
}

void UIControl::un_focus() {
  events_effects_blender_.delete_effects(ONFOCUS_EFFECT_IDX);
  on_lost_focus(this);
}

void UIControl::focus() {
  if (!can_focus()) return;
  screen_owner->set_focus_control(this);
  if (screen_owner && screen_owner->cursor_mode == CursorMode::SnapToControl && services().cursor)
    services().cursor->position = center_in_pixels();
  if (on_focus_effect) {
    on_focus_effect->reset();
    events_effects_blender_.delete_effects(ONFOCUS_EFFECT_IDX);
    events_effects_blender_.add(on_focus_effect, ONFOCUS_EFFECT_IDX);
  }
  on_focus(this);
}

void UIControl::apply_single_effect(TransformEffect* e) {
  if (!e) return;
  blend_color_ = e->color();
  set_scale(e->scale);
}

void UIControl::send_to_back() {
  if (!parent_ || !parent_->controls().contains(this)) return;
  UIParent* p = parent_;
  Ref<UIControl> keep(this);
  p->controls().remove(this);
  p->controls().insert(0, keep);
}

void UIControl::bring_to_front() {
  if (!parent_ || !parent_->controls().contains(this)) return;
  UIParent* p = parent_;
  Ref<UIControl> keep(this);
  p->controls().remove(this);
  p->controls().insert(p->controls().count(), keep);
}

void UIControl::scale_childs(Vector2 factor) {
  for (u32 i = 0; i < controls_.count(); ++i)
    if (controls_[i]->can_be_scaled) controls_[i]->set_scale(controls_[i]->scale_ * factor);
}

void UIControl::show() {
  if (show_sound_effect) show_sound_effect->play();
  set_visible(true);
  on_show_begin(this);
  if (show_effect) {
    show_effect->reset();
    current_effect_ = show_effect;
    busy_ = true;
    current_effect_context_ = EffectContext::Showing;
  }
  for (Ref<UIControl>& c : controls_.snapshot())
    if (c->visible()) c->show();
}

void UIControl::hide() {
  if (!visible()) return;
  on_hide_begin(this);
  if (hide_effect) {  // with an effect, Visible only turns false when it ends
    hide_effect->reset();
    current_effect_ = hide_effect;
    busy_ = true;
    current_effect_context_ = EffectContext::Hidding;
  } else {
    set_visible(true);  // as in the original ("what the fk?!")
    for (Ref<UIControl>& c : controls_.snapshot())
      if (c->visible()) c->hide();
  }
}

// --- UITimer -------------------------------------------------------------------------------------

UITimer::UITimer(UIScreen* owner, f64 t, bool s) : UIControl(owner), time(t), snooze(s) {
  set_accept_controller_input(false);
  enabled = false;
}

void UITimer::update(const BrainGameTime& t) {
  if (!enabled) return;
  elapsed_ += t.elapsed_real().total_ms();
  if (elapsed_ > time) {
    on_timer(this);
    if (snooze) {
      elapsed_ -= time;
    } else {
      enabled = false;
      reset();
    }
  }
}

}  // namespace brain
