#pragma once
// Port of BrainEngine.UI.Screens: Screen, UIScreen, ScreenNavigator, ScreensData, ScreenGlobalCache,
// Cursor/SoftwareCursor and the transitions (Fade In/Out, Grayout, Blur).

#include "gfx/effects.h"
#include "graphics/camera.h"
#include "input/input.h"
#include "settings.h"
#include "ui/ui_control.h"

namespace brain {

class ScreenNavigator;
class ResourceManager;
class Transition;

class Screen : public RefCounted {
 public:
  typedef Event<UIControl*> ScreenEvent;  // the original passes null as the sender
  ScreenEvent on_open_transition_ended, on_screen_mode_changed, on_game_lost_focus, on_game_got_focus,
      on_language_changed, on_gameplay_mode_changed, on_popup_closed, on_initialize_from_content;

  explicit Screen(ScreenNavigator* navigator) : navigator_(navigator) {}
  ~Screen() override;

  String id;  // _id: the screen type in ScreensData
  String name;  // content file under Settings.NavigatorContentFolder
  f32 time_multiplier = 1;
  bool closed() const { return closed_; }
  bool is_active() const { return active_; }
  bool is_skipped() const { return skipped_; }
  ScreenNavigator* navigator() const { return navigator_; }
  InputBase* input() const { return input_; }
  SpriteBatch& sprite_batch() const;
  bool starting = false;

  virtual void initialize(ScreenNavigator* navigator);
  virtual void load();
  virtual void initialize_from_content();
  virtual void start();
  virtual void draw() { on_draw(); }
  virtual void update(const BrainGameTime& t) { on_update(t); }
  virtual void screen_mode_changed() { on_screen_mode_changed(nullptr); }
  virtual void game_lost_focus() { on_game_lost_focus(nullptr); }
  virtual void game_got_focus() { on_game_got_focus(nullptr); }
  virtual void internal_language_changed() { on_language_changed(nullptr); }
  virtual void internal_gameplay_mode_changed() { on_gameplay_mode_changed(nullptr); }

  virtual void on_load() {}
  virtual void on_after_load() {}
  virtual void on_start() {}
  virtual void on_after_start() {}
  virtual void on_close() {}
  virtual void on_unload() {}
  virtual void on_update(const BrainGameTime&) {}
  virtual void on_draw() {}

  void navigate_to(StrView group, StrView screen);
  void navigate_to(StrView screen);
  void navigate_to(StrView screen, Ref<Transition> close, Ref<Transition> open);
  void navigate_to(StrView group, StrView screen, Ref<Transition> close, Ref<Transition> open);
  void pop_up(StrView screen, bool current_remain_active);
  void launch_on_open_transition_ended() { on_open_transition_ended(nullptr); }
  void center_cursor();
  void invoke_initialize_from_content() { on_initialize_from_content(nullptr); }
  void invoke_popup_closed() { on_popup_closed(nullptr); }

  virtual class UIScreen* as_ui_screen() { return nullptr; }  // replaces `is UIScreen`

  // ReadCustomContentField: a field of a record in the screen's content (logged when missing).
  const Record* content_record(StrView path) const;
  const Record* content_record(StrView path, StrView cond_field, StrView cond_value) const;

 protected:
  virtual void close();
  friend class ScreenNavigator;
  bool closed_ = false, active_ = false, started_ = false, skipped_ = false;
  f32 skip_time_ = 0, elapsed_time_ = 0;
  ScreenNavigator* navigator_;
  InputBase* input_ = nullptr;
  const Record* screen_content_root_ = nullptr;
};

class UIScreen : public Screen, public UIParent {
 public:
  UIControl::UIEvent on_accept, on_back, on_cancel, on_before_controls_draw, on_after_initialize_from_content;

  explicit UIScreen(ScreenNavigator* owner);
  ~UIScreen() override;

  bool enabled = true;
  UnitsType unit_type = UnitsType::Point;
  Color background_color = Color::transparent();
  Color background_image_blend_color = Color::white();
  ScreenBackgroundImageMode background_image_mode = ScreenBackgroundImageMode::Normal;
  const Sprite* background_image = nullptr;
  AlignModes parent_alignment = align::None;
  Size size;
  Vector2 position;
  CursorMode cursor_mode;
  bool cursor_enabled = true;
  bool ignore_control_focus = false;
  Vector2 scale_{1, 1};
  bool accept_controller_input_ = true;
  bool visible = true;
  class RenderMask* mask = nullptr;
  UIControl* cursor_capture_control = nullptr;
  u32 cursor_snap_directions = snap::All;
  const Record* controls_content_root = nullptr;

  UIScreen* as_ui_screen() override { return this; }

  // UIParent
  Vector2 absolute_position() const override { return position; }
  Vector2 scale() const override { return scale_; }
  Size unscaled_size() const override { return size; }
  Size size_scaled() const override { return Size(size.width * scale_.x, size.height * scale_.y); }
  Color blend_color() const override { return blend_color_; }
  void set_blend_color(Color c) { blend_color_ = c; }
  bool accept_controller_input() const override { return accept_controller_input_; }
  ControlCollection& controls() override { return controls_; }
  bool cursor_inside() const override;
  bool can_focus() const override { return true; }
  bool check_cursor_inside() override { return true; }  // "not implemented... just return true"

  UIControl* focus_control() const { return focus_control_; }
  void set_focus_control(UIControl* c);
  bool has_focus() const;
  bool is_cursor_captured() const { return cursor_capture_control != nullptr; }
  void capture_cursor(UIControl* c) { cursor_capture_control = c; }
  void release_cursor() { cursor_capture_control = nullptr; }
  bool is_fullscreen() const;
  Size size_in_pixels() const { return Size(units_to_pixels_x(size.width), units_to_pixels_y(size.height)); }
  Vector2 position_in_pixels() const { return Vector2(units_to_pixels_x(position.x), units_to_pixels_y(position.y)); }
  Vector2 center_in_pixels() const;
  bool loading() const { return loading_; }

  void load() override;
  void initialize_from_content() override;
  void start() override;
  void update(const BrainGameTime& t) override;
  void draw() override;
  void internal_language_changed() override;
  void internal_gameplay_mode_changed() override;
  void begin_draw(BlendMode blend);
  void end_draw();
  void suspend_draw() { end_draw(); }
  void resume_draw() { begin_draw(last_blend_); }
  void draw_controls();
  // NativeResolution / FromNativeResolution: between the settings' NativeScreen size and the back buffer.
  Vector2 native_resolution(Vector2 v) const;
  Size native_resolution(Size s) const;
  f32 from_native_resolution_x(f32 v) const;
  f32 from_native_resolution_y(f32 v) const;
  Vector2 from_native_resolution(Vector2 v) const { return Vector2(from_native_resolution_x(v.x), from_native_resolution_y(v.y)); }

 protected:
  const Field* content_field(StrView name) const;  // GetContentPropertyValue
  Color content_color(StrView name, Color def) const;
  f32 content_float(StrView name, f32 def) const;
  Vector2 content_vector2(StrView name, Vector2 def) const;

 private:
  void check_control_snap();
  void log_snap_candidates(ControlCollection& controls, i32 depth);
  UIControl* find_control_to_snap(Vector2 dir);
  UIControl* find_control_to_snap(Vector2 position, ControlCollection& controls, Vector2 dir, f32& near_distance);
  UIControl* get_focus_control(UIParent* control);
  void on_snap_timer(UIControl*);

  ControlCollection controls_;
  Ref<UITimer> tmr_cursor_snap_;
  bool snap_input_time_elapsed_ = true;
  UIControl* focus_control_ = nullptr;
  Color blend_color_ = Color::white();
  bool loading_ = false;
  BlendMode last_blend_ = BlendMode::AlphaBlend;
};

struct ScreensData {
  struct ScreenData {
    String screen_id;
    f32 skip_time = 0;
  };
  struct Group {
    String id;
    Array<ScreenData> screens;
  };
  String startup_group, startup_screen;
  Array<Group> groups;
  void init_from_record(const Record& r);
  const Group* group(StrView id) const;
};

// ScreenGlobalCache: values the screens pass to each other (bools, enums, strings, objects).
class ScreenGlobalCache {
 public:
  struct Value {
    enum class Type : u8 { None, Int, Bool, String, Object, Vector2 } type = Type::None;
    i64 i = 0;
    brain::Vector2 v;
    bool b = false;
    String s;
    Ref<RefCounted> object;
  };
  void set_int(StrView key, i64 v);
  void set_bool(StrView key, bool v);
  void set_string(StrView key, StrView v);
  void set_object(StrView key, Ref<RefCounted> v);
  void set_vector2(StrView key, Vector2 v);
  void remove(StrView key);
  void clear() { items_.clear(); }
  bool contains(StrView key) const { return find(key) != nullptr; }
  i64 get_int(StrView key, i64 def = 0) const;
  bool get_bool(StrView key, bool def = false) const;
  String get_string(StrView key, StrView def = StrView()) const;
  RefCounted* get_object(StrView key) const;
  Vector2 get_vector2(StrView key, Vector2 def = Vector2()) const;

 private:
  struct Item {
    String key;
    Value value;
  };
  const Value* find(StrView key) const;
  Value& slot(StrView key);
  Array<Item> items_;
};

class Cursor {
 public:
  Vector2 position;
  virtual ~Cursor() = default;
  virtual bool visible() const { return visible_; }
  virtual void set_visible(bool v) { visible_ = v; }
  virtual void set_cursor(i32) {}
  virtual void load_cursor(StrView, i32) {}
  virtual void update(const BrainGameTime& t);
  virtual void draw(SpriteBatch&) {}

 protected:
  bool visible_ = false;
};

class SoftwareCursor : public Cursor {
 public:
  void set_cursor(i32 id) override;
  void load_cursor(StrView resource, i32 id) override;
  void draw(SpriteBatch& sb) override;

 protected:
  const Sprite* cursor_sprite_ = nullptr;
  Array<i32> ids_;
  Array<const Sprite*> sprites_;
};

class Transition : public RefCounted {
 public:
  Event<> on_transition_ended;
  bool ended_ = false;
  virtual void initialize() { ended_ = false; }
  virtual void load_content() {}
  virtual void update(const BrainGameTime&) {}
  virtual void draw() {}
  virtual void on_start() {}
  virtual void reset() {}
  virtual void transition_out() {}

 protected:
  void invoke_transition_ended() { on_transition_ended(); }
};

class FadeInTransition : public Transition {
 public:
  explicit FadeInTransition(f32 speed, Color color = Color::black()) : speed_(speed), color_(color) {}
  f32 alpha_min = 0, alpha_max = 1;
  void initialize() override;
  void update(const BrainGameTime& t) override;
  void draw() override;

 private:
  f32 alpha_ = 0, speed_;
  Color color_;
};

class FadeOutTransition : public Transition {
 public:
  explicit FadeOutTransition(f32 speed, Color color = Color::black()) : speed_(speed), color_(color) {}
  f32 alpha_min = 0, alpha_max = 1;
  void initialize() override;
  void update(const BrainGameTime& t) override;
  void draw() override;

 private:
  f32 alpha_ = 0, speed_;
  Color color_;
};

// GrayoutTransition and BlurTransition draw a captured screen texture (`texture_to_blur`), the latter
// blurring it a few times first; both can fade out afterwards (TransitionOut).
class GrayoutTransition : public Transition {
 public:
  GrayoutTransition(UIScreen* screen, bool is_gray = false, i32 iterations = 1, f64 iteration_time = 10);
  TextureId texture_to_blur = 0;
  Color background_color{0, 0, 0, 200};
  bool ended = false;
  bool is_transition_out = false;
  void reset() override;
  void update(const BrainGameTime& t) override;
  void draw() override;
  virtual void perform_blur() { reset(); ended = true; }
  void transition_out() override { fading_out_ = true; alpha_ = 1; }

 protected:
  UIScreen* screen_;
  f32 time_ = 0, alpha_ = 1;
  bool fading_out_ = false;
  Rectangle draw_rect_;
  i32 iterations_, strength_counter_ = 0;
  f64 iteration_time_;
};

class BlurTransition : public Transition {
 public:
  BlurTransition(UIScreen* screen, bool is_gray = false, i32 iterations = 1, f64 iteration_time = 10);
  ~BlurTransition() override;
  TextureId texture_to_blur = 0;
  Color background_color;
  bool ended = false;
  bool is_transition_out = false;
  void load_content() override;
  void reset() override;
  void update(const BrainGameTime& t) override;
  void draw() override;
  virtual void perform_blur();
  void transition_out() override { fading_out_ = true; alpha_ = 1; }

 private:
  TextureId blur_once(TextureId src);  // GaussianBlur.Draw(texture)
  UIScreen* screen_;
  GaussianBlur blur_;
  bool blur_ready_ = false, is_gray_;
  f32 time_ = 0, alpha_ = 1;
  bool fading_out_ = false;
  Rectangle draw_rect_;
  i32 iterations_, strength_counter_ = 0;
  f64 iteration_time_;
};

class ScreenNavigator {
 public:
  // BrainGame.CreateScreen: the game builds screens by id.
  typedef Delegate<Screen*(ScreenNavigator*, StrView)> ScreenFactory;

  ScreenNavigator(InputSource& input, ScreenFactory factory);
  ~ScreenNavigator();
  bool enabled() const { return enabled_; }
  void enable() { enabled_ = true; }
  void disable() { enabled_ = false; }
  InputBase& input() { return *input_; }
  ScreenGlobalCache global_cache;
  bool use_async_group_loading = false;  // the port loads groups synchronously (the FNA build did too)
  bool stencil_buffer_enabled = false;
  bool draw_enabled = true;
  Screen* active_screen() const;
  InputSource& input_source() { return input_source_; }

  bool load_content(ResourceManager& rm);
  void set_screens_data(const ScreensData& d) { screens_data_ = d; }  // what LoadContent reads
  void navigate_to_startup();
  bool is_screen_active_below(const Screen* s) const;  // a started screen drawn under s (a pop-up's owner)
  void navigate_to(StrView screen);
  void navigate_to(StrView screen, Ref<Transition> close, Ref<Transition> open);
  void navigate_to(StrView group, StrView screen, Ref<Transition> close, Ref<Transition> open);
  void navigate_to(StrView group, StrView screen);
  void pop_up(StrView screen);
  void pop_up_closed(Screen* popup);
  void send_screen_mode_changed_to_screens();
  void language_changed();
  void gameplay_mode_changed();
  void game_window_activated();
  // The input mode switched (BrainSettings::live_input_switching): the screens take the new menu
  // cursor mode.
  void input_mode_changed();
  void game_window_deactivated();
  void update(BrainGameTime& t);
  void draw();

 private:
  enum class ActionType : u8 { PopUp, Close, NavigateTo, GroupLoad, OpenTransition, CloseTransition, RemoveTransition };
  struct Action {
    ActionType type;
    String screen_id;
    String group;
    Ref<Transition> transition;
    bool synchronous = false;
  };
  void load_group(StrView group);
  void unload_current_group();
  void process_queued_actions(BrainGameTime& t);
  void process_action(Action& a, BrainGameTime& t);
  Screen* find_screen(StrView id) const;
  i32 last_screen_idx() const { return (i32)active_screens_.size() - 1; }

  InputSource& input_source_;
  ScreenFactory factory_;
  InputBase* input_;
  ScreensData screens_data_;
  Array<Ref<Screen>> screens_;
  Array<Screen*> active_screens_;
  Array<Action> queued_;
  String current_group_;
  bool has_group_ = false;
  Ref<Transition> transition_;
  bool transition_is_open_ = false;
  bool enabled_ = true;
};

}  // namespace brain
