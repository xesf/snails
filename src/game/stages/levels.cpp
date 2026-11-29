#include "stages/levels.h"

#include "configuration/game_settings.h"
#include "core/log.h"
#include "game_services.h"
#include "resources/resource_manager.h"
#include "stages/stage.h"
#include "stages/stage_data.h"

namespace snails {

ThemeType Levels::current_theme = ThemeType::ThemeA;
const LevelStage* Levels::current_level_stage = nullptr;
i32 Levels::current_stage_nr = 1;
String Levels::current_custom_stage_filename;
const ThemeSettings* Levels::current_theme_settings = nullptr;
Levels* Levels::instance_ = nullptr;

const char* theme_type_name(ThemeType t) {
  switch (t) {
    case ThemeType::ThemeA: return "ThemeA";
    case ThemeType::ThemeB: return "ThemeB";
    case ThemeType::ThemeC: return "ThemeC";
    case ThemeType::ThemeD: return "ThemeD";
    case ThemeType::None: return "None";
    case ThemeType::All: return "All";
  }
  return "None";
}

const char* LevelStage::theme() const { return theme_type_name(theme_id); }

LevelStage LevelStage::create_for_custom_stage(ThemeType theme, StrView id) {
  LevelStage s;
  s.stage_id = id;
  s.is_custom_stage = true;
  s.theme_id = theme;
  s.available_in_demo = true;
  return s;
}

Levels* Levels::load() {
  if (instance_) return instance_;
  const Record* r = services().resources->record("stages/levels", CACHE_STATIC);
  if (!r) {
    BRAIN_LOG_ERROR("stages/levels not found");
    return nullptr;
  }
  instance_ = new Levels();
  instance_->init_from_record(*r);
  return instance_;
}

void Levels::destroy() {
  delete instance_;
  instance_ = nullptr;
  current_level_stage = nullptr;
  current_theme_settings = nullptr;
}

void Levels::init_from_record(const Record& record) {
  Array<const Record*> levels;
  record.select("Level", levels);
  for (const Record* lr : levels) {
    i32 idx = 1;  // stage numbers start at 1 in each theme
    ThemeType theme = parse_theme_type(lr->get_string("theme"), ThemeType::ThemeA);
    i32 t = (i32)theme;
    if (t >= NUM_THEMES) continue;
    stages_by_theme_[t].clear();
    has_theme_[t] = true;
    ThemeSettings& ts = theme_settings_[t];
    ts.sounds = StageSound();
    if (const Record* snd = lr->select_record("Sound")) ts.sounds.init_from_record(*snd);
    ts.shadow_color = lr->get_color("shadowColor");
    ts.theme_type = theme;
    Array<const Record*> stage_records;
    lr->select("Stages\\Stage", stage_records);
    for (const Record* sr : stage_records) {
      LevelStage s;
      s.theme_id = theme;
      s.stage_id = sr->get_string("id");
      s.stage_key = sr->get_string("key");
      s.snails_to_save = sr->get_int("snailsToSave");
      s.snails_to_release = sr->get_int("snailsToRelease");
      s.target_time = TimeSpan{sr->get_time_ticks("targetTime")};
      s.gold_medal_time = TimeSpan{sr->get_time_ticks("goldMedalTime")};
      s.gold_medal_score = sr->get_int("goldMedalScore");
      s.goal = (GoalType)sr->get_int("goal");
      s.available_in_demo = sr->get_bool("availableInDemo", false);
      s.stage_nr = idx++;
      stages_by_theme_[t].push((i32)stages_.size());
      stages_.push(s);
    }
  }
}

i32 Levels::stages_count_for_theme(ThemeType theme) const {
  i32 t = (i32)theme;
  return t < NUM_THEMES && has_theme_[t] ? (i32)stages_by_theme_[t].size() : 0;
}

const LevelStage* Levels::current_stage_info() const {
  if (current_level_stage && current_level_stage->is_custom_stage) return current_level_stage;
  return find_stage_info(current_theme, current_stage_nr);
}

void Levels::increment_stage() {
  current_stage_nr++;
  if (current_stage_nr > MAX_NUMBER_STAGES_PER_THEME) {
    current_stage_nr = 1;
    current_theme = (ThemeType)((i32)current_theme + 1);
    if (current_theme > ThemeType::ThemeD) current_theme = ThemeType::ThemeA;
  }
}

i32 Levels::find_stage_index_by_id(StrView id) const {
  for (u32 i = 0; i < stages_.size(); ++i)
    if (stages_[i].stage_id == id) return (i32)i;
  return -1;
}

const LevelStage* Levels::find_stage_info(ThemeType theme, i32 stage_nr) const {
  for (const LevelStage& s : stages_)
    if (s.stage_nr == stage_nr && s.theme_id == theme) return &s;
  BRAIN_LOG_ERROR("Stage with theme [%s] and stageNr[%d] not found.", theme_type_name(theme), stage_nr);
  return nullptr;
}

const LevelStage* Levels::first_level_stage_from_theme(ThemeType theme) const {
  for (const LevelStage& s : stages_)
    if (s.theme_id == theme) return &s;
  return nullptr;
}

const LevelStage* Levels::get_level_stage(StrView stage_id) const {
  for (const LevelStage& s : stages_)
    if (s.stage_id == stage_id) return &s;
  return nullptr;
}

const LevelStage* Levels::next_stage(const LevelStage* s) const {
  if (!s) return stages_.empty() ? nullptr : &stages_[0];
  if (s->is_custom_stage) return nullptr;
  i32 idx = stage_index(*s) + 1;
  if (idx >= TOTAL_NUM_STAGES || idx >= (i32)stages_.size()) return nullptr;
  return &stages_[(u32)idx];
}

i32 Levels::unlocked_stages_needed(ThemeType theme_to_unlock, ThemeType theme) {
  switch (theme_to_unlock) {
    case ThemeType::ThemeA: return 0;
    case ThemeType::ThemeB: return theme == ThemeType::ThemeA ? 6 : 0;  // stages needed in "The Garden"
    case ThemeType::ThemeC:
      if (theme == ThemeType::ThemeA) return 12;
      if (theme == ThemeType::ThemeB) return 10;
      return 0;
    case ThemeType::ThemeD:
      if (theme == ThemeType::ThemeA) return 17;
      if (theme == ThemeType::ThemeB) return 13;
      if (theme == ThemeType::ThemeC) return 9;
      return 0;
    default: return 0;
  }
}

bool Levels::is_locked_in_demo(ThemeType theme) const {
  i32 t = (i32)theme;
  if (t >= NUM_THEMES) return true;
  for (i32 i : stages_by_theme_[t])
    if (stages_[(u32)i].available_in_demo) return false;
  return true;
}

Levels::~Levels() {
  delete stage_;
  delete stage_data_;
}

void Levels::reload_stage_data() {
  delete stage_data_;
  stage_data_ = new StageData();
  const Record* r = services().resources->record("stages/stagedata", resource_manager_ids::STAGE_THEME_RESOURCES);
  if (!r) {
    BRAIN_LOG_ERROR("stages/stagedata not found");
    return;
  }
  stage_data_->init_from_record(*r);
  stage_data_->load_content(current_theme);
}

void Levels::load_content() {
  reload_stage_data();
  current_stage_sound_ = &theme_settings_[(i32)current_theme].sounds;
  current_stage_sound_->initialize();
  current_stage_sound_->load_content();
}

void Levels::unload_current_stage() {
  delete stage_;
  stage_ = nullptr;
}

void Levels::unload_content() {
  unload_current_stage();
  ResourceManager& rm = *services().resources;
  rm.unload(resource_manager_ids::STAGE_THEME_RESOURCES);
  rm.unload(resource_manager_ids::TUTORIAL_RESOURCES);
}

Stage* Levels::load_stage(ThemeType theme, i32 stage_nr) {
  const LevelStage* s = find_stage_info(theme, stage_nr);
  return s ? load_stage(s->stage_id, true) : nullptr;
}

Stage* Levels::load_stage(StrView stage_id, bool for_gameplay, const Record* source) {
  Stage::loading_context = for_gameplay ? Stage::StageLoadingContext::Gameplay : Stage::StageLoadingContext::StageEditor;
  stage_idx_ = find_stage_index_by_id(stage_id);
  if (stage_idx_ == -1) stage_idx_ = 0;
  const LevelStage& ls = stages_[(u32)stage_idx_];
  current_theme = ls.theme_id;
  current_stage_nr = ls.stage_nr;
  current_theme_settings = &theme_settings_[(i32)current_theme];
  if (previous_theme_ != StrView(ls.theme())) {  // a new theme: drop the previous theme's resources
    if (!previous_theme_.empty()) unload_content();
    load_content();
    previous_theme_ = ls.theme();
  }
  unload_current_stage();
  String res = String::format("stages/%s/%s", ls.theme(), ls.stage_id.c_str());
  const Record* r = source ? source : services().resources->record(res, CACHE_TEMPORARY);
  if (!r) {
    BRAIN_LOG_ERROR("stage '%s' not found", res.c_str());
    return nullptr;
  }
  stage_ = new Stage(ls);
  stage_->init_from_record(*r);
  stage_->initialize();
  stage_->load_content();
  stage_->level_stage = ls;
  current_level_stage = &ls;
  if (for_gameplay && stage_->key() != ls.stage_key) {
    BRAIN_LOG_ERROR("Unable to load stage.");  // the key guards against copied stage files
    unload_current_stage();
    return nullptr;
  }
  return stage_;
}

}  // namespace snails
