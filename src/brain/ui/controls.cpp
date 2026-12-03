#include "ui/controls.h"

#include <math.h>

#include "game_services.h"
#include "input/input.h"
#include "localization/language_manager.h"
#include "graphics/camera.h"
#include "gfx/sprite_font.h"
#include "resources/resource_manager.h"
#include "ui/screen.h"

namespace brain {

// --- UIMask ------------------------------------------------------------------------------------------

UIMask::UIMask(UIScreen* owner, StrView sprite_name) : UIControl(owner) {
  if (sprite_name.len) {
    mask_ = RenderMask::create_from_sprite(services().resources->sprite(sprite_name, CACHE_TEMPORARY),
                                           services().render_transform);
  }
}

UIMask::~UIMask() { delete mask_; }

void UIMask::update(const BrainGameTime&) {
  if (mask_ && action == MaskAction::Apply) mask_->position = absolute_position_in_pixels();
}

void UIMask::draw() {
  if (action == MaskAction::Apply) {
    screen_owner->end_draw();
    if (mask_) mask_->render(*services().device);  // the original threw without a mask
    screen_owner->mask = mask_;
    screen_owner->begin_draw(BlendMode::AlphaBlend);
  } else {
    screen_owner->mask = nullptr;
    screen_owner->end_draw();
    screen_owner->begin_draw(BlendMode::AlphaBlend);
  }
}

// --- UILabel -----------------------------------------------------------------------------------------

UILabel::UILabel(UIScreen* owner) : UIControl(owner) {
  set_accept_controller_input(false);
  // The original went on with Autosize = true, the alignments and Text = "", each calling the derived
  // CalculateSize. Here they only set the state; derived constructors call calculate_size() themselves.
  autosize_ = true;
  text_lines_.push(String());
}

void UILabel::set_text(StrView t) {
  UIControl::set_text(t);
  text_lines_.clear();
  u32 start = 0;
  for (u32 i = 0; i <= t.len; ++i) {
    if (i == t.len || t[i] == LINE_SEPARATOR) {
      text_lines_.push(String(t.sub(start, i - start)));
      start = i + 1;
    }
  }
  calculate_size();
}

void UILabel::set_autosize(bool v) {
  if (autosize_ != v) {
    autosize_ = v;
    calculate_size();
  }
}

void UILabel::set_horizontal_alignment(HorizontalTextAlignment a) {
  if (h_align_ != a) {
    h_align_ = a;
    calculate_size();
  }
}

void UILabel::set_vertical_alignment(VerticalTextAlignment a) {
  if (v_align_ != a) {
    v_align_ = a;
    calculate_size();
  }
}

// --- UISpriteFontLabel -------------------------------------------------------------------------------

UISpriteFontLabel::UISpriteFontLabel(UIScreen* owner, const SpriteFont* f, StrView text) : UILabel(owner) {
  initialize(f, text);
}

UISpriteFontLabel::UISpriteFontLabel(UIScreen* owner, StrView font_resource, StrView text) : UILabel(owner) {
  initialize(services().resources->sprite_font(font_resource), text);
}

void UISpriteFontLabel::initialize(const SpriteFont* f, StrView text) {
  set_autosize(true);
  font = f;
  set_text(text);
  calculate_size();
}

void UISpriteFontLabel::draw() {
  if (!font) return;
  Vector2 pos = absolute_position_in_pixels();
  pos = Vector2((f32)(i32)pos.x, (f32)(i32)pos.y);
  if (drop_shadow) font->draw(sprite_batch(), text(), pos + shadow_distance, shadow_color, 0, Vector2(), scale());
  font->draw(sprite_batch(), text(), pos, blend_color(), 0, Vector2(), scale());
}

void UISpriteFontLabel::calculate_size() {
  if (!font) return;
  Vector2 ts = font->measure(text());
  set_size(pixels_to_units(Size((f32)(i32)ts.x, (f32)(i32)ts.y)));
}

// --- UITextFontLabel ---------------------------------------------------------------------------------

UITextFontLabel::UITextFontLabel(UIScreen* owner) : UILabel(owner) {
  calculate_size();  // what the UILabel constructor's virtual calls left: autosized to 0 x 0
}

UITextFontLabel::UITextFontLabel(UIScreen* owner, const TextFont* f, StrView text) : UILabel(owner) {
  calculate_size();
  set_font(f);
  set_text(text);
  set_autosize(true);
}

void UITextFontLabel::set_font(const TextFont* f) {
  font_ = f;
  calculate_size();
}

void UITextFontLabel::set_line_spacing(f32 v) {
  if (line_spacing_ != v) {
    line_spacing_ = v;
    line_spacing_in_pixels_ = units_to_pixels_y(line_spacing_);
    calculate_size();
  }
}

void UITextFontLabel::set_size(Size s) {
  UIControl::set_size(s);
  if (!autosize_) calculate_size();
}

void UITextFontLabel::draw() {
  if (!font_) return;
  Vector2 base = absolute_position_in_pixels();
  for (u32 i = 0; i < text_lines_.size(); ++i) {
    // The shadow lands under the text: the original left out ShadowDistance here.
    if (drop_shadow) font_->draw(sprite_batch(), text_lines_[i], base + line_positions_[i], scale(), shadow_color);
    font_->draw(sprite_batch(), text_lines_[i], base + line_positions_[i], scale(), blend_color());
  }
}

void UITextFontLabel::calculate_size() {
  if (autosize_) set_size(Size(measure_width(), measure_height()));
  f32 y = 0;
  switch (vertical_alignment()) {
    case VerticalTextAlignment::Top: break;
    // Both compare the size with itself, so they come to 0, as in the original.
    case VerticalTextAlignment::Bottom: y = units_to_pixels_y(size().height) - size_in_pixels().height; break;
    case VerticalTextAlignment::Center: y = units_to_pixels_y(size().height) / 2 - size_in_pixels().height / 2; break;
  }
  line_positions_.clear();
  for (u32 i = 0; i < text_lines_.size(); ++i) {
    f32 x = 0;
    // The original dereferenced the font here even when it was null; with no font, lines stay at 0.
    if (font_) {
      switch (horizontal_alignment()) {
        case HorizontalTextAlignment::Left: break;
        case HorizontalTextAlignment::Right: x = size_in_pixels().width - font_->measure(text_lines_[i], scale()); break;
        case HorizontalTextAlignment::Center:
          x = size_in_pixels().width / 2 - font_->measure(text_lines_[i], scale()) / 2;
          break;
      }
    }
    line_positions_.push(Vector2(x, y));
    y += spacing();
  }
}

f32 UITextFontLabel::measure_width() const {
  if (!font_) return 0;
  f32 width = 0;
  for (const String& line : text_lines_) {
    f32 w = font_->measure(line, scale());
    if (w > width) width = w;
  }
  return pixels_to_units_x(width);
}

f32 UITextFontLabel::measure_height() const {
  if (!font_) return 0;
  f32 height = 0;
  for (u32 i = 0; i < text_lines_.size(); ++i) {
    height += font_->measure_height(text_lines_[i]);  // the original ignores the scale
    if (i != text_lines_.size() - 1) height += spacing();
  }
  return pixels_to_units_y(height);
}

// --- UIImage -----------------------------------------------------------------------------------------

UIImage::UIImage(UIScreen* owner, const Sprite* s) : UIControl(owner) { initialize(s); }

UIImage::UIImage(UIScreen* owner, StrView res, StrView cache) : UIImage(owner, (const Sprite*)nullptr) {
  // As in the original, Initialize runs a second time, so OnLastFrame is subscribed twice.
  initialize(res.len ? services().resources->sprite(res, cache) : nullptr);
}

UIImage::~UIImage() {
  if (animation_) animation_->on_last_frame.remove(Delegate<void()>::bind<UIImage, &UIImage::animation_last_frame>(this));
}

void UIImage::initialize(const Sprite* s) {
  set_size_mode(ImageSizeMode::Autosize);
  set_sprite(s);
  set_accept_controller_input(false);
  animation_->on_last_frame.add(Delegate<void()>::bind<UIImage, &UIImage::animation_last_frame>(this));
  animate = true;
}

void UIImage::set_size_mode(ImageSizeMode m) {
  size_mode_ = m;
  calculate_size();
}

void UIImage::set_sprite(const Sprite* s) {
  if (!animation_) animation_ = make_ref<SpriteAnimation>(s);
  else animation_->sprite = s;  // a plain property in the original: the frame is kept
  calculate_size();
}

Vector2 UIImage::absolute_position_in_pixels() const {
  Vector2 pos = UIControl::absolute_position_in_pixels();
  if (animation_->sprite) pos -= animation_->sprite->offset;
  return pos;
}

BoundingSquare UIImage::bounding_box() const {
  Size sp = size_in_pixels();
  if (!animation_->sprite) return BoundingSquare(absolute_position_in_pixels(), sp.width, sp.height);
  return BoundingSquare(absolute_position_in_pixels() - units_to_pixels(animation_->sprite->offset), sp.width, sp.height);
}

void UIImage::parent_changed() {
  UIControl::parent_changed();
  calculate_size();
}

void UIImage::load() {
  if (!resource_name.empty()) set_sprite(services().resources->sprite(resource_name, CACHE_TEMPORARY));
}

void UIImage::update(const BrainGameTime& t) {
  if (animation_ && animation_->sprite && animate) animation_->update(t);
}

Vector2 UIImage::sprite_offset() const {
  if (!animation_ || !animation_->sprite) return Vector2();
  return animation_->sprite->offset * scale();
}

void UIImage::draw() {
  if (!animation_ || !animation_->sprite) return;
  const Sprite* s = animation_->sprite;
  Vector2 off;
  if (use_hot_spot)
    off = Vector2((s->bounding_box().left() + s->offset.x) * scale().x, (s->bounding_box().top() + s->offset.y) * scale().y);
  Vector2 base = UIControl::absolute_position_in_pixels();
  if (drop_shadow) draw_at(base + shadow_distance - off - offset, sprite_offset(), shadow_color);
  draw_at(base - off - offset, sprite_offset(), blend_color());
}

void UIImage::draw_at(Vector2 position, Vector2, Color color) {
  // The original passed the sprite offset as a pivot that the draw ignored.
  if (size_mode_ != ImageSizeMode::Stretch) animation_->draw_scaled(sprite_batch(), position, rotation, color, scale());
  else animation_->draw(sprite_batch(), client_rect_in_pixels(), color);  // rotation not supported
}

void UIImage::calculate_size() {
  switch (size_mode_) {
    case ImageSizeMode::Autosize:
      if (const Sprite* s = sprite()) {
        if (use_hot_spot)
          set_size(pixels_to_units(Size(s->bounding_boxes[0].width(), s->bounding_boxes[0].height())));
        else
          set_size(pixels_to_units(Size((f32)s->frames[0].rect.width, (f32)s->frames[0].rect.height)));
      }
      break;
    case ImageSizeMode::Stretch:
      if (parent()) set_size(parent()->unscaled_size());
      break;
    default: break;
  }
}

// --- UIButton ----------------------------------------------------------------------------------------

UIButton::UIButton(UIScreen* owner, StrView sprite_resource) : UIControl(owner) {
  image = make_ref<UIImage>(owner, sprite_resource, StrView(CACHE_STATIC));
  image->use_hot_spot = true;
  controls().add(image);
  on_accept.add(UIEvent::Handler::bind<UIButton, &UIButton::image_on_accept>(this));
  on_accept_begin.add(UIEvent::Handler::bind<UIButton, &UIButton::on_accept_begin_handler>(this));
  on_controller_action.add(UIEvent::Handler::bind<UIButton, &UIButton::image_on_accept>(this));
  on_double_tap_accept.add(UIEvent::Handler::bind<UIButton, &UIButton::on_double_tap_accept_handler>(this));
  on_double_tap_accept_begin.add(UIEvent::Handler::bind<UIButton, &UIButton::on_double_tap_accept_begin_handler>(this));
  set_size_mode(ImageSizeMode::Autosize);
}

UIButton::~UIButton() {
  if (press_effect) press_effect->on_end = Delegate<void(void*)>();
}

void UIButton::set_size_mode(ImageSizeMode m) {
  size_mode_ = m;
  compute_size();
}

void UIButton::set_sprite(const Sprite* s) {
  enabled_sprite_ = s;
  if (enabled) image->set_sprite(enabled_sprite_);
  compute_size();
}

void UIButton::set_disabled_sprite(const Sprite* s) {
  disabled_sprite_ = s;
  if (!enabled) {
    image->set_sprite(disabled_sprite_);
    compute_size();
  }
}

void UIButton::set_controller_action_code(i32 code) {
  controller_action_code = code;
  image->controller_action_code = code;
}

void UIButton::set_enabled(bool e) {
  enabled = e;
  image->set_sprite(enabled ? sprite() : disabled_sprite());
}

void UIButton::set_image_resource(StrView res) { set_sprite(services().resources->sprite(res, CACHE_STATIC)); }

void UIButton::compute_size() {
  if (!image->sprite()) return;
  switch (size_mode_) {
    case ImageSizeMode::Autosize: set_size(image->size()); break;
    case ImageSizeMode::Center: image->set_parent_alignment(align::HorizontalyVertically); break;
    case ImageSizeMode::HorizontalCenter: image->set_parent_alignment(align::Horizontaly); break;
    default: break;
  }
}

void UIButton::start_press_effect() {
  if (press_sound) press_sound->play();
  busy_ = true;
  press_effect->reset();
  press_effect->on_end = Delegate<void(void*)>::bind<UIButton, &UIButton::press_effect_on_end>(this);
  effects_blender.add(press_effect);
}

void UIButton::image_on_accept(UIControl*) {
  if (!press_effect) {
    if (press_sound) press_sound->play();
    on_press(this);
  } else {
    start_press_effect();
  }
}

void UIButton::on_double_tap_accept_handler(UIControl*) {
  if (!press_effect) {
    if (press_sound) press_sound->play();
    on_double_press(this);
  } else {
    start_press_effect();  // ends with OnPress, as in the original
  }
}

void UIButton::press_effect_on_end(void*) {
  on_press(this);
  busy_ = false;
}

void UIButton::update(const BrainGameTime& t) {
  UIControl::update(t);
  compute_size();
}

void UIButton::set_text(StrView text, StrView font_resource) {
  TextFont* font = services().resources->text_font(font_resource, CACHE_STATIC);
  if (!caption_) {
    caption_ = make_ref<UITextFontLabel>(screen_owner);
    caption_->set_parent_alignment(align::HorizontalyVertically);
    controls().add(caption_);
  }
  caption_->set_font(font);
  caption_->set_text(text);
}

// --- UIMenuItemCollection ----------------------------------------------------------------------------

void UIMenuItemCollection::add(Ref<UIMenuItem> item) {
  if (!item) return;
  items_.push(item);
  item->set_parent(owner_);
  owner_->controls().add(item);
  owner_->reposition_items();
  item->on_focus.add(UIControl::UIEvent::Handler::bind<UIMenu, &UIMenu::on_item_enter>(owner_));
  item->on_lost_focus.add(UIControl::UIEvent::Handler::bind<UIMenu, &UIMenu::on_item_leave>(owner_));
}

void UIMenuItemCollection::remove(UIMenuItem* item) {
  if (!item) return;
  Ref<UIMenuItem> keep(item);
  for (u32 i = 0; i < items_.size(); ++i)
    if (items_[i].get() == item) {
      items_.remove_at(i);
      break;
    }
  if (item->parent()) item->parent()->controls().remove(item);
  owner_->reposition_items();
  item->set_parent(nullptr);
}

void UIMenuItemCollection::clear() {
  for (Ref<UIMenuItem>& item : items_) {
    if (item->parent()) item->parent()->controls().remove(item.get());
    item->set_parent(nullptr);
  }
  items_.clear();
  owner_->reposition_items();
}

// --- UIMenuItem --------------------------------------------------------------------------------------

UIMenuItem::UIMenuItem(UIScreen* owner, StrView text_resource_id, const SpriteFont* font) : UIControl(owner) {
  initialize(text_resource_id, make_ref<UISpriteFontLabel>(owner, font));
}

UIMenuItem::UIMenuItem(UIScreen* owner, StrView text_resource_id, const TextFont* font) : UIControl(owner) {
  initialize(text_resource_id, make_ref<UITextFontLabel>(owner, font));
}

void UIMenuItem::initialize(StrView text_resource_id, Ref<UILabel> label) {
  set_hot_spot_bb_index(-1);
  set_size(Size(0, 0));
  label_ = label;
  label_->set_parent_alignment(align::HorizontalyVertically);
  label_->set_text_resource_id(text_resource_id);
  controls().add(label_);
  style = MenuItemStyle::Text;
  resize();
}

UIMenu* UIMenuItem::menu_owner() const {
  UIControl* c = parent() ? parent()->as_control() : nullptr;
  return static_cast<UIMenu*>(c);
}

void UIMenuItem::set_image(const Sprite* s) {
  sprite_ = s;
  if (!background_image_ && sprite_) {
    background_image_ = make_ref<UIImage>(screen_owner, sprite_);
    background_image_->set_parent_alignment(align::Horizontaly | align::HorizontalyVertically);
    controls().insert(0, background_image_);
    resize();
  } else if (background_image_) {
    background_image_->set_sprite(nullptr);  // as in the original: a second image clears the first
  }
}

void UIMenuItem::set_blend_color(Color c) {
  UIControl::set_blend_color(c);
  if (label_) label_->set_blend_color(c);
}

void UIMenuItem::set_text_scale(Vector2 s) {
  if (label_) {
    label_->set_scale(s);
    resize();
  }
}

void UIMenuItem::set_enabled(bool e) {
  enabled = e;
  if (UIMenu* m = menu_owner()) m->reposition_items();
}

void UIMenuItem::set_hot_spot_bb_index(i32 i) {
  hot_spot_bb_index_ = i;
  resize();
}

BoundingSquare UIMenuItem::bounding_box() const {
  Size ps = size_in_pixels_scaled();
  if (hot_spot_bb_index_ == -1 || !background_image_ || !background_image_->sprite())
    return BoundingSquare(absolute_position_in_pixels(), ps.width, ps.height);
  const BoundingSquare& bb = background_image_->sprite()->bounding_boxes[(u32)hot_spot_bb_index_];
  return BoundingSquare(absolute_position_in_pixels() + Vector2(bb.left(), bb.top()), bb.width() * scale().x,
                        bb.height() * scale().y);
}

void UIMenuItem::resize() {
  f32 width = 0, height = 0;
  if (label_) {
    if (label_->size().width > width) width = label_->size().width;
    if (label_->size().height > height) height = label_->size().height;
  }
  if (background_image_) {
    if (background_image_->size().width > width) width = background_image_->size().width;
    if (background_image_->size().height > height) height = background_image_->size().height;
  }
  set_size(Size(width, height));
}

void UIMenuItem::update(const BrainGameTime&) {
  if (drop_shadow) {
    if (background_image_) {
      background_image_->drop_shadow = true;
      label_->drop_shadow = false;
    } else {
      label_->drop_shadow = true;
    }
  } else {
    if (background_image_) background_image_->drop_shadow = false;
    label_->drop_shadow = false;
  }
}

// --- UIMenu ------------------------------------------------------------------------------------------

UIMenu::UIMenu(UIScreen* owner) : UIControl(owner), items(this) {
  columns = 1;
  set_item_placement(MenuItemPlacement::Vertical);
  show_disabled_items = true;
}

void UIMenu::set_item_placement(MenuItemPlacement p) {
  item_placement_ = p;
  reposition_items();
}

void UIMenu::update(const BrainGameTime&) {
  for (const Ref<UIMenuItem>& item : items) {
    item->drop_shadow = drop_shadow;
    item->on_focus_effect = item_on_focus_effect;
  }
}

void UIMenu::on_item_enter(UIControl* sender) {
  selected_item_ = static_cast<UIMenuItem*>(sender);
  selected_item_->bring_to_front();
}

void UIMenu::reposition_items() {
  if (item_placement_ == MenuItemPlacement::Free) return;  // the items place themselves
  f32 x = 0, y = 0;
  i32 items_per_page = (i32)items.count() / columns;
  i32 count_current_page = 0;
  i32 current_column = 1;
  for (u32 i = 0; i < items.count(); ++i) {
    UIMenuItem* it = items[i];
    if (!it->enabled && !show_disabled_items) continue;
    count_current_page++;
    it->set_position(Vector2(x, y));
    if (columns > 1) {
      if (current_column == 1) it->parent_alignment_offset = Vector2(-it->size().width / 2, 0);
      else it->parent_alignment_offset = Vector2(it->size().width / 2, 0);
    }
    bool page_break = count_current_page == items_per_page;
    switch (item_placement_) {
      case MenuItemPlacement::Horizontal: x += it->size().width; break;
      case MenuItemPlacement::Vertical:
        y += it->size().height + item_spacing;
        if (page_break) {
          y = 0;
          x += it->size().width;
          count_current_page = 0;
          current_column++;
        }
        break;
      default: break;
    }
  }
  adjust_size_to_fit_items();
}

void UIMenu::adjust_size_to_fit_items() {
  if (item_placement_ == MenuItemPlacement::Free) return;
  if (items.count() == 0) return;
  f32 x = 999999, y = 999999, xx = 0, yy = 0;
  for (u32 i = 0; i < items.count(); ++i) {
    UIMenuItem* it = items[i];
    Vector2 p = it->position();
    if (p.x < x) x = p.x;
    if (p.y < y) y = p.y;
    if (p.x + it->size().width > xx) xx = p.x + it->size().width;
    if (p.y + it->size().height > yy) yy = p.y + it->size().height;
  }
  set_size(Size(xx - x, yy - y));
}

// --- UISlider ----------------------------------------------------------------------------------------

UISlider::UISlider(UIScreen* owner, StrView background_resource, StrView slider_resource) : UIControl(owner) {
  if (background_resource.len) {
    img_background_ = make_ref<UIImage>(owner, background_resource, StrView(CACHE_STATIC));
    controls().add(img_background_);
  }
  cursor_stop = false;
  on_focus.add(UIEvent::Handler::bind<UISlider, &UISlider::on_focus_handler>(this));
  img_slider_ = make_ref<UIImage>(owner, slider_resource, StrView(CACHE_STATIC));
  img_slider_->on_motion_pointer_down.add(UIEvent::Handler::bind<UISlider, &UISlider::slider_pointer_down>(this));
  img_slider_->on_motion_pointer_up.add(UIEvent::Handler::bind<UISlider, &UISlider::slider_pointer_up>(this));
  img_slider_->set_accept_controller_input(true);
  img_slider_->name = "_Slider";
  img_slider_->on_focus.add(UIEvent::Handler::bind<UISlider, &UISlider::slider_on_focus>(this));
  controls().add(img_slider_);
  min_value = 0;
  max_value = 100;
  step = 5;
  if (img_background_) set_size(img_background_->size());
  set_orientation(SliderOrientation::Horizontal);
  set_value(0);
  cursor_stop = false;
}

// The slider's OnFocus focuses the knob, and the knob's OnFocus raises the slider's OnFocus again. In the
// original that loop only ended in a stack overflow; here the second round stops at the focused knob.
void UISlider::on_focus_handler(UIControl*) {
  if (focusing_) return;
  focusing_ = true;
  img_slider_->focus();
  focusing_ = false;
}

void UISlider::slider_on_focus(UIControl*) {
  if (UIControl* p = parent() ? parent()->as_control() : nullptr) p->on_focus(p);
}

void UISlider::set_value(f32 v) {
  if (value_ != v) {
    value_ = v;
    if (value_ < min_value) value_ = min_value;
    if (value_ > max_value) value_ = max_value;
    set_slider_position();
    on_value_changed(this);
  }
}

void UISlider::set_drop_shadow(bool v) {
  drop_shadow = v;
  img_slider_->drop_shadow = v;
  if (img_background_) img_background_->drop_shadow = v;
}

void UISlider::set_shadow_distance(Vector2 v) {
  shadow_distance = v;
  img_slider_->shadow_distance = v;
  if (img_background_) img_background_->shadow_distance = v;
}

void UISlider::set_shadow_color(Color c) {
  shadow_color = c;
  img_slider_->shadow_color = c;
  if (img_background_) img_background_->shadow_color = c;
}

void UISlider::set_size(Size s) {
  UIControl::set_size(s);
  need_slider_update_ = true;
}

void UISlider::set_drag_started(bool v) {
  drag_started_ = v;
  if (drag_started_) screen_owner->capture_cursor(this);
  else screen_owner->release_cursor();
}

void UISlider::set_slider_position() {
  f32 pos = 0;
  if (max_value != 0) pos = slider_length_ * value_ / max_value;
  if (orientation_ == SliderOrientation::Horizontal) img_slider_->set_position(slider_start_position + Vector2(pos, 0));
  else img_slider_->set_position(slider_start_position + Vector2(0, pos));
}

void UISlider::slider_pointer_down(UIControl*) {
  set_drag_started(true);
  focus();
  grab_offset_ = pixels_to_units(services().cursor->position - img_slider_->absolute_position_in_pixels());
}

void UISlider::slider_pointer_up(UIControl*) {
  set_drag_started(false);
  on_value_changed_ended(this);
}

void UISlider::update(const BrainGameTime& t) {
  if (need_slider_update_ && auto_set_slider_slot) {
    set_slider_to_control_size();
    set_slider_position();
    need_slider_update_ = false;
  }
  const Sprite* knob = img_slider_->sprite();
  if (drag_started_ && knob) {
    Vector2 cursor = pixels_to_units(services().cursor->position);
    if (orientation_ == SliderOrientation::Horizontal) {
      f32 pos = cursor.x - absolute_position().x - grab_offset_.x;
      f32 lo = slider_start_position.x - pixels_to_units_x((f32)knob->width);
      if (pos < lo) pos = lo;
      if (pos > slider_start_position.x + slider_length_) pos = slider_start_position.x + slider_length_;
      pos += pixels_to_units_x(knob->offset.x);
      img_slider_->set_position(Vector2(pos, img_slider_->position().y));
      set_value(max_value * (img_slider_->position().x - slider_start_position.x) / slider_length_);
    } else {
      f32 pos = cursor.y - absolute_position().y - grab_offset_.y;
      f32 lo = slider_start_position.y - pixels_to_units_y((f32)knob->height);
      if (pos < lo) pos = lo;
      if (pos > slider_start_position.y + slider_length_) pos = slider_start_position.y + slider_length_;
      pos += pixels_to_units_y(knob->offset.y);
      img_slider_->set_position(Vector2(img_slider_->position().x, pos));
      set_value(max_value * (img_slider_->position().y - slider_start_position.y) / slider_length_);
    }
  }
  InputBase* in = screen_owner->input();
  bool snap = screen_owner->cursor_mode == CursorMode::SnapToControl;
  if (cursor_inside_ && snap && in) {
    f32 delta = (f32)(step * (f32)t.elapsed_game().total_ms() / 100.0f);
    if (in->has(InputBase::CursorLeft)) set_value(value_ - delta);
    if (in->has(InputBase::CursorRight)) set_value(value_ + delta);
    if (in->has(InputBase::CursorLeftReleased) || in->has(InputBase::CursorRightReleased)) on_value_changed_ended(this);
  }
  if (snap && img_slider_->has_focus() && knob && services().cursor)
    services().cursor->position = img_slider_->absolute_position_in_pixels() + knob->offset;
}

void UISlider::set_slider_to_control_size() {
  if (orientation_ == SliderOrientation::Horizontal) {
    set_slider_length(size().width - slider_margin_ * 2);
    slider_start_position = Vector2(slider_margin_, size().height / 2);
  } else {
    set_slider_length(size().height - slider_margin_ * 2);
    slider_start_position = Vector2(size().width / 2, slider_margin_);
  }
}

void UISlider::set_slider_slot_to_sprite_bb(bool center_in_slot) {
  if (!img_background_ || !img_background_->sprite()) return;
  const BoundingSquare& px = img_background_->sprite()->bounding_box();
  // PixelsToScreenUnits(BoundingSquare): both corners converted.
  BoundingSquare bs(pixels_to_units(px.upper_left), pixels_to_units(px.lower_right));
  slider_start_position = bs.upper_left;
  if (center_in_slot) {
    if (orientation_ == SliderOrientation::Horizontal)
      slider_start_position = Vector2(bs.upper_left.x, bs.upper_left.y + bs.height() / 2);
    else
      slider_start_position = Vector2(bs.upper_left.x + bs.width() / 2, bs.upper_left.y);
  }
  set_slider_length(bs.width());
  set_slider_position();
}

// --- UITextFontLabelInput ----------------------------------------------------------------------------

UITextFontLabelInput::UITextFontLabelInput(UIScreen* owner, const TextFont* font, StrView text)
    : UITextFontLabel(owner, font, text) {
  back_timer_ = make_ref<UITimer>(owner, 75, true);
  back_timer_->on_timer.add(UIEvent::Handler::bind<UITextFontLabelInput, &UITextFontLabelInput::back_timer>(this));
  back_timer_->enabled = true;
  back_timer2_ = make_ref<UITimer>(owner, 50, true);
  back_timer2_->on_timer.add(UIEvent::Handler::bind<UITextFontLabelInput, &UITextFontLabelInput::back_timer2>(this));
  back_timer2_->enabled = false;
  controls().add(back_timer_);
  controls().add(back_timer2_);
}

void UITextFontLabelInput::delete_last_char() {
  // Text is UTF-8 here; drop the whole last code point (the original removed one UTF-16 unit).
  StrView t = text();
  if (!t.len) return;
  u32 n = t.len - 1;
  while (n > 0 && ((u8)t[n] & 0xC0) == 0x80) --n;
  set_text(t.sub(0, n));
}

void UITextFontLabelInput::back_timer(UIControl*) {
  KeyboardInput* kb = InputBase::keyboard();
  if (kb && kb->key_down(xna_keys::Back) && !back_timer2_->enabled) back_timer2_->enabled = true;
}

void UITextFontLabelInput::back_timer2(UIControl*) {
  KeyboardInput* kb = InputBase::keyboard();
  if (kb && kb->key_down(xna_keys::Back)) delete_last_char();
}

void UITextFontLabelInput::update(const BrainGameTime& t) {
  UITextFontLabel::update(t);
  KeyboardInput* kb = InputBase::keyboard();
  if (!kb) return;
  if (kb->key_released(xna_keys::Back)) {
    back_timer_->enabled = false;
    back_timer_->reset();
    back_timer2_->enabled = false;
    back_timer2_->reset();
  } else if (kb->key_pressed(xna_keys::Back)) {
    delete_last_char();
    back_timer_->enabled = false;
    back_timer_->reset();
  } else if (kb->key_down(xna_keys::Back)) {
    back_timer_->enabled = true;
  } else {
    u8 keys[256];
    u32 n = kb->pressed_keys(keys, 256);
    for (u32 i = 0; i < n; ++i) process_key(keys[i]);
  }
}

void UITextFontLabelInput::process_key(u8 k) {
  if ((i32)text().size() > max_length) return;
  bool number = k >= 48 && k <= 57;
  bool allowed = number || (k >= 65 && k <= 90) || k == 32;  // 0-9, A-Z, space
  KeyboardInput* kb = InputBase::keyboard();
  if (!allowed || !kb->key_pressed(k)) return;
  String t = text();
  if (k == xna_keys::Space) {
    t.append(" ");
  } else {
    char c = (char)k;
    if (!kb->shift_down() && !number) c = (char)(c + 32);
    t.append(StrView(&c, 1));
  }
  set_text(t);
}

// --- UITextBox ---------------------------------------------------------------------------------------

UITextBox::UITextBox(UIScreen* owner, const TextFont* font, i32 length) : UITextFontLabel(owner, font) {
  on_accept.add(UIEvent::Handler::bind<UITextBox, &UITextBox::on_accept_handler>(this));
  background_color = Color(0, 0, 0, 100);
  input_length = length;
  set_size(Size(2000, 500));
  set_accept_controller_input(true);
  set_autosize(false);
}

void UITextBox::set_keyboard_input_title_resource_id(StrView id) {
  title_resource_id_ = id;
  keyboard_input_title = language_manager::get_string(id);
}

void UITextBox::set_keyboard_input_description_resource_id(StrView id) {
  description_resource_id_ = id;
  keyboard_input_description = language_manager::get_string(id);
}

void UITextBox::internal_language_changed() {
  UITextFontLabel::internal_language_changed();
  // Both checks look at TextResourceId, as in the original.
  if (!text_resource_id().empty()) keyboard_input_title = language_manager::get_string(title_resource_id_);
  if (!text_resource_id().empty()) keyboard_input_description = language_manager::get_string(description_resource_id_);
}

// --- UIScrollablePanel -------------------------------------------------------------------------------

UIScrollablePanel::UIScrollablePanel(UIScreen* owner, Vector2 position, PanelOrientation o) : UIPanel(owner) {
  set_position(position);
  orientation = o;
  page_rect = Rectangle(0, 0, services().screen_width, services().screen_height);
  clip_rect = Rectangle(0, 0, services().screen_width, services().screen_height);
  flick_effect_ = make_ref<FlickEffect>(Vector2());
  flick_effect_->active = false;
  flick_effect_->auto_delete_on_end = false;
  effects_blender.add(flick_effect_);
  on_screen_start.add(UIEvent::Handler::bind<UIScrollablePanel, &UIScrollablePanel::on_screen_start_handler>(this));
}

UIScrollablePanel::~UIScrollablePanel() {
  if (connected_slider_)
    connected_slider_->on_value_changed.remove(
        UIEvent::Handler::bind<UIScrollablePanel, &UIScrollablePanel::slider_value_changed>(this));
}

Rectangle UIScrollablePanel::page_rect_in_units() const {
  return Rectangle((i32)pixels_to_units_x((f32)page_rect.x), (i32)pixels_to_units_y((f32)page_rect.y),
                   (i32)pixels_to_units_x((f32)page_rect.width), (i32)pixels_to_units_y((f32)page_rect.height));
}

void UIScrollablePanel::set_page_rect_in_units(const Rectangle& r) {
  page_rect = Rectangle((i32)units_to_pixels_x((f32)r.x), (i32)units_to_pixels_y((f32)r.y),
                        (i32)units_to_pixels_x((f32)r.width), (i32)units_to_pixels_y((f32)r.height));
}

Rectangle UIScrollablePanel::clip_rect_in_units() const {
  return Rectangle((i32)pixels_to_units_x((f32)clip_rect.x), (i32)pixels_to_units_y((f32)clip_rect.y),
                   (i32)pixels_to_units_x((f32)clip_rect.width), (i32)pixels_to_units_y((f32)clip_rect.height));
}

void UIScrollablePanel::set_clip_rect_in_units(const Rectangle& r) {
  clip_rect = Rectangle((i32)units_to_pixels_x((f32)r.x), (i32)units_to_pixels_y((f32)r.y),
                        (i32)units_to_pixels_x((f32)r.width), (i32)units_to_pixels_y((f32)r.height));
}

void UIScrollablePanel::update(const BrainGameTime& t) {
  UIPanel::update(t);
  const i32 sw = services().screen_width, sh = services().screen_height;
  if (clip_to_parent) {
    UIControl* pc = parent()->as_control();
    clip_rect = pc ? pc->bounding_box().to_rect() : Rectangle(0, 0, sw, sh);
    clip_rect.height -= (i32)units_to_pixels_y(bottom_margin);
    if (clip_rect.x + clip_rect.width > sw) clip_rect.width = sw - clip_rect.x;
    if (clip_rect.y + clip_rect.height > sh) clip_rect.height = sh - clip_rect.y;
    page_rect = clip_rect;
  }
  InputBase& in = *screen_owner->input();
  previous_state = state;
  if ((state == PanState::Flicking && !flick_effect_->active) || (state != PanState::Flicking && in.none()))
    state = PanState::None;

  if ((clip_to_parent && parent()->check_cursor_inside()) || !clip_to_parent) {
    if ((orientation == PanelOrientation::Horizontal && in.has(InputBase::HorizontalDrag)) ||
        (orientation == PanelOrientation::Vertical && in.has(InputBase::VerticalDrag))) {
      if (state == PanState::None || state == PanState::Flicking) state = PanState::DragStart;
    }
  }
  if (state != PanState::None && state != PanState::Flicking && in.has(InputBase::DragComplete))
    state = PanState::DragEnd;

  // The right stick scrolls too (pad mode), at a steady speed, where the finger drags and flicks.
  if (GamePadInput* pad = InputBase::gamepad(); pad && services().settings.use_gamepad && !services().settings.use_mouse &&
                                                  ((clip_to_parent && parent()->check_cursor_inside()) || !clip_to_parent)) {
    Vector2 rs = pad->right_thumb();
    f32 axis = orientation == PanelOrientation::Vertical ? rs.y : -rs.x;  // stick up/left shows what is above/left
    if (axis != 0 && state != PanState::Dragging) {
      stop_flick();
      state = PanState::None;
      f32 step = axis * (f32)sh * 1.5f * (f32)t.elapsed_real().total_ms() / 1000.0f;
      if (orientation == PanelOrientation::Horizontal) {
        f32 x_max = fabsf(size_in_pixels().width - parent_size_in_pixels().width) * -1;
        f32 x = position_in_pixels().x + step;
        x = x > 0 ? 0 : x < x_max ? x_max : x;
        if (x != position_in_pixels().x) {
          set_position_in_pixels(Vector2(x, position_in_pixels().y));
          update_layout();
          on_scroll(this);
        }
      } else {
        f32 y_max = fabsf(size_in_pixels().height - (f32)page_rect.height) * -1;
        f32 y = position_in_pixels().y + step;
        y = y > 0 ? 0 : y < y_max ? y_max : y;
        if (y != position_in_pixels().y) {
          set_position_in_pixels(Vector2(position_in_pixels().x, y));
          update_layout();
          on_scroll(this);
        }
      }
    }
  }

  if (state == PanState::DragStart) {
    pan_elapsed_time = 0;
    pan_distance = 0;
    pan_start_position = in.motion_position;
    previous_position = position();
    state = PanState::Dragging;
  }

  if (state == PanState::Dragging) {
    pan_elapsed_time += t.elapsed_real().total_ms();
    last_offset = in.motion_position - pan_start_position;
    if (last_offset != Vector2()) {
      pan_distance += last_offset.length();
      if (orientation == PanelOrientation::Horizontal) {
        f32 x = position_in_pixels().x + last_offset.x;
        if (x > 0) {
          x = 0;
          stop_flick();
        }
        f32 x_max = fabsf(size_in_pixels().width - parent_size_in_pixels().width) * -1;
        if (x < x_max) {
          x = x_max;
          stop_flick();
        }
        set_position_in_pixels(Vector2(x, position_in_pixels().y));
        pan_start_position = in.motion_position;
        update_layout();
        on_scroll(this);
      }
      if (orientation == PanelOrientation::Vertical &&
          ((last_offset.y < 0 && !at_end()) || (last_offset.y > 0 && !at_beginning()))) {
        f32 y = position_in_pixels().y + last_offset.y;
        if (y > 0) {
          y = 0;
          stop_flick();
        }
        f32 y_max = fabsf(size_in_pixels().height - (f32)page_rect.height) * -1;
        if (y < y_max) {
          y = y_max;
          stop_flick();
        }
        set_position_in_pixels(Vector2(position_in_pixels().x, y));
        pan_start_position = in.motion_position;
        update_layout();
        on_scroll(this);
      }
    }
  }

  if (state == PanState::DragEnd) {
    // pan_distance is a sum of lengths, so the "< 0" half never holds (as in the original).
    if (pan_distance > 20.0f && ((pan_distance < 0 && !at_end()) || (pan_distance > 0 && !at_beginning()))) {
      state = PanState::Flicking;
      f32 speed = last_offset.length() / (f32)t.elapsed_real().total_ms();
      Vector2 pan = last_offset;
      if (pan != Vector2()) {
        pan = pan.normalized();
        pan = pan * speed;
        pan = pan * 1000.0f;
        if (orientation == PanelOrientation::Horizontal) pan = Vector2(pan.x, 0);
        if (orientation == PanelOrientation::Vertical) pan = Vector2(0, pan.y);
        flick_effect_->reset(pan);
        flick_effect_->active = true;
      }
    } else {
      state = PanState::None;
    }
  }

  if (state == PanState::Flicking) {
    if (orientation == PanelOrientation::Horizontal) {
      f32 x = position_in_pixels().x;
      f32 x_max = fabsf(size_in_pixels().width - parent_size_in_pixels().width) * -1;
      if (x > 0) {
        x = 0;
        state = PanState::None;
      }
      if (x < x_max) {
        x = x_max;
        state = PanState::None;
      }
      if (state == PanState::None) {
        stop_flick();
        set_position_in_pixels(Vector2(x, position_in_pixels().y));
        pan_start_position = in.motion_position;
        update_layout();
      }
      on_scroll(this);
    }
    if (orientation == PanelOrientation::Vertical && !at_end()) {
      f32 y = position_in_pixels().y;
      f32 y_max = fabsf(size_in_pixels().height - (f32)page_rect.height) * -1;
      if (y > 0) {
        y = 0;
        state = PanState::None;
      }
      if (y < y_max) {
        y = y_max;
        state = PanState::None;
      }
      if (state == PanState::None) {
        stop_flick();
        set_position_in_pixels(Vector2(position_in_pixels().x, y));
        pan_start_position = in.motion_position;
        update_layout();
      }
      on_scroll(this);
    }
  }

  if (orientation == PanelOrientation::Horizontal) {
    if (position().x > 0) {
      set_position(Vector2(0, position().y));
      stop_flick();
      on_scroll(this);
    }
    if (fabsf(position().x) > fabsf(width() - parent_size().width)) {
      set_position(Vector2(width() - parent_size().width, 0));  // the sign and the reset y are the original's
      stop_flick();
      on_scroll(this);
    }
  } else {
    if (position().y > 0) {
      set_position(Vector2(position().x, 0));
      stop_flick();
      on_scroll(this);
    }
    if (fabsf(position().y) > fabsf(height() - parent_size().height)) {
      set_position(Vector2(0, parent_size().height - height()));
      stop_flick();
      on_scroll(this);
    }
  }
  if (connected_slider_) connected_slider_->set_value(-position().y);
}

void UIScrollablePanel::stop_flick() {
  flick_effect_->active = false;
  state = PanState::None;
}

bool UIScrollablePanel::at_beginning() const {
  if (orientation == PanelOrientation::Horizontal) return position().x == 0;
  return position().y == 0;
}

bool UIScrollablePanel::at_end() const {
  if (orientation == PanelOrientation::Horizontal) {
    if (width() - parent_size().width < 0) return true;
    return fabsf(position().x) + 0.5f >= fabsf(width() - parent_size().width);
  }
  if (height() - parent_size().height < 0) return true;
  return fabsf(position().y) + 0.5f >= fabsf(height() - parent_size().height);
}

bool UIScrollablePanel::at_bound(BoundType b) const {
  const f32 threshold = 0.01f;
  f32 x = fabsf(position_in_pixels().x), y = fabsf(position_in_pixels().y);
  f32 x_max = fabsf(size_in_pixels().width - screen_owner->size_in_pixels().width);
  f32 y_max = fabsf(size_in_pixels().height - (f32)page_rect.height);
  if (orientation == PanelOrientation::Horizontal) {
    if (b == BoundType::Left) return x < threshold;
    if (b == BoundType::Right) return x > x_max - threshold;
  } else {
    if (b == BoundType::Up) return y < threshold;
    if (b == BoundType::Down) return y > y_max - threshold;
  }
  return false;
}

void UIScrollablePanel::begin_draw() {
  UIPanel::begin_draw();
  if (!clip_to_parent) return;
  screen_owner->suspend_draw();
  // The original drew with XNA's default viewport projection and a scissor in backbuffer pixels, which
  // equal screen pixels at the HD size it shipped at. Here the screen can be scaled into the viewport,
  // so the batch uses the screen projection and the scissor is mapped to viewport pixels.
  const Services& sv = services();
  f32 sx = (f32)sv.viewport.width / (f32)sv.screen_width, sy = (f32)sv.viewport.height / (f32)sv.screen_height;
  Rectangle sc((i32)(sv.viewport.x + clip_rect.x * sx), (i32)(sv.viewport.y + clip_rect.y * sy),
               (i32)(clip_rect.width * sx), (i32)(clip_rect.height * sy));
  sv.device->set_scissor(true, sc);
  SpriteBatchState st;  // Begin(Immediate, AlphaBlend, CurrentSampler, null, scissor rasterizer)
  st.sort = SpriteSortMode::Immediate;
  st.blend = BlendMode::AlphaBlend;
  st.transform = sv.render_transform;
  sprite_batch().begin(st);
}

void UIScrollablePanel::end_draw() {
  UIPanel::end_draw();
  if (!clip_to_parent) return;
  sprite_batch().end();
  services().device->set_scissor(false, Rectangle());
  screen_owner->resume_draw();
}

void UIScrollablePanel::set_scroll(f32 value) {
  if (orientation == PanelOrientation::Horizontal) {
    set_position(Vector2(-value, position().y));
    if (connected_slider_) connected_slider_->set_value(-position().x);
  } else {
    set_position(Vector2(position().x, -value));
    if (connected_slider_) connected_slider_->set_value(-position().y);
  }
  on_scroll(this);
}

void UIScrollablePanel::connect_slider(Ref<UISlider> slider) {
  UIEvent::Handler h = UIEvent::Handler::bind<UIScrollablePanel, &UIScrollablePanel::slider_value_changed>(this);
  if (connected_slider_) connected_slider_->on_value_changed.remove(h);
  connected_slider_ = move(slider);
  connected_slider_->on_value_changed.add(h);
  connected_slider_->min_value = 0;
  connected_slider_->max_value = height() - parent_size().height;
}

}  // namespace brain
