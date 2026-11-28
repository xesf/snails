#pragma once
// Port of BrainEngine.Player: BrainAchievement and AchievementsManager (local achievements with an
// on-screen popup queue; platform services such as Steam come later through src/services).

#include "audio/audio_managers.h"
#include "graphics/object2d.h"
#include "resources/text_font.h"

namespace brain {

class ResourceManager;

class BrainAchievement : public Object2D {
 public:
  bool show_on_app_store = false;
  bool can_be_displayed = true;
  i32 event_type = 0;
  i32 difficulty = 0;  // 1 bronze, 2 silver, 3 gold
  i32 quantity = 0;

  BrainAchievement(StrView difficulty_res, StrView ballon_res, StrView text_font_res, StrView play_sound_res);
  void init_from_record(const Record& r) override;
  void load_content(ResourceManager& rm);
  String description() const;  // in the current language
  const Sprite* trophy() const { return sprite_difficulty_; }
  void draw(SpriteBatch& sb) override;
  void show();
  void hide() { can_be_displayed = false; }

 private:
  String difficulty_sprite() const;
  String difficulty_res_, ballon_res_, text_font_res_, play_sound_res_;
  String descriptions_[6];  // by LanguageCode
  bool has_description_[6] = {};
  const Sprite* sprite_difficulty_ = nullptr;
  const Sprite* sprite_ballon_ = nullptr;
  TextFont* font_ = nullptr;
  Ref<Sample> bubble_out_;
  String won_text_;
  Rectangle rc_background_;
  Vector2 desc_position_, won_position_;
};

class AchievementsManager {
 public:
  static constexpr i32 DISPLAY_TIME = 5000;
  typedef Delegate<i32()> Callback;

  ~AchievementsManager();
  bool load(ResourceManager& rm, StrView asset);
  void init_from_record(const Record& r, ResourceManager& rm);
  void update(const BrainGameTime& t);
  void draw(SpriteBatch& sb);
  bool has_achievements_in_queue() const { return !queue_.empty(); }
  void queue_achievement(i32 event_type);
  BrainAchievement* achievement(i32 event_type) const;
  const Array<BrainAchievement*>& achievements() const { return list_; }
  void register_callback(i32 event_type, Callback handler);  // Register: handlers chain like a delegate
  void unregister(i32 event_type);
  void notify(i32 event_type);
  i32 verify(i32 event_type);  // the last handler's result, or -1

 private:
  struct Handlers {
    i32 event_type;
    Array<Callback> callbacks;
  };
  Handlers* handlers(i32 event_type);
  i32 pos_x_ = -1, pos_y_ = -1;
  f64 elapsed_display_ = 0;
  i32 queue_idx_ = -1;
  Array<BrainAchievement*> list_;
  Array<Handlers> events_;
  Array<BrainAchievement*> queue_;
};

}  // namespace brain
