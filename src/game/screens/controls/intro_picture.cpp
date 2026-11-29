#include "screens/controls/intro_picture.h"

#include "effects/game_effects.h"
#include "game_services.h"
#include "ui/screen.h"
#include "resources/resource_manager.h"

namespace snails {

// --- UISnailsTitle -----------------------------------------------------------------------------------

UISnailsTitle::UISnailsTitle(UIScreen* owner) : UIControl(owner) {
  on_after_initialize_from_content.add(
      UIEvent::Handler::bind<UISnailsTitle, &UISnailsTitle::on_after_initialize_from_content_handler>(this));
  set_parent_alignment(align::Horizontaly);
  hide_effect = make_ref<PopOutEffect>(Vector2(1.2f, 1.2f), 6.0f);
  img_leaf_ = make_ref<UIImage>(owner);
  img_leaf_->set_parent_alignment(align::HorizontalyVertically);
  img_leaf_->drop_shadow = false;
  controls().add(img_leaf_);
  set_mode(TitleMode::Leaf);
  set_size(img_leaf_->size());
  set_accept_controller_input(false);
  shake_timer_ = make_ref<UITimer>(owner);
  shake_timer_->snooze = true;
  shake_timer_->on_timer.add(UIEvent::Handler::bind<UISnailsTitle, &UISnailsTitle::on_shake_timer>(this));
  controls().add(shake_timer_);
  on_screen_start.add(UIEvent::Handler::bind<UISnailsTitle, &UISnailsTitle::on_screen_start_handler>(this));
  with_shake = true;
}

void UISnailsTitle::set_mode(TitleMode m) {
  mode_ = m;
  const char* res = m == TitleMode::Leaf ? "spriteset/common-elements-1/SnailsLeafTitle" : "spriteset/common-elements-1/SnailsLogTitle";
  img_leaf_->set_sprite(services().resources->sprite(res, CACHE_STATIC));
}

void UISnailsTitle::on_shake_timer(UIControl*) {
  f32 s = original_scale_.x;
  set_effect(make_ref<SquashEffect>(0.85f * s, 1.2f * s, 0.02f * s, blend_color(), original_scale_));
  shake_timer_->time = 5000 + services().rand.next(5000);
}

void UISnailsTitle::on_screen_start_handler(UIControl*) {
  set_scale(original_scale_);
  shake_timer_->time = 5000 + services().rand.next(5000);
  shake_timer_->reset();
  shake_timer_->enabled = with_shake;
}

void UISnailsTitle::on_after_initialize_from_content_handler(UIControl*) {
  original_scale_ = scale();
  f32 s = scale().x;
  show_effect = make_ref<SquashEffect>(0.8f * s, 4.0f * s, 0.03f * s, blend_color(), scale());
}

// --- UIIntroPicture ----------------------------------------------------------------------------------

static constexpr u8 BKG_ALPHA = 120;
static constexpr f32 CLOUD1_SPEED = 0.08f, CLOUD2_SPEED = 0.1f, CLOUD3_SPEED = 0.05f, SUNLIGHT_SPEED = 0.008f;
static constexpr i32 BB_IDX_SUN = 2, BB_IDX_CROWN = 3, BB_CROWN_COUNT = 4;

static Ref<UIImage> temp_image(UIScreen* owner, const char* res) {
  return make_ref<UIImage>(owner, StrView(res), StrView(CACHE_TEMPORARY));
}

UIIntroPicture::UIIntroPicture(UIScreen* owner) : UIControl(owner) {
  img_sky_ = temp_image(owner, "spriteset/intro2-2/Sky");
  img_sky_->set_size_mode(ImageSizeMode::Stretch);
  img_sky_->name = "_imgSky";
  controls().add(img_sky_);
  img_sun_light_ = temp_image(owner, "spriteset/intro2-2/SunLight");
  img_sun_light_->set_scale(Vector2(5, 5));
  img_sun_light_->name = "SunLight";
  controls().add(img_sun_light_);
  img_sun_ = temp_image(owner, "spriteset/intro2-2/Sun");
  controls().add(img_sun_);
  img_cloud1_ = temp_image(owner, "spriteset/intro2-2/Cloud1");
  controls().add(img_cloud1_);
  img_cloud2_ = temp_image(owner, "spriteset/intro2-2/Cloud2");
  controls().add(img_cloud2_);
  img_cloud3_ = temp_image(owner, "spriteset/intro2-2/Cloud3");
  controls().add(img_cloud3_);
  img_frame_ = temp_image(owner, "spriteset/intro2-1/Frame");
  img_frame_->set_parent_alignment(align::Bottom);
  img_frame_->margins.set_bottom(-1);
  controls().add(img_frame_);
  img_crown_shine_ = temp_image(owner, "spriteset/intro2-2/CrownShine");
  img_crown_shine_->on_last_frame.add(Delegate<void()>::bind<UIIntroPicture, &UIIntroPicture::crown_shine_on_last_frame>(this));
  controls().add(img_crown_shine_);

  bkg_panel_ = make_ref<UIPanel>(owner);
  bkg_panel_->background_color = Color(0, 0, 0, 0);
  bkg_panel_->set_visible(false);
  bkg_panel_->use_blend_color_on_background = true;
  bkg_panel_->can_be_scaled = false;
  bkg_panel_->set_size(owner->size);
  bkg_panel_->show_effect = make_ref<ColorEffect>(Color(0, 0, 0, 0), Color(0, 0, 0, BKG_ALPHA), 0.05f, false);
  bkg_panel_->hide_effect = make_ref<ColorEffect>(Color(0, 0, 0, BKG_ALPHA), Color(0, 0, 0, 0), 0.05f, false);
  controls().add(bkg_panel_);

  game_title_ = make_ref<UISnailsTitle>(owner);
  game_title_->set_mode(UISnailsTitle::TitleMode::Leaf);
  game_title_->set_position(Vector2(0, 300));
  controls().add(game_title_);
  set_size(owner->size);
  img_sky_->set_size(size());
  set_accept_controller_input(false);
  on_initialize_from_content.add(UIEvent::Handler::bind<UIIntroPicture, &UIIntroPicture::on_initialize_from_content_handler>(this));
}

void UIIntroPicture::initialize_from_content() {
  UIControl::initialize_from_content();
  UIControl::initialize_from_content("UIIntroPicture");
}

void UIIntroPicture::on_initialize_from_content_handler(UIControl*) {
  game_title_->set_scale(content_vector2("titleScale", game_title_->scale()));
}

void UIIntroPicture::load() {
  img_cloud1_->set_position(Vector2(200, 1000));
  img_cloud2_->set_position(Vector2(4000, 2250));
  img_cloud3_->set_position(Vector2(7500, 1600));
}

BoundingSquare UIIntroPicture::frame_area(i32 idx) const {
  const BoundingSquare& px = img_frame_->sprite()->bounding_boxes[(u32)idx];
  return BoundingSquare(pixels_to_units(px.upper_left), pixels_to_units(px.lower_right));
}

void UIIntroPicture::initialize() {
  place_crown_shine();
  if (!img_frame_->sprite()) return;
  BoundingSquare sun = frame_area(BB_IDX_SUN);
  img_sun_->set_position(img_frame_->position() + Vector2(sun.left() * img_sun_->scale().x, sun.top() * img_sun_->scale().y));
  img_sun_light_->set_position(img_sun_->position());
}

void UIIntroPicture::update(const BrainGameTime& t) {
  update_cloud(*img_cloud1_, CLOUD1_SPEED, t);
  update_cloud(*img_cloud2_, CLOUD2_SPEED, t);
  update_cloud(*img_cloud3_, CLOUD3_SPEED, t);
  img_sun_light_->rotation += SUNLIGHT_SPEED * (f32)t.elapsed_game().total_ms();
}

void UIIntroPicture::update_cloud(UIImage& cloud, f32 speed, const BrainGameTime& t) {
  cloud.set_position(cloud.position() + Vector2(speed * (f32)t.elapsed_game().total_ms(), 0.0f));
  if (cloud.position().x > (f32)MAX_SCREEN_UNITS) cloud.set_position(Vector2(-cloud.width(), cloud.position().y));
}

void UIIntroPicture::place_crown_shine() {
  if (!img_frame_->sprite()) return;
  i32 idx = services().rand.next(BB_CROWN_COUNT) + BB_IDX_CROWN;
  const BoundingSquare& bb = img_frame_->sprite()->bounding_boxes[(u32)idx];
  img_crown_shine_->set_position(img_frame_->position() +
                                 pixels_to_units(Vector2(bb.left(), bb.top()) * img_crown_shine_->scale()));
}

void UIIntroPicture::reset_background_alpha() {
  bkg_panel_->background_color = Color(0, 0, 0, 0);
  bkg_panel_->set_blend_color(Color(0, 0, 0, 0));
  bkg_panel_->set_visible(false);
}

void UIIntroPicture::set_background_alpha() {
  bkg_panel_->background_color = Color(0, 0, 0, BKG_ALPHA);
  bkg_panel_->set_blend_color(Color(0, 0, 0, BKG_ALPHA));
  bkg_panel_->set_visible(true);
}

Ref<UIIntroPicture::SaveState> UIIntroPicture::get_save_state() const {
  Ref<SaveState> s = make_ref<SaveState>();
  s->cloud1_pos = img_cloud1_->position();
  s->cloud2_pos = img_cloud2_->position();
  s->cloud3_pos = img_cloud3_->position();
  s->sun_light_rot = img_sun_light_->rotation;
  return s;
}

void UIIntroPicture::set_save_state(const SaveState* s) {
  if (!s) return;
  img_cloud1_->set_position(s->cloud1_pos);
  img_cloud2_->set_position(s->cloud2_pos);
  img_cloud3_->set_position(s->cloud3_pos);
  img_sun_light_->rotation = s->sun_light_rot;
}

// --- UIMainMenuBodyPanel -----------------------------------------------------------------------------

UIMainMenuBodyPanel::UIMainMenuBodyPanel(UIScreen* owner) : UIPanel(owner) {
  set_parent_alignment(align::Horizontaly);
  set_size(Size((f32)MAX_SCREEN_UNITS, 7000.0f));
}

void UIMainMenuBodyPanel::initialize_from_content() {
  UIPanel::initialize_from_content();
  UIControl::initialize_from_content("UIMainMenuBodyPanel");
}

}  // namespace snails
