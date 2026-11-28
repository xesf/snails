#pragma once
// .spk pack files (layout in content/formats.h).

#include "content/formats.h"
#include "core/hashmap.h"

namespace brain {

class PackWriter {
 public:
  // Adds an asset; the id is asset_id(path). Payloads larger than 64 bytes are LZ4-compressed
  // when that makes them smaller. Returns false if the id is already used (hash collision or
  // duplicate path); collision_with then names the other path.
  bool add(StrView path, u32 type, const u8* data, u32 size, String* collision_with = nullptr);
  void finish(Array<u8>& out) const;
  u32 count() const { return entries_.size(); }

 private:
  struct Entry {
    u32 id;
    u32 type;
    String path;
    Array<u8> payload;
    u32 raw_size;
    PackCodec codec;
  };
  Array<Entry> entries_;
  U32Map<u32> by_id_;  // id -> index in entries_
};

struct PackEntry {
  u32 id;
  u32 type;
  u32 offset;
  u32 size;
  u32 raw_size;
  PackCodec codec;
  StrView path;
};

// Reads a pack held in memory (the caller owns the bytes and keeps them alive).
class PackReader {
 public:
  bool open(const u8* data, u32 size, String* error = nullptr);
  u32 count() const { return entries_.size(); }
  const PackEntry& entry(u32 i) const { return entries_[i]; }
  const PackEntry* find(u32 id) const;
  const PackEntry* find(StrView path) const { return find(asset_id(path)); }
  // Decompresses (or copies) an entry's payload.
  bool read(const PackEntry& e, Array<u8>& out) const;
  u32 content_hash() const { return content_hash_; }

 private:
  const u8* data_ = nullptr;
  u32 size_ = 0;
  u32 content_hash_ = 0;
  Array<PackEntry> entries_;  // sorted by id
};

}  // namespace brain
