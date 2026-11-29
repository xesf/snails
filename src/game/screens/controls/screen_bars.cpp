#include "screens/controls/screen_bars.h"

#include "consts.h"
#include "core/log.h"
#include "resources/resource_manager.h"
#include "snails_game.h"

namespace snails {

// --- UIFooterMessage ---------------------------------------------------------------------------------

UIFooterMessage::UIFooterMessage(UIScreen* owner) : UIControl(owner) {
  lbl_message_ = make_ref<UISpriteFontLabel>(owner);
  controls().add(lbl_message_);
  set_parent_alignment(align::Bottom);
  speed_ = SPEED;
  set_position(Vector2(pixels_to_units_x((f32)services().screen_width / 1.5f), 0.0f));
  on_language_changed.add(UIEvent::Handler::bind<UIFooterMessage, &UIFooterMessage::on_language_changed_handler>(this));
  set_accept_controller_input(false);
  // The "fonts/footerMessageWP" variant was for WP7, iOS and Android.
  lbl_message_->font = services().resources->sprite_font("fonts/footerMessage", CACHE_STATIC);
  lbl_message_->set_blend_color(Color::white());
}

void UIFooterMessage::on_language_changed_handler(UIControl*) {
  if (SnailsGame* g = SnailsGame::instance()) build_message(g->footer_messages());
}

void UIFooterMessage::initialize() {
  set_position(screen_owner->navigator()->global_cache.get_vector2(global_cache_keys::FOOTER_MESSAGE_POSITION, position()));
  if (SnailsGame* g = SnailsGame::instance()) build_message(g->footer_messages());
  bring_to_front();
}

void UIFooterMessage::update(const BrainGameTime& t) {
  if (lbl_message_->text().empty()) return;
  set_position(position() - Vector2((f32)(speed_ * t.elapsed_real().total_ms()), 0.0f));
  if (position().x + size().width < 0)
    set_position(Vector2(pixels_to_units_x((f32)services().screen_width), position().y));
  screen_owner->navigator()->global_cache.set_vector2(global_cache_keys::FOOTER_MESSAGE_POSITION, position());
}

void UIFooterMessage::build_message(const Array<String>& messages) {
  String s;
  for (u32 i = 0; i < messages.size(); ++i) {
    s.append(messages[i]);
    if (i + 1 < messages.size()) s.append("      ");
  }
  lbl_message_->set_text(s);
  set_size(lbl_message_->size());
}

// --- UIAsync -----------------------------------------------------------------------------------------

UIAsync::UIAsync(UIScreen* owner) : UIControl(owner) {
  enabled = false;
  minimum_time_timer_ = make_ref<UITimer>(owner);
  minimum_time_timer_->enabled = false;
  minimum_time_timer_->time = 0;
  minimum_time_timer_->on_timer.add(UIEvent::Handler::bind<UIAsync, &UIAsync::on_minimum_time>(this));
  minimum_time_timer_->snooze = false;
  controls().add(minimum_time_timer_);
}

void UIAsync::add_operation(AsyncOperation* op) {
  if (!op) {
    BRAIN_LOG_ERROR("Async operation cannot be null.");
    return;
  }
  processor.operations.push(op);
}

void UIAsync::start_load() {
  // BrainGame.HddAccessIcon.Visible = true: the port has no storage-access icon.
  enabled = true;
  processor.begin();
  minimum_time_timer_->enabled = with_minimum_time();
  minimum_time_timer_->reset();
  can_end_ = !with_minimum_time();
}

void UIAsync::update(const BrainGameTime&) {
  if (enabled && !processor.is_loading() && can_end_) operation_ended();
}

void UIAsync::operation_ended() {
  enabled = false;
  on_async_operation_ended(this);
}

// --- UIInstructionLabel ------------------------------------------------------------------------------

UIInstructionLabel::UIInstructionLabel(UIScreen* owner, LabelActionTypes type) : UIControl(owner) {
  lbl_caption_ = make_ref<UISpriteFontLabel>(owner, StrView("fonts/instructionLabel"), StrView(""));
  lbl_caption_->set_parent_alignment(align::Vertically);
  lbl_caption_->drop_shadow = true;
  lbl_caption_->shadow_distance = Vector2(1.0f, 1.0f);
  lbl_caption_->shadow_color = Color::black();
  controls().add(lbl_caption_);
  img_icon_ = make_ref<UIImage>(owner);
  img_icon_->set_parent_alignment(align::Vertically);
  controls().add(img_icon_);
  set_parent_alignment(align::Vertically);
  set_label_type(type);
  resize_control();
}

void UIInstructionLabel::set_controller_key(ControllerKeys k) {
  controller_key_ = k;
  const char* id = nullptr;
  switch (k) {
    case ControllerKeys::A: id = "A"; break;
    case ControllerKeys::B: id = "B"; break;
    case ControllerKeys::LeftStick:
    case ControllerKeys::RightStick: id = "AnalogStick"; break;
    case ControllerKeys::LeftRight: id = "DPad"; break;
    default: break;
  }
  if (id) img_icon_->set_sprite(services().resources->sprite("spriteset/controller-buttons", id, CACHE_STATIC));
}

void UIInstructionLabel::set_label_type(LabelActionTypes t) {
  using L = LabelActionTypes;
  using K = ControllerKeys;
  label_type_ = t;
  struct Entry { const char* caption; K key; };
  static const Entry entries[] = {
      {"Select", K::A},       {"Back", K::B},       {"Tune Up/Down", K::LeftStick}, {"Adjust Size", K::LeftStick},
      {"Accept", K::A},       {"Toggle", K::LeftRight}, {"Continue", K::A},        {"Start", K::A},
      {"Next Stage", K::A},   {"Quit", K::B},       {"Retry", K::A}};
  static_assert(sizeof(entries) / sizeof(entries[0]) == (u32)L::Retry + 1, "one entry per label type");
  const Entry& e = entries[(u32)t];
  lbl_caption_->set_text(e.caption);
  set_controller_key(e.key);
  resize_control();
}

void UIInstructionLabel::resize_control() {
  img_icon_->set_position(Vector2(0, 0));
  lbl_caption_->set_position(Vector2(img_icon_->size().width + 50.0f, 0.0f));
  f32 h = img_icon_->size().height > lbl_caption_->size().height ? img_icon_->size().height : lbl_caption_->size().height;
  set_size(Size(lbl_caption_->position().x + lbl_caption_->size().width, h));
}

// --- UIInstructionBar --------------------------------------------------------------------------------

UIInstructionBar::UIInstructionBar(UIScreen* owner) : UIControl(owner) {
  set_parent_alignment(align::Bottom | align::Horizontaly);
  margins.set_bottom(-50.0f);
  background_color = colors::InstructionBarBackground;
  set_size(Size(owner->size.width, 600.0f));
  set_accept_controller_input(false);
  reposition_labels();
}

bool UIInstructionBar::visible() const { return UIControl::visible() && any_label_visible(); }

void UIInstructionBar::set_visible(bool v) {
  if (UIControl::visible() != v) {
    UIControl::set_visible(v);
    if (UIControl::visible()) hide_all_labels();  // shown again: a reset
  }
}

void UIInstructionBar::add_label(UIInstructionLabel::LabelActionTypes t) {
  Ref<UIInstructionLabel> label = make_ref<UIInstructionLabel>(screen_owner, t);
  controls().add(label);
  labels_.push(label);
  reposition_labels();
}

void UIInstructionBar::reposition_labels() {
  f32 total = 0;
  for (const Ref<UIInstructionLabel>& l : labels_)
    if (l->visible()) total += l->size().width + LABEL_SPACE;
  f32 x = size().width / 2 - total / 2;
  for (const Ref<UIInstructionLabel>& l : labels_)
    if (l->visible()) {
      l->set_position(Vector2(x, 0));
      x += l->size().width + LABEL_SPACE;
    }
}

bool UIInstructionBar::any_label_visible() const {
  for (const Ref<UIInstructionLabel>& l : labels_)
    if (l->visible()) return true;
  return false;
}

void UIInstructionBar::show_label(UIInstructionLabel::LabelActionTypes t) {
  for (const Ref<UIInstructionLabel>& l : labels_)
    if (l->label_type() == t) {
      l->set_visible(true);
      return;
    }
  add_label(t);
  order_labels();
}

void UIInstructionBar::hide_label(UIInstructionLabel::LabelActionTypes t) {
  for (const Ref<UIInstructionLabel>& l : labels_)
    if (l->label_type() == t) {
      l->set_visible(false);
      return;
    }
}

void UIInstructionBar::hide_all_labels() {
  for (const Ref<UIInstructionLabel>& l : labels_) l->set_visible(false);
}

void UIInstructionBar::order_labels() {
  // Moves B-button labels to the end. The original indexed both lists with the controls' index; the
  // bar holds only labels, so the two match.
  for (u32 i = 0; i < controls().count(); ++i) {
    if (i >= labels_.size()) break;
    Ref<UIInstructionLabel> label = labels_[i];
    if (controls()[i] != label.get() || label->controller_key() != UIInstructionLabel::ControllerKeys::B) continue;
    labels_.remove_at(i);
    labels_.push(label);
    Ref<UIControl> keep(label.get());
    controls().remove_at(i);
    controls().add(keep);
  }
}

}  // namespace snails
