// LZ4 block format: sequences of [token][literal length+][literals][offset u16][match length+].
// The last sequence has literals only; the last 5 bytes are always literals and a match never
// starts within the last 12 bytes (format end conditions).

#include "codec/codec.h"

#include <string.h>

namespace brain {

namespace {
constexpr u32 MIN_MATCH = 4;
constexpr u32 LAST_LITERALS = 5;
constexpr u32 MF_LIMIT = 12;
constexpr u32 HASH_BITS = 14;
constexpr u32 MAX_OFFSET = 65535;

u32 read32(const u8* p) { u32 v; memcpy(&v, p, 4); return v; }
u32 hash4(u32 v) { return (v * 2654435761u) >> (32 - HASH_BITS); }

void put_length(Array<u8>& out, u32 len) {
  while (len >= 255) { out.push(255); len -= 255; }
  out.push((u8)len);
}

void emit(Array<u8>& out, const u8* lit, u32 lit_len, u32 offset, u32 match_len, bool last) {
  u32 ml = last ? 0 : match_len - MIN_MATCH;
  u8 token = (u8)((lit_len >= 15 ? 15 : lit_len) << 4) | (u8)(last ? 0 : (ml >= 15 ? 15 : ml));
  out.push(token);
  if (lit_len >= 15) put_length(out, lit_len - 15);
  for (u32 i = 0; i < lit_len; ++i) out.push(lit[i]);
  if (last) return;
  out.push((u8)(offset & 0xFF));
  out.push((u8)(offset >> 8));
  if (ml >= 15) put_length(out, ml - 15);
}
}  // namespace

void lz4_compress(const u8* src, u32 size, Array<u8>& out) {
  out.clear();
  out.reserve(size / 2 + 16);
  static_assert(HASH_BITS <= 16, "table on the stack");
  i32 table[1 << HASH_BITS];
  for (i32& t : table) t = -1;

  u32 anchor = 0, i = 0;
  if (size >= MF_LIMIT + 1) {
    u32 match_limit = size - MF_LIMIT;  // last position a match may start
    while (i < match_limit) {
      u32 h = hash4(read32(src + i));
      i32 cand = table[h];
      table[h] = (i32)i;
      if (cand >= 0 && i - (u32)cand <= MAX_OFFSET && read32(src + cand) == read32(src + i)) {
        u32 len = MIN_MATCH;
        u32 max_len = size - LAST_LITERALS - i;
        while (len < max_len && src[cand + len] == src[i + len]) ++len;
        emit(out, src + anchor, i - anchor, i - (u32)cand, len, false);
        i += len;
        anchor = i;
        continue;
      }
      ++i;
    }
  }
  emit(out, src + anchor, size - anchor, 0, 0, true);
}

bool lz4_decompress(const u8* src, u32 size, u8* dst, u32 raw_size) {
  u32 ip = 0, op = 0;
  while (ip < size) {
    u8 token = src[ip++];
    u32 lit = token >> 4;
    if (lit == 15) {
      u8 b;
      do {
        if (ip >= size) return false;
        b = src[ip++];
        lit += b;
      } while (b == 255);
    }
    if (ip + lit > size || op + lit > raw_size) return false;
    memcpy(dst + op, src + ip, lit);
    ip += lit;
    op += lit;
    if (ip == size) break;  // last sequence: literals only
    if (ip + 2 > size) return false;
    u32 offset = (u32)src[ip] | ((u32)src[ip + 1] << 8);
    ip += 2;
    if (offset == 0 || offset > op) return false;
    u32 len = (token & 15);
    if (len == 15) {
      u8 b;
      do {
        if (ip >= size) return false;
        b = src[ip++];
        len += b;
      } while (b == 255);
    }
    len += MIN_MATCH;
    if (op + len > raw_size) return false;
    for (u32 k = 0; k < len; ++k, ++op) dst[op] = dst[op - offset];  // overlapping copy is valid
  }
  return op == raw_size;
}

}  // namespace brain
