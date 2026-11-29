#include "player/players_profile_manager.h"

#include <stdio.h>
#include <string.h>

#include "audio/audio_managers.h"
#include "codec/codec.h"
#include "content/formats.h"
#include "core/file.h"
#include "core/log.h"
#include "data/record_io.h"
#include "game_services.h"
#include "player/achievements_type.h"
#include "stages/levels.h"

namespace snails {

PlayersProfileManager::PlayersProfileManager(StrView save_dir) : save_dir_(save_dir) {}

PlayersProfileManager::~PlayersProfileManager() {
  for (PlayerProfile* p : profiles_) delete p;
}

String PlayersProfileManager::save_path() const { return String::format("%s/%s", save_dir_.c_str(), SAVE_FILENAME); }

void PlayersProfileManager::add_profile(StrView name) {
  PlayerProfile* p = new PlayerProfile(name);
  profiles_.push(p);
  if (profiles_.size() == 1) {
    current_ = p;
    selected_name_ = name;
  }
}

void PlayersProfileManager::remove_profile(StrView name) {
  String n(name);  // name may point into a profile about to be deleted
  for (u32 i = 0; i < profiles_.size();) {
    if (profiles_[i]->name == n.view()) {
      if (current_ == profiles_[i]) current_ = nullptr;
      delete profiles_[i];
      profiles_.remove_at(i);
    } else {
      ++i;
    }
  }
  if (n == selected_name_.view()) {
    selected_name_ = "";
    if (profiles_.size() == 1) select_profile("");
  }
}

bool PlayersProfileManager::new_profile(StrView name) {
  if (!exists_profile(name)) {
    add_profile(name);
    select_profile(name);
    return true;
  }
  select_profile(name);
  return false;  // already exists
}

void PlayersProfileManager::select_profile(StrView name) {
  if (name.len == 0 && profiles_.size() == 1) {
    current_ = profiles_[0];
    selected_name_ = profiles_[0]->name;
  }
  // As in the original, the lookup by name follows even for "": with no profile called "", the current
  // profile ends up null.
  current_ = get_profile(name);
  if (current_) {
    selected_name_ = name;
    // The demo's reset of a non-demo last stage (BrainGame.IsTrial) is not ported: no demo build.
    Levels::current_theme = current_->last_played_theme;
    Levels::current_stage_nr = current_->last_played_stage_nr;
    if (SampleManager* sm = services().samples) sm->set_master_volume(current_->sound_volume() / 100.0f);
    if (MusicManager* mm = services().music) mm->set_master_volume(current_->music_volume() / 100.0f);
  }
  register_achievements();
}

PlayerProfile* PlayersProfileManager::get_profile(StrView name) const {
  for (PlayerProfile* p : profiles_)
    if (p->name == name) return p;
  return nullptr;
}

void PlayersProfileManager::delete_profile() {
  String path = save_path();
  remove(path.c_str());
}

i32 PlayersProfileManager::load_profile() {
  if (exists_profile(selected_name_)) {
    String n = selected_name_;
    select_profile(n);
    return 1;
  }
  if (!current_) create_profile(StrView());
  return 0;
}

void PlayersProfileManager::create_anonymous_profile() {
  if (current_) return;
  new_profile(DEFAULT_PLAYER_NAME);
  if (current_) current_->is_anonymous = true;
}

void PlayersProfileManager::create_profile(StrView name) {
  if (!current_) new_profile(name.len ? name : StrView(DEFAULT_PLAYER_NAME));
  if (current_) current_->set_viewport(services().viewport);  // SnailsGame.Viewport
  register_achievements();
  save();
}

void PlayersProfileManager::to_record(Record& out) const {
  out = Record();
  out.name = "Players";
  out.add("defaultProfile", FieldValue::str(selected_name_));
  for (const PlayerProfile* p : profiles_) p->to_record(out.add_child("Profile"));
}

void PlayersProfileManager::load_record(const Record& r) {
  selected_name_ = r.get_string("defaultProfile");
  Array<const Record*> list;
  r.select("Profile", list);
  if (list.empty()) return;
  for (PlayerProfile* p : profiles_) delete p;
  profiles_.clear();
  current_ = nullptr;
  for (const Record* pr : list) {
    PlayerProfile* p = new PlayerProfile("");
    p->init_from_record(*pr);
    profiles_.push(p);
  }
}

static void put16(Array<u8>& o, u16 v) { o.push((u8)v); o.push((u8)(v >> 8)); }
static void put32(Array<u8>& o, u32 v) { for (int i = 0; i < 4; ++i) o.push((u8)(v >> (8 * i))); }
static u32 get32(const u8* p) { return (u32)p[0] | (u32)p[1] << 8 | (u32)p[2] << 16 | (u32)p[3] << 24; }

bool PlayersProfileManager::encode_save(const Record& players, Array<u8>& out) {
  Array<u8> payload;
  rec1_encode(players, payload);
  out.clear();
  const char magic[4] = {'S', 'N', 'S', 'V'};
  for (char c : magic) out.push((u8)c);
  put16(out, SAVE_VERSION);
  put16(out, 0);
  put32(out, payload.size());
  put32(out, crc32(payload.data(), payload.size()));
  for (u8 b : payload) out.push(b);
  return true;
}

bool PlayersProfileManager::decode_save(const u8* data, u32 size, Record& out, String* error) {
  if (size < 16 || memcmp(data, "SNSV", 4) != 0) {
    if (error) *error = "not a save file";
    return false;
  }
  u16 version = (u16)(data[4] | data[5] << 8);
  if (version > SAVE_VERSION) {
    if (error) *error = String::format("save version %u is newer than this game", version);
    return false;
  }
  u32 n = get32(data + 8), crc = get32(data + 12);
  if (n > size - 16 || crc32(data + 16, n) != crc) {
    if (error) *error = "save file is damaged (size or checksum)";
    return false;
  }
  return rec1_decode(data + 16, n, out, error);
}

bool PlayersProfileManager::load_file(const char* path) {
  Array<u8> bytes;
  if (!file_read(path, bytes)) return false;
  Record r;
  String err;
  bool ok;
  StrView p(path);
  if (p.ends_with(".bdf")) ok = record_load_bdf(bytes.data(), bytes.size(), r, &err);
  else if (p.ends_with(".xdf")) ok = record_load_xml_text(StrView((const char*)bytes.data(), bytes.size()), r, &err);
  else ok = decode_save(bytes.data(), bytes.size(), r, &err);
  if (!ok) {
    BRAIN_LOG_ERROR("could not read %s: %s", path, err.c_str());
    return false;
  }
  load_record(r);
  return true;
}

void PlayersProfileManager::load() {
  String path = save_path();
  String bak = path;
  bak.append(".bak");
  bool loaded = false;
  if (file_exists(path.c_str())) loaded = load_file(path.c_str());
  if (!loaded && file_exists(bak.c_str())) loaded = load_file(bak.c_str());
  if (!loaded) {
    for (const String& dir : legacy_dirs) {
      static const char* const names[] = {"PlayerProfile.bdf", "PlayerProfile.xdf"};
      for (const char* name : names) {
        String legacy = String::format("%s/%s", dir.c_str(), name);
        if (file_exists(legacy.c_str()) && load_file(legacy.c_str())) {
          BRAIN_LOG_INFO("imported the legacy save %s", legacy.c_str());
          loaded = true;
          break;
        }
      }
      if (loaded) break;
    }
  }
  load_profile();
  if (loaded && !file_exists(path.c_str())) save();  // keep the import in the new format
}

bool PlayersProfileManager::save() {
  Record r;
  to_record(r);
  Array<u8> bytes;
  encode_save(r, bytes);
  dir_create_all(save_dir_.c_str());
  String path = save_path();
  if (file_exists(path.c_str())) {
    String bak = path;
    bak.append(".bak");
    file_rename(path.c_str(), bak.c_str());
  }
  if (!file_write_atomic(path.c_str(), bytes.data(), bytes.size())) {
    BRAIN_LOG_ERROR("could not write %s", path.c_str());
    return false;
  }
  return true;
}

}  // namespace snails
