#pragma once
// Port of SnailsEngine/StageObjects/StageProp.cs: decorations (rocks, grass, fences...) picked by prop id
// from the table in the STAGE_PROP template ("Props\\Prop"), with optional show delays and sounds.

#include "stages/stage_object.h"

namespace snails {

class StageProp : public StageObject {
 public:
  static constexpr const char* ID = "STAGE_PROP";
  struct Item {
    String id, sprite_resource, display_delay_str, sound_res;
    bool foreground = false, auto_hide_on_animation_end = false, redisplay = false, randomize_show_delay = false,
         randomize_first_frame = false;
    ThemeType theme = ThemeType::ThemeA;
    i32 show_delay = 0;
  };
  String prop_id;

  StageProp() : StageObject(StageObjectType::StageProp) {}
  void copy(const StageObject& other) override;
  void load_content() override;
  void initialize() override;
  void on_last_frame() override;
  void update(const BrainGameTime& t) override;
  void show() override;
  void init_from_record(const Record& r) override;
  static const Item* item(StrView id);
  static Ref<StageProp> create(StrView prop_id);  // Create(id): a prop by id, loaded, not initialized

 private:
  void setup_show_timer();
  const Item* properties_ = nullptr;
  f64 elapsed_hide_time_ = 0;
  Ref<Sample> sound_;
  static Array<Item> items_;  // StagePropsItems (static in the original)
};

}  // namespace snails
