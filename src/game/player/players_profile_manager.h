#pragma once
// Port of SnailsEngine/Player/PlayersProfileManager.cs and PlayersProfileManagerCROSS.cs (the desktop
// manager), with the save format of docs/PLAN.md: "<save dir>/profile.sav", REC1 inside an SNSV header,
// written atomically with the previous file kept as profile.sav.bak. With no profile.sav, the first load
// imports a legacy PlayerProfile.bdf or .xdf from the given folders.
//
//   "SNSV" | u16 version | u16 flags | u32 payloadSize | u32 crc32(payload) | REC1 payload
//
// The payload is the original's record tree ("Players" with "Profile" children), so legacy saves map 1:1.

#include "player/player_profile.h"

namespace snails {

class PlayersProfileManager {
 public:
  static constexpr const char* SAVE_FILENAME = "profile.sav";
  static constexpr const char* DEFAULT_PLAYER_NAME = "Player 1";
  static constexpr u16 SAVE_VERSION = 1;

  explicit PlayersProfileManager(StrView save_dir);
  ~PlayersProfileManager();

  // Folders searched for PlayerProfile.bdf / PlayerProfile.xdf when there is no profile.sav yet.
  Array<String> legacy_dirs;

  PlayerProfile* current_profile() const { return current_; }
  bool is_completed() const { return true; }
  String save_path() const;

  void add_profile(StrView name);
  void remove_profile(StrView name);
  bool exists_profile(StrView name) const { return get_profile(name) != nullptr; }
  bool new_profile(StrView name);
  void select_profile(StrView name);
  PlayerProfile* selected_profile() const { return get_profile(selected_name_); }
  PlayerProfile* get_profile(StrView name) const;
  void delete_profile();  // deletes the save file
  i32 load_profile();     // 1 when the default profile was selected, 0 when one was created
  void create_anonymous_profile();
  void create_profile(StrView name);

  void begin_load() { load(); }
  void load();
  bool save();

  // The record tree of a save (GetDataFileToSave / LoadDataFile); exposed for tests and the importer.
  void to_record(Record& out) const;
  void load_record(const Record& r);
  static bool encode_save(const Record& players, Array<u8>& out);
  static bool decode_save(const u8* data, u32 size, Record& out, String* error = nullptr);

 private:
  bool load_file(const char* path);
  String selected_name_;
  Array<PlayerProfile*> profiles_;
  PlayerProfile* current_ = nullptr;
  String save_dir_;
};

}  // namespace snails
