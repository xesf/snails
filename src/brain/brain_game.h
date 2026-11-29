#pragma once
// Port of BrainEngine.BrainGame (the XNA Game subclass) and the parts of SnailsGame that set up the
// viewport and projection.
//
// The XNA Game loop is replaced by FixedTicker (docs/PLAN.md decision 5): the platform layer measures
// real time, the ticker turns it into fixed 120 Hz ticks, and the app calls tick() for each one and
// draw() once per frame. The statics of the original live in services() (game_services.h).

#include "audio/audio_managers.h"
#include "graphics/camera.h"
#include "player/achievements.h"
#include "settings.h"
#include "ui/screen.h"

namespace brain {

class ContentLibrary;

// Splits real time into whole ticks. A tick is 1/hz s; in TimeSpan ticks (100 ns) 1/120 s is not a
// whole number, so tick n lasts floor((n+1)*1e7/hz) - floor(n*1e7/hz) and n ticks always add up to
// floor(n*1e7/hz).
class FixedTicker {
 public:
  explicit FixedTicker(u32 hz = 120, u32 max_ticks_per_frame = 8) : hz_(hz), max_(max_ticks_per_frame) {}
  // Adds real elapsed time; returns how many ticks to run now. After a stall (more than
  // max_ticks_per_frame ticks owed) the backlog is dropped, so the game slows down instead of
  // spiralling.
  u32 advance(f64 elapsed_seconds);
  TimeSpan next_tick_length();  // the length of the tick about to run; call once per tick
  f64 alpha() const;            // fraction of a tick left over, for interpolation
  u32 hz() const { return hz_; }

 private:
  i64 tick_start(u64 n) const { return (i64)(n * (u64)TimeSpan::TICKS_PER_SECOND / hz_); }
  u32 hz_, max_;
  u64 tick_index_ = 0;
  f64 accumulated_ = 0;  // seconds
};

class BrainGame {
 public:
  static constexpr const char* BRAIN_TEAM_NAME = "2BrainsGames";

  Event<> on_language_changed, on_game_activated;

  struct InitParams {
    GfxDevice* device = nullptr;
    InputSource* input = nullptr;
    const ContentLibrary* content = nullptr;
    Mixer* mixer = nullptr;
    i32 screen_width = 1280, screen_height = 720;  // PresentationNativeScreenWidth/Height
    // Extend the view (docs/PLAN.md section 4): the canvas keeps the native size and grows in width
    // or height to the back buffer's aspect at startup (1280 x 800 on 16:10), so the stage shows more
    // and the UI, laid out in screen units, spreads to the edges. Later resizes letterbox that canvas.
    // Off: the original's letterboxing of the native size.
    bool extend_view = false;
    f32 min_aspect = 4.0f / 3.0f, max_aspect = 21.0f / 9.0f;  // beyond these, letterbox the rest
    u32 backbuffer_width = 1280, backbuffer_height = 720;
    i32 rand_seed = 0;  // DateTime.Now.Millisecond in the original; fixed for replays and tests
    LanguageCode language = LanguageCode::en;  // LanguageManager.GetDefaultSystemLanguage()
    const char* settings_platform = "MacOSX";  // the game-settings <Condition> platform
  };

  BrainGame();
  virtual ~BrainGame();
  BrainGame(const BrainGame&) = delete;
  BrainGame& operator=(const BrainGame&) = delete;

  static BrainGame* instance() { return instance_; }

  // Initialize(): managers, navigator, sampler and language, then OnInitialize().
  bool initialize(const InitParams& p);
  // Update(GameTime) for one tick.
  void tick(TimeSpan elapsed);
  // Draw(GameTime)
  void draw();
  // Window focus changes (OnActivated / OnDeactivated); call every frame with the platform's state.
  void set_active(bool active);
  void set_backbuffer_size(u32 width, u32 height);  // window resized or fullscreen toggled
  void quit() { exiting_ = true; }
  // ToggleFullScreen / IsFullscreen: the app connects set_fullscreen to the platform.
  Delegate<void(bool)> set_fullscreen;
  bool is_full_screen() const { return full_screen_; }
  void set_full_screen_state(bool v) { full_screen_ = v; }  // what the platform reports
  void toggle_full_screen() {
    full_screen_ = !full_screen_;
    if (set_fullscreen) set_fullscreen(full_screen_);
    screen_mode_changed_ = true;
  }
  bool exiting() const { return exiting_; }
  void unload_content();  // UnloadContent()

  LanguageCode current_language() const { return services().current_language; }
  void set_current_language(LanguageCode c);
  void reset_game_time() { game_time_.reset(); }

  ResourceManager& resources() { return *resources_; }
  ScreenNavigator& navigator() { return *navigator_; }
  SpriteBatch& sprite_batch() { return *sprite_batch_; }
  LineBatch& line_batch() { return *line_batch_; }
  BrainGameTime& game_time() { return game_time_; }
  BrainSettings& settings() { return *settings_; }
  const String& settings_platform() const { return settings_platform_; }
  Camera2D& active_camera() { return *active_camera_; }
  void set_active_camera(Camera2D* c) { active_camera_ = c; }
  Camera2D& default_camera() { return default_camera_; }

  // Static helpers of the original.
  static void draw_rectangle_filled(SpriteBatch& sb, const Rectangle& r, Color c);
  static void draw_rectangle_frame(SpriteBatch& sb, const Rectangle& r, Color c, i32 line_width);
  static void draw_line(Vector2 a, Vector2 b, Color c, f32 depth = 1.0f);
  static f32 randomize_float(f32 min_value, f32 max_value, i32 decimals);

 protected:
  // CreateScreen(owner, id): the game builds its screens by id.
  virtual Screen* create_screen(ScreenNavigator* owner, StrView screen_id) = 0;
  // LoadSettings(): must leave settings_ set (the game's GameSettings derive from BrainSettings).
  virtual void load_settings() = 0;
  virtual void on_initialize() {}
  // SnailsGame.SetupRenderViewport and SetupProjectionMatrix.
  virtual void setup_render_viewport();
  void update_input_mode();

 public:
  // Applies a back-buffer size change now (the viewport and projection), for hosts that do not tick
  // the game (the editor).
  void refresh_viewport() {
    setup_render_viewport();
    setup_projection_matrix();
    screen_mode_changed_ = false;
  }

 protected:
  virtual void setup_projection_matrix();

  BrainSettings* settings_ = nullptr;
  String settings_platform_ = String("MacOSX");
  bool accessing_storage_ = false;

 private:
  Screen* factory(ScreenNavigator* owner, StrView id) { return create_screen(owner, id); }

  static BrainGame* instance_;
  GfxDevice* device_ = nullptr;
  ResourceManager* resources_ = nullptr;
  SampleManager* samples_ = nullptr;
  MusicManager* music_ = nullptr;
  AchievementsManager* achievements_ = nullptr;
  ScreenNavigator* navigator_ = nullptr;
  SpriteBatch* sprite_batch_ = nullptr;
  LineBatch* line_batch_ = nullptr;
  Camera2D default_camera_;
  Camera2D* active_camera_ = &default_camera_;
  BrainGameTime game_time_;
  BrainGameTime xna_time_;  // the raw GameTime the components (sample and music managers) got
  TimeSpan total_time_;
  u32 backbuffer_w_ = 1280, backbuffer_h_ = 720;
  bool screen_mode_changed_ = false;
  bool exiting_ = false;
  bool active_ = true;
  bool full_screen_ = false;
  bool initialized_ = false;
};

}  // namespace brain
