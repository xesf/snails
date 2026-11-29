#pragma once
// Port of SnailsEngine/Stages/Levels.cs: LevelStage, ThemeSettings and the Levels catalogue (stages/levels).
// Also stage loading (LoadStage, LoadContent) and each theme's StageSound.

#include "consts.h"
#include "core/game_time.h"
#include "data/record.h"
#include "stages/stage_sound.h"

namespace snails {

struct LevelStage {
  String stage_id;
  String stage_key;  // null in the original for custom stages
  ThemeType theme_id = ThemeType::ThemeA;
  i32 stage_nr = 0;
  i32 snails_to_save = 0, snails_to_release = 0;
  TimeSpan target_time, gold_medal_time;
  i32 gold_medal_score = 0;
  GoalType goal = GoalType::SnailDelivery;
  bool available_in_demo = false;
  bool is_custom_stage = false;
  String custom_stage_filename;

  const char* theme() const;  // ThemeId.ToString()
  static LevelStage create_for_custom_stage(ThemeType theme, StrView id);
};

struct ThemeSettings {
  ThemeType theme_type = ThemeType::ThemeA;
  StageSound sounds;  // _sounds
  Color shadow_color;
};

const char* theme_type_name(ThemeType t);

class Stage;
class StageData;

class Levels {
 public:
  static constexpr i32 CUSTOM_STAGE_NR = 9999;
  static constexpr i32 NUM_THEMES = 4;
  static constexpr i32 MAX_NUMBER_STAGES_PER_THEME = 21;
  static constexpr i32 TOTAL_NUM_STAGES = NUM_THEMES * MAX_NUMBER_STAGES_PER_THEME;

  // The original's statics.
  static ThemeType current_theme;
  static const LevelStage* current_level_stage;
  static i32 current_stage_nr;  // 1 .. MAX_NUMBER_STAGES_PER_THEME
  static String current_custom_stage_filename;
  static const ThemeSettings* current_theme_settings;

  // Levels.Load(): the singleton, read from "stages/levels" on first use. Null if that fails.
  static Levels* load();
  static Levels* current() { return instance_; }  // Levels.CurrentLevel / Levels._instance
  static void destroy();  // engine shutdown and tests

  void init_from_record(const Record& r);
  const Array<LevelStage>& stages() const { return stages_; }
  const LevelStage& first_level_stage() const { return stages_[0]; }
  i32 stage_idx() const { return stage_idx_; }
  i32 stages_count_for_theme(ThemeType theme) const;
  const ThemeSettings& theme_settings(ThemeType t) const { return theme_settings_[(i32)t]; }

  const LevelStage* current_stage_info() const;  // GetCurrentStageInfo
  void increment_stage();
  i32 find_stage_index_by_id(StrView id) const;
  const LevelStage* find_stage_info(ThemeType theme, i32 stage_nr) const;  // threw when missing
  const LevelStage* get_level_stage(ThemeType theme, i32 nr) const { return find_stage_info(theme, nr); }
  const LevelStage* first_level_stage_from_theme(ThemeType theme) const;
  const LevelStage* get_level_stage(i32 idx) const { return idx >= 0 && idx < (i32)stages_.size() ? &stages_[(u32)idx] : nullptr; }
  const LevelStage* get_level_stage(StrView stage_id) const;
  static i32 stage_index(const LevelStage& s) { return (i32)s.theme_id * MAX_NUMBER_STAGES_PER_THEME + s.stage_nr - 1; }
  const LevelStage* next_stage(const LevelStage* s) const;
  static i32 unlocked_stages_needed(ThemeType theme_to_unlock, ThemeType theme);
  bool is_locked_in_demo(ThemeType theme) const;

  // Stage loading (LoadStage, LoadContent, ReloadStageData, UnloadContent).
  StageData* stage_data() const { return stage_data_; }
  Stage* stage() const { return stage_; }
  StageSound* stage_sound() const { return current_stage_sound_; }  // StageSound
  Stage* load_stage(ThemeType theme, i32 stage_nr);
  // `source`: the stage record to build from instead of the pack's (the editor's edited copy).
  Stage* load_stage(StrView stage_id, bool for_gameplay = true, const Record* source = nullptr);
  void unload_content();
  ~Levels();

 private:
  Levels() = default;
  static Levels* instance_;
  Array<LevelStage> stages_;
  Array<i32> stages_by_theme_[NUM_THEMES];  // indices into stages_
  bool has_theme_[NUM_THEMES] = {};
  ThemeSettings theme_settings_[NUM_THEMES];
  StageSound* current_stage_sound_ = nullptr;
  i32 stage_idx_ = 0;
  StageData* stage_data_ = nullptr;
  Stage* stage_ = nullptr;
  String previous_theme_;
  void load_content();
  void reload_stage_data();
  void unload_current_stage();
};

}  // namespace snails
