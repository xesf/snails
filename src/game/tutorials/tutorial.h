#pragma once
// Port of SnailsEngine/Tutorials: the tutorial topics ("tutorials/tutorial"), their "snails tutorial code"
// lines ([enph], [unenph], [color=r,g,b|DEFAULT], [img=sprite]) and the drawing of a topic.
// The original's in-stage topic balloon (Tutorial.ShowTopic and the topic's own update) had no caller left,
// so only the data and the drawing used by the how-to-play window are ported.

#include "graphics/object2d.h"
#include "game_services.h"
#include "resources/text_font.h"

namespace snails {

using namespace brain;

class TutorialTopic;

class TutorialItem {
 public:
  virtual ~TutorialItem() = default;
  f32 display_time = 0;  // ms
  TutorialTopic* parent_topic = nullptr;
  Vector2 position;
  virtual void load_content() {}
  virtual void draw(SpriteBatch& sb, Vector2 topic_top_left, Color color) const {}
  virtual f32 width() const { return 0; }
};

class TutorialText : public TutorialItem {
 public:
  TutorialText(StrView text, Color color);
  void load_content() override;
  void draw(SpriteBatch& sb, Vector2 topic_top_left, Color color) const override;
  f32 width() const override;

 private:
  String text_;
  const TextFont* font_ = nullptr;
  Color color_;
};

class TutorialImage : public TutorialItem {
 public:
  explicit TutorialImage(StrView resource) : resource_(resource) {}
  void load_content() override;
  void draw(SpriteBatch& sb, Vector2 topic_top_left, Color color) const override;
  f32 width() const override { return sprite_ ? (f32)sprite_->width : 0; }

 private:
  String resource_;
  const Sprite* sprite_ = nullptr;
};

class TutorialLine {
 public:
  ~TutorialLine() { clear_items(); }
  TutorialLine() = default;
  TutorialLine(const TutorialLine&) = delete;
  TutorialLine& operator=(const TutorialLine&) = delete;
  Array<TutorialItem*> items;
  Vector2 position;
  String st_code;
  void parse_st_code();
  void clear_items();
};

class TutorialTopic : public Object2D {
 public:
  static constexpr f32 LINE_SPACING = 22, MINIMUM_DISPLAY_TIME = 2000;
  static constexpr i32 TEXT_PLACEMENT_BB_IDX = 1;
  const TextFont* font = nullptr;
  String stage_id;  // the stage the topic belongs to
  Vector2 scale_{1, 1};
  bool always_unlocked_in_help = false;
  String platforms;  // "Windows, Linux, MacOSX"; empty: all

  ~TutorialTopic() override;
  i32 topic_id() const { return id_; }
  Vector2 size() const { return Vector2((f32)topic_rect_.width, (f32)topic_rect_.height); }
  void load_content();
  void update_positions();
  void draw_topic_ballon(SpriteBatch& sb, Color color) const;
  void draw_topic(SpriteBatch& sb, Color color) const;
  void init_from_record(const Record& r) override;

 private:
  f32 compute_topic_height() const { return (f32)lines_.size() * (LINE_SPACING + 1); }  // "not accurate", as noted
  i32 id_ = 0;
  f64 show_delay_ = 0, display_time_ = 0;
  String ballon_sprite_, font_name_, picture_resource_;
  const Sprite* picture_sprite_ = nullptr;
  struct LanguageLines {
    LanguageCode language;
    Array<TutorialLine*> lines;
  };
  Array<LanguageLines> st_code_lines_;
  Array<TutorialLine*>* lines_ptr();
  Array<TutorialLine*> lines_;  // the current language's (not owned)
  Rectangle topic_rect_;
  String continue_string_;
};

class Tutorial {
 public:
  ~Tutorial();
  bool loaded = false;
  const Array<TutorialTopic*>& topics() const { return topics_; }
  TutorialTopic* topic(i32 id) const;  // GetTopic (the original threw for an unknown id)
  void topics(const Array<i32>& ids, Array<TutorialTopic*>& out) const;
  void init_from_record(const Record& r, StrView platform);
  static Tutorial* instance();  // SnailsGame.Tutorial, loaded from "tutorials/tutorial" on first use
  static void destroy();

 private:
  Array<TutorialTopic*> topics_;
  static Tutorial* instance_;
};

}  // namespace snails
