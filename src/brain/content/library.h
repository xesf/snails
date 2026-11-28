#pragma once
// ContentLibrary: the loaded .spk packs, searchable by asset path. Later packs override earlier ones,
// so a mod or patch pack can replace assets.

#include "content/pack.h"

namespace brain {

class ContentLibrary {
 public:
  // Loads <dir>/<name>.spk; returns false if missing or invalid.
  bool load_pack(const char* dir, const char* name, String* error = nullptr);
  // Loads every .spk in dir (core first, then the rest by name).
  u32 load_all(const char* dir);

  const PackEntry* find(StrView path, const PackReader** pack = nullptr) const;
  // Decompressed payload of an asset of the given type; false if missing or of another type.
  bool read(StrView path, u32 type, Array<u8>& out) const;

 private:
  struct Pack {
    String name;
    Array<u8> bytes;
    PackReader reader;
  };
  Array<Pack*> packs_;  // pointers: PackReader keeps views into bytes

 public:
  ContentLibrary() = default;
  ContentLibrary(const ContentLibrary&) = delete;
  ContentLibrary& operator=(const ContentLibrary&) = delete;
  ~ContentLibrary();
};

}  // namespace brain
