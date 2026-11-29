#include "brain_game.h"

#include "core/log.h"
#include "gfx/device.h"
#include "localization/language_manager.h"
#include "resources/resource_manager.h"

namespace brain {

// --- FixedTicker -------------------------------------------------------------------------------------

u32 FixedTicker::advance(f64 elapsed_seconds) {
  if (elapsed_seconds > 0) accumulated_ += elapsed_seconds;
  f64 tick = 1.0 / hz_;
  u32 n = (u32)(accumulated_ / tick);
  if (n > max_) {
    n = max_;
    accumulated_ = n * tick;  // drop the backlog
  }
  accumulated_ -= n * tick;
  if (accumulated_ < 0) accumulated_ = 0;
  return n;
}

TimeSpan FixedTicker::next_tick_length() {
  TimeSpan t{tick_start(tick_index_ + 1) - tick_start(tick_index_)};
  tick_index_++;
  return t;
}

f64 FixedTicker::alpha() const { return accumulated_ * hz_; }

// --- BrainGame ---------------------------------------------------------------------------------------

BrainGame* BrainGame::instance_ = nullptr;

BrainGame::BrainGame() { instance_ = this; }

BrainGame::~BrainGame() {
  // Screens first: their controls still point at sprites and sounds the resource caches own.
  Services& s = services();
  if (s.navigator == navigator_) s.navigator = nullptr;
  delete navigator_;
  navigator_ = nullptr;
  unload_content();
  delete achievements_;
  delete line_batch_;
  delete sprite_batch_;
  delete music_;
  delete samples_;
  if (device_ && s.rect_texture) device_->destroy_texture(s.rect_texture);
  delete resources_;
  s.resources = nullptr;
  s.samples = nullptr;
  s.music = nullptr;
  s.achievements = nullptr;
  s.sprite_batch = nullptr;
  s.rect_texture = 0;
  if (instance_ == this) instance_ = nullptr;
}

bool BrainGame::initialize(const InitParams& p) {
  if (!p.device || !p.input || !p.content || !p.mixer) {
    BRAIN_LOG_ERROR("BrainGame::initialize: device, input, content and mixer are required");
    return false;
  }
  Services& s = services();
  device_ = p.device;
  s.device = device_;
  s.screen_width = p.screen_width;
  s.screen_height = p.screen_height;
  if (p.extend_view && p.backbuffer_width && p.backbuffer_height) {
    f32 native = (f32)p.screen_width / (f32)p.screen_height;
    f32 ar = (f32)p.backbuffer_width / (f32)p.backbuffer_height;
    ar = ar < p.min_aspect ? p.min_aspect : ar > p.max_aspect ? p.max_aspect : ar;
    if (ar > native) s.screen_width = (i32)(p.screen_height * ar + 0.5f);
    else if (ar < native) s.screen_height = (i32)(p.screen_width / ar + 0.5f);
  }
  backbuffer_w_ = p.backbuffer_width;
  backbuffer_h_ = p.backbuffer_height;

  settings_platform_ = String(p.settings_platform ? p.settings_platform : "MacOSX");
  resources_ = new ResourceManager(*device_, *p.content);
  s.resources = resources_;
  load_settings();
  if (!settings_) {
    BRAIN_LOG_ERROR("BrainGame::load_settings did not set the settings");
    return false;
  }
  s.brain_settings = settings_;
  settings_->apply_to(s.settings);

  samples_ = new SampleManager(*p.mixer);
  s.samples = samples_;
  music_ = new MusicManager(*p.mixer);
  s.music = music_;
  if (settings_->use_achievements) {
    achievements_ = new AchievementsManager();
    achievements_->load(*resources_, "achievements");
    s.achievements = achievements_;
  }
  active_camera_ = &default_camera_;
  s.rand = DotNetRandom(p.rand_seed);
  const u8 white[4] = {255, 255, 255, 255};
  s.rect_texture = device_->create_texture(1, 1, white);
  line_batch_ = new LineBatch(*device_, 1.0f);

  navigator_ = new ScreenNavigator(*p.input, ScreenNavigator::ScreenFactory::bind<BrainGame, &BrainGame::factory>(this));
  s.navigator = navigator_;
  if (!navigator_->load_content(*resources_)) return false;
  sprite_batch_ = new SpriteBatch(*device_);
  s.sprite_batch = sprite_batch_;
  // Setup2DTextureSampling: clamp addressing (SpriteBatchState's default). The original asked for
  // anisotropic filtering, which for unrotated 2D sprites samples like linear.
  s.clear_color = Color::black();
  s.current_language = p.language;

  setup_render_viewport();
  setup_projection_matrix();
  on_initialize();
  initialized_ = true;
  return true;
}

void BrainGame::tick(TimeSpan elapsed) {
  if (!initialized_) return;
  total_time_.ticks += elapsed.ticks;
  // base.Update(gameTime): the components, with the raw game time.
  xna_time_.update(elapsed, total_time_);
  samples_->update(xna_time_);
  music_->update(xna_time_);
  InputBase::update_devices(xna_time_);  // the input devices were components too
  if (settings_ && settings_->live_input_switching) update_input_mode();
  services().real_time_ms += elapsed.total_ms();

  if (accessing_storage_ || exiting_) return;
  if (screen_mode_changed_) {
    setup_render_viewport();
    setup_projection_matrix();
    screen_mode_changed_ = false;
    navigator_->send_screen_mode_changed_to_screens();
  }
  game_time_.update(elapsed, total_time_);
  services().game_time_multiplier = game_time_.multiplier();
  navigator_->update(game_time_);
}

void BrainGame::update_input_mode() {
  // The last device used decides the mode (docs/PLAN.md section 4), checked before the screens read
  // their input so the press that switches is handled in the new mode.
  GamePadInput* pad = InputBase::gamepad();
  MouseInput* mouse = InputBase::mouse();
  KeyboardInput* keyboard = InputBase::keyboard();
  bool pad_used = pad && pad->activity();
  bool desk_used = (mouse && mouse->activity()) || (keyboard && keyboard->any_key_pressed());
  bool gamepad = settings_->gamepad_mode();
  if (pad_used && !gamepad) gamepad = true;
  else if (desk_used && !pad_used && gamepad) gamepad = false;
  else return;
  settings_->set_gamepad_mode(gamepad);
  settings_->apply_to(services().settings);
  if (navigator_) navigator_->input_mode_changed();
  BRAIN_LOG_INFO("input mode: %s", gamepad ? "gamepad" : "keyboard and mouse");
}

void BrainGame::draw() {
  if (!initialized_ || screen_mode_changed_) return;  // wait for the new viewport and projection
  navigator_->draw();
}

void BrainGame::set_active(bool active) {
  if (active == active_) return;
  active_ = active;
  services().game_active = active;
  if (settings_ && settings_->window_always_active) return;
  if (active) {
    if (navigator_) navigator_->game_window_activated();
    on_game_activated();
  } else {
    if (navigator_) navigator_->game_window_deactivated();
  }
}

void BrainGame::set_backbuffer_size(u32 width, u32 height) {
  if (width == backbuffer_w_ && height == backbuffer_h_) return;
  backbuffer_w_ = width;
  backbuffer_h_ = height;
  screen_mode_changed_ = true;  // ToggleFullScreen: applied on the next tick
}

void BrainGame::unload_content() {
  if (music_) music_->stop_music();
  if (samples_) samples_->stop_all();
  if (resources_) resources_->unload_all();
}

void BrainGame::set_current_language(LanguageCode c) {
  services().current_language = c;
  language_manager::language_changed();
  if (navigator_) {
    on_language_changed();
    navigator_->language_changed();
  }
}

void BrainGame::setup_render_viewport() {
  // Fit the game's aspect ratio into the back buffer, centred, with bars on the sides or top and bottom.
  Services& s = services();
  f32 bw = (f32)backbuffer_w_, bh = (f32)backbuffer_h_;
  f32 ar_screen = bw / bh;
  f32 ar_game = (f32)s.screen_width / (f32)s.screen_height;
  Rectangle vp(0, 0, (i32)backbuffer_w_, (i32)backbuffer_h_);
  if (ar_game < ar_screen) {
    f32 w = bh * (f32)s.screen_width / (f32)s.screen_height;
    // The original took the display height here, which only matched in fullscreen.
    vp = Rectangle((i32)((bw - w) / 2), 0, (i32)w, (i32)backbuffer_h_);
  } else if (ar_game > ar_screen) {
    f32 h = bw * (f32)s.screen_height / (f32)s.screen_width;
    vp = Rectangle(0, (i32)((bh - h) / 2), (i32)backbuffer_w_, (i32)h);
  }
  // A canvas rounded to whole units can miss the back buffer's aspect by a hair (1280x725 on 960x544): the
  // viewport then came out a pixel short and left a line of the clear colour. Within a pixel, fill it.
  if (vp.width >= (i32)backbuffer_w_ - 1 && vp.height >= (i32)backbuffer_h_ - 1) vp = Rectangle(0, 0, (i32)backbuffer_w_, (i32)backbuffer_h_);
  s.viewport = vp;  // SetViewport
  device_->set_viewport(vp);
}

void BrainGame::setup_projection_matrix() {
  // SnailsGame.SetupProjectionMatrix ends with dx = dy = 0: the projection maps the presentation size
  // to the viewport. Its -0.5 translation was Direct3D 9's half-pixel correction, which the GPU
  // backends here do not need (docs/PORTING.md).
  Services& s = services();
  s.screen_rectangle = Rectangle(0, 0, s.screen_width, s.screen_height);
  s.render_transform = Matrix::orthographic_off_center(0, (f32)s.screen_width, (f32)s.screen_height, 0, -1, 1);
}

void BrainGame::draw_rectangle_filled(SpriteBatch& sb, const Rectangle& r, Color c) {
  sb.draw(services().rect_texture, r, nullptr, c);
}

void BrainGame::draw_rectangle_frame(SpriteBatch& sb, const Rectangle& r, Color c, i32 line_width) {
  if (line_width == 0) line_width = 1;
  TextureId t = services().rect_texture;
  sb.draw(t, Rectangle(r.left(), r.top(), line_width, r.height), nullptr, c);   // left
  sb.draw(t, Rectangle(r.right(), r.top(), line_width, r.height), nullptr, c);  // right
  sb.draw(t, Rectangle(r.left(), r.top(), r.width, line_width), nullptr, c);    // top
  sb.draw(t, Rectangle(r.left(), r.bottom(), r.width, line_width), nullptr, c); // bottom
}

void BrainGame::draw_line(Vector2 a, Vector2 b, Color c, f32 depth) {
  if (instance_ && instance_->line_batch_) instance_->line_batch_->batch(a, b, c, depth);
}

f32 BrainGame::randomize_float(f32 min_value, f32 max_value, i32 decimals) {
  i32 n = (i32)((max_value - min_value) * 100 * decimals);
  return min_value + (f32)(services().rand.next(n) / (f32)decimals / 100.0f);
}

}  // namespace brain
