#include "screens/snails_screen.h"

#include "stages/stage.h"

#include "configuration/game_settings.h"
#include "localization/language_manager.h"
#include "resources/resource_manager.h"
#include "snails_game.h"

namespace snails {

bool is_trial() { return settings().gameplay_mode == GameplayMode::Demo; }

void SnailsScreen::set_background_type(ScreenBackgroundType t) {
  background_type_ = t;
  switch (t) {
    case ScreenBackgroundType::None: background_image = nullptr; break;
    case ScreenBackgroundType::Image:
      background_image = services().resources->sprite("spriteset/menus-background", "MenusBackground", CACHE_TEMPORARY);
      background_image_mode = ScreenBackgroundImageMode::FitToScreen;
      break;
    case ScreenBackgroundType::Leafs:
      if (!leafs_) {
        leafs_ = make_ref<LeafTransition>(LeafTransition::State::ClosedStopped);
        leafs_->load_content();
      }
      background_image = nullptr;
      break;
  }
}

void SnailsScreen::on_load() {
  set_background_type(ScreenBackgroundType::None);
  cursor_mode = settings().menu_cursor_mode;
  on_gameplay_mode_changed.add(UIControl::UIEvent::Handler::bind<SnailsScreen, &SnailsScreen::on_gameplay_mode_changed_handler>(this));
  ib_inst_bar_ = make_ref<UIInstructionBar>(this);
  if (settings().show_the_instruction_bar) controls().add(ib_inst_bar_);
  async_load_ = make_ref<UIAsync>(this);
  controls().add(async_load_);
  footer_message = make_ref<UIFooterMessage>(this);
  footer_message->set_visible(false);  // only the main and options screens show it
  if (settings().show_footer_message) controls().add(footer_message);
  on_before_controls_draw.add(UIControl::UIEvent::Handler::bind<SnailsScreen, &SnailsScreen::on_before_controls_draw_handler>(this));

  bool hd = settings().presentation() == GameSettings::PresentationType::HD;
  img_trial_ = make_ref<UIImage>(this, StrView("spriteset/common-elements-1/Trial"), StrView(CACHE_STATIC));
  img_trial_->on_gameplay_mode_changed.add(UIControl::UIEvent::Handler::bind<SnailsScreen, &SnailsScreen::on_gameplay_mode_changed_handler>(this));
  img_trial_->set_position(Vector2(9290.0f, 800.0f));
  if (hd) {
    img_trial_->set_effect(make_ref<ScaleEffect>(Vector2(1, 1), 0.2f, Vector2(0.95f, 0.95f), true));
  } else {
    img_trial_->set_scale(Vector2(0.7f, 0.7f));
    img_trial_->set_effect(make_ref<ScaleEffect>(img_trial_->scale(), 0.2f, Vector2(0.65f, 0.65f), true));
  }
  img_trial_->rotation = 15.0f;
  img_trial_->set_accept_controller_input(true);
  img_trial_->on_accept.add(UIControl::UIEvent::Handler::bind<SnailsScreen, &SnailsScreen::img_trial_on_accept>(this));
  controls().add(img_trial_);

  img_rate_ = make_ref<UIImage>(this, StrView("spriteset/common-elements-1/RateIconEN"), StrView(CACHE_STATIC));
  img_rate_->set_position(Vector2(850.0f, 850.0f));
  if (hd) {
    img_rate_->set_effect(make_ref<ScaleEffect>(Vector2(1, 1), 0.2f, Vector2(0.95f, 0.95f), true));
  } else {
    img_rate_->set_scale(Vector2(0.7f, 0.7f));
    img_rate_->set_effect(make_ref<ScaleEffect>(img_rate_->scale(), 0.2f, Vector2(0.65f, 0.65f), true));
  }
  img_rate_->rotation = -15.0f;
  img_rate_->set_accept_controller_input(true);
  img_rate_->on_accept.add(UIControl::UIEvent::Handler::bind<SnailsScreen, &SnailsScreen::img_rate_on_accept>(this));
  img_rate_->on_language_changed.add(UIControl::UIEvent::Handler::bind<SnailsScreen, &SnailsScreen::img_rate_on_language_changed>(this));
  controls().add(img_rate_);
  show_trial_tag = false;
  show_rate_tag = false;
  use_audible_sounds_bounding_box = false;
  initialize_rate_icon_for_locale();
}

void SnailsScreen::initialize_rate_icon_for_locale() {
  String res = language_manager::get_string("IMG_RATE");
  img_rate_->set_sprite(services().resources->sprite(res, CACHE_STATIC));
}

void SnailsScreen::img_trial_on_accept(UIControl*) {
  if (is_trial() && settings().with_app_store) navigate_to_purchase();
}

void SnailsScreen::on_gameplay_mode_changed_handler(UIControl*) { img_trial_->set_visible(is_trial() && show_trial_tag); }

void SnailsScreen::on_before_controls_draw_handler(UIControl*) {
  if (background_type_ == ScreenBackgroundType::Leafs && leafs_) leafs_->draw(sprite_batch());
  if (with_blur_effect) draw_pause_transition();
}

void SnailsScreen::update_pause_transition(const BrainGameTime& t) {
  PauseTransition& p = pause_;
  f64 ms = t.elapsed_real().total_ms();
  if (p.ended) {
    if (p.fading_out) {
      p.alpha -= 0.01f * (f32)ms;
      if (p.alpha < 0) {
        p.fading_out = false;
        p.is_transition_out = true;
        on_blur_effect_fade_ended();
      }
    }
    return;
  }
  p.time += ms;
  if (p.time > 10) {  // BLUR_ITERATION_TIME
    p.counter++;
    p.time = 0;
    if (p.counter > 6) {  // BLUR_ITERATIONS
      p.ended = true;
      p.is_transition_out = false;
      on_blur_effect_ended();
    }
  }
}

void SnailsScreen::draw_pause_transition() {
  Stage* st = Stage::current();
  end_draw();  // the stage opens its own batches
  if (st && !navigator()->is_screen_active_below(this)) st->draw();
  begin_draw(BlendMode::AlphaBlend);
  Color veil{0, 0, 0, (u8)(200 * (pause_.alpha < 0 ? 0 : pause_.alpha))};
  sprite_batch().draw(services().rect_texture, Rectangle(0, 0, services().screen_width, services().screen_height), nullptr, veil);
}

void SnailsScreen::on_start() {
  UIScreen::on_start();
  if (leafs_) leafs_->initialize();
  services().clear_color = colors::BBDefaultColor;
  pause_ = PauseTransition();
  footer_message->initialize();
  navigator()->global_cache.set_int(global_cache_keys::CURRENT_SCREEN, (i64)screen_type_);
  img_trial_->set_visible(is_trial() && show_trial_tag);
  img_trial_->bring_to_front();
  img_rate_->set_visible(settings().supports_rating && show_rate_tag);
  img_rate_->bring_to_front();
  if (services().samples) services().samples->use_audible_bounding_square = use_audible_sounds_bounding_box;
}

void SnailsScreen::disable_input() {
  ib_inst_bar_->hide_all_labels();
  accept_controller_input_ = false;
  Cursor* c = services().cursor;
  if (c) {
    c->set_visible(cursor_mode != CursorMode::SnapToControl);
    if (!settings().cursor_shown()) c->set_visible(false);
  }
}

void SnailsScreen::enable_input() {
  if (Cursor* c = services().cursor) {
    c->set_cursor(game_cursors::Default);
    c->set_visible(settings().cursor_shown());
  }
  ib_inst_bar_->show_label(UIInstructionLabel::LabelActionTypes::Accept);
  ib_inst_bar_->show_label(UIInstructionLabel::LabelActionTypes::Back);
  accept_controller_input_ = true;
}

void SnailsScreen::enable_input(bool hide_cursor) {
  if (Cursor* c = services().cursor) c->set_visible(hide_cursor);
  enable_input();
}

void SnailsScreen::on_update(const BrainGameTime& t) {
  if (SnailsGame* g = SnailsGame::instance())
    if (PlayerProfile* p = g->profiles().current_profile()) p->player_stats.total_running_time.ticks += t.elapsed_game().ticks;
  img_rate_->set_visible(settings().supports_rating && show_rate_tag);
  if (with_blur_effect) update_pause_transition(t);
}

void SnailsScreen::navigate_to_purchase() {
  navigate_to("MainMenu", screen_type_name(ScreenType::Purchase), ScreenTransitions::leafs_closing, Ref<Transition>());
}

}  // namespace snails
