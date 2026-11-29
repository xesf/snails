#include "ui/controls.h"

#include "game_services.h"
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

}  // namespace brain
