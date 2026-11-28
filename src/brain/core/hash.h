#pragma once
#include "core/str.h"

namespace brain {

constexpr u32 FNV1A_SEED = 2166136261u;

inline u32 fnv1a32(const void* data, u32 size, u32 h = FNV1A_SEED) {
  const u8* p = (const u8*)data;
  for (u32 i = 0; i < size; ++i) {
    h ^= p[i];
    h *= 16777619u;
  }
  return h;
}

// Asset id: FNV-1a of the lowercased content path with '\' turned into '/'
// ("Stages\\ThemeA\\ThemeA_01" and "stages/themea/themea_01" are the same asset).
inline u32 asset_id(StrView path) {
  u32 h = FNV1A_SEED;
  for (u32 i = 0; i < path.len; ++i) {
    char c = path[i];
    if (c == '\\') c = '/';
    if (c >= 'A' && c <= 'Z') c = (char)(c - 'A' + 'a');
    h = fnv1a32(&c, 1, h);
  }
  return h;
}

}  // namespace brain
