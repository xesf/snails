#include <stdlib.h>
#include <unistd.h>

#include "configuration/game_settings.h"
#include "content/library.h"
#include "core/file.h"
#include "gfx/soft_device.h"
#include "player/players_profile_manager.h"
#include "resources/resource_manager.h"
#include "stages/levels.h"
#include "test.h"

using namespace brain;
using namespace snails;

namespace {
// Packs, a resource manager and the game settings in services(), as SnailsGame sets them up.
struct GameEnv {
  ContentLibrary lib;
  SoftDevice dev{8, 8};
  ResourceManager* rm = nullptr;
  GameSettings gs;
  Services saved = services();
  bool ok = false;
  GameEnv() {
    if (!lib.load_all(SNAILS_CONTENT_DIR)) return;
    rm = new ResourceManager(dev, lib);
    services().resources = rm;
    const Record* r = rm->record(generic_consts::SETTINGS_RESOURCE_NAME, CACHE_STATIC);
    ok = r && gs.load(*r, "MacOSX");
    services().brain_settings = &gs;
  }
  ~GameEnv() {
    Levels::destroy();
    services().resources = saved.resources;
    services().brain_settings = saved.brain_settings;
    services().current_language = saved.current_language;
    delete rm;
  }
};

String temp_dir() {
  char tmpl[] = "/tmp/snails-test-XXXXXX";
  const char* d = mkdtemp(tmpl);
  return String(d ? d : "/tmp");
}
}  // namespace

TEST(game_settings_and_levels_catalogue) {
  GameEnv env;
  if (!env.ok) {
    printf("  (skipped: no packs in %s)\n", SNAILS_CONTENT_DIR);
    return;
  }
  CHECK(env.gs.languages == 0x3f);  // all six languages
  CHECK(env.gs.default_sound_volume == 1.0f);
  Levels* l = Levels::load();
  CHECK(l && l->stages().size() == (u32)Levels::TOTAL_NUM_STAGES);
  for (i32 t = 0; t < 4; ++t) CHECK(l->stages_count_for_theme((ThemeType)t) == Levels::MAX_NUMBER_STAGES_PER_THEME);
  const LevelStage* s = l->find_stage_info(ThemeType::ThemeB, 3);
  CHECK(s && s->stage_nr == 3 && s->theme_id == ThemeType::ThemeB && !s->stage_key.empty());
  CHECK(l->next_stage(s) == l->find_stage_info(ThemeType::ThemeB, 4));
  CHECK(Levels::unlocked_stages_needed(ThemeType::ThemeD, ThemeType::ThemeB) == 13);
}

TEST(profile_save_round_trip) {
  GameEnv env;
  if (!env.ok) {
    printf("  (skipped: no packs in %s)\n", SNAILS_CONTENT_DIR);
    return;
  }
  String dir = temp_dir();
  {
    PlayersProfileManager pm(dir);
    pm.load();  // nothing there: creates "Player 1" and saves
    PlayerProfile* p = pm.current_profile();
    CHECK(p && p->name == "Player 1" && p->sound_volume() == 100);
    CHECK(p->player_stats.stages_stat.size() == 1);  // the first stage of the garden is unlocked
    CHECK(p->player_stats.is_theme_unlocked(ThemeType::ThemeA) && !p->player_stats.is_theme_unlocked(ThemeType::ThemeB));
    p->set_music_volume(40);
    p->mark_tutorial_topic_as_read(101);
    p->mark_achievement_earned(22);
    p->player_stats.set_total_gold_coins(7);
    CHECK(!p->set_sound_volume(101) && p->sound_volume() == 100);
    CHECK(pm.save());
  }
  {
    PlayersProfileManager pm(dir);
    pm.load();
    PlayerProfile* p = pm.current_profile();
    CHECK(p && p->music_volume() == 40 && p->is_tutorial_topic_read(101) && p->is_achievement_earned(22));
    CHECK(p->player_stats.total_gold_coins() == 7);
  }
  String bak = dir;
  bak.append("/profile.sav.bak");
  CHECK(file_exists(bak.c_str()));
  // A damaged save falls back to the backup.
  String path = dir;
  path.append("/profile.sav");
  Array<u8> bytes;
  CHECK(file_read(path.c_str(), bytes));
  bytes[bytes.size() - 1] ^= 0xff;
  Record r;
  CHECK(!PlayersProfileManager::decode_save(bytes.data(), bytes.size(), r));
}

TEST(profile_imports_legacy_bdf) {
  GameEnv env;
  const char* legacy = SNAILS_SOURCE_DIR "/tests/data/legacy";
  if (!env.ok || !file_exists(SNAILS_SOURCE_DIR "/tests/data/legacy/PlayerProfile.bdf")) {
    printf("  (skipped: needs packs and tests/data/legacy/PlayerProfile.bdf)\n");
    return;
  }
  String dir = temp_dir();
  PlayersProfileManager pm(dir);
  pm.legacy_dirs.push(String(legacy));
  pm.load();
  PlayerProfile* p = pm.current_profile();
  CHECK(p != nullptr && !p->name.empty());
  CHECK(p && !p->player_stats.stages_stat.empty());
  String path = dir;
  path.append("/profile.sav");
  CHECK(file_exists(path.c_str()));  // the import is kept in the new format
  if (p) printf("  legacy profile '%s': %u stages, sound %d, music %d\n", p->name.c_str(),
                p->player_stats.stages_stat.size(), p->sound_volume(), p->music_volume());
}
