#pragma once
// Open-addressing hash map keyed by u32 (asset ids, string hashes). Linear probing, power-of-two
// capacity, kept at most half full. Use StrMap for String keys.

#include "core/array.h"
#include "core/hash.h"

namespace brain {

template <typename V>
class U32Map {
 public:
  V* find(u32 key) {
    if (slots_.empty()) return nullptr;
    for (u32 i = start(key); ; i = (i + 1) & mask()) {
      Slot& s = slots_[i];
      if (!s.used) return nullptr;
      if (s.key == key) return &s.value;
    }
  }
  const V* find(u32 key) const { return const_cast<U32Map*>(this)->find(key); }

  // Inserts or replaces.
  V& set(u32 key, V value) {
    if ((count_ + 1) * 2 > slots_.size()) rehash(slots_.empty() ? 16 : slots_.size() * 2);
    Slot* s = probe(key);
    if (!s->used) { s->used = true; s->key = key; ++count_; }
    s->value = move(value);
    return s->value;
  }
  u32 size() const { return count_; }

 private:
  struct Slot {
    u32 key = 0;
    bool used = false;
    V value{};
  };
  u32 mask() const { return slots_.size() - 1; }
  u32 start(u32 key) const { return (key * 2654435761u) & mask(); }
  Slot* probe(u32 key) {
    for (u32 i = start(key); ; i = (i + 1) & mask())
      if (!slots_[i].used || slots_[i].key == key) return &slots_[i];
  }
  void rehash(u32 cap) {
    Array<Slot> old = move(slots_);
    slots_.resize(cap);
    count_ = 0;
    for (Slot& s : old)
      if (s.used) set(s.key, move(s.value));
  }

  Array<Slot> slots_;
  u32 count_ = 0;
};

// String-keyed map: buckets by FNV-1a hash, compares the full key.
template <typename V>
class StrMap {
 public:
  const V* find(StrView key) const { return const_cast<StrMap*>(this)->find(key); }
  V* find(StrView key) {
    Bucket* b = buckets_.find(fnv1a32(key.ptr, key.len));
    if (!b) return nullptr;
    for (Entry& e : b->entries)
      if (e.key == key) return &e.value;
    return nullptr;
  }
  V& set(StrView key, V value) {
    u32 h = fnv1a32(key.ptr, key.len);
    Bucket* b = buckets_.find(h);
    if (!b) b = &buckets_.set(h, Bucket());
    for (Entry& e : b->entries)
      if (e.key == key) { e.value = move(value); return e.value; }
    Entry& e = b->entries.push();
    e.key = key;
    e.value = move(value);
    ++count_;
    return e.value;
  }
  u32 size() const { return count_; }

 private:
  struct Entry {
    String key;
    V value{};
  };
  struct Bucket {
    Array<Entry> entries;
  };
  U32Map<Bucket> buckets_;
  u32 count_ = 0;
};

}  // namespace brain
