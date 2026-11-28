// DEFLATE decoder (RFC 1951) with canonical Huffman tables, plus the zlib wrapper (RFC 1950).

#include "codec/codec.h"

namespace brain {

namespace {

struct BitReader {
  const u8* p;
  u32 n;
  u32 pos = 0;  // byte position
  u32 bitbuf = 0;
  u32 bitcnt = 0;
  bool overrun = false;

  u32 bits(u32 count) {  // count <= 16
    while (bitcnt < count) {
      u32 byte = 0;
      if (pos < n) byte = p[pos++];
      else overrun = true;
      bitbuf |= byte << bitcnt;
      bitcnt += 8;
    }
    u32 v = bitbuf & ((1u << count) - 1);
    bitbuf >>= count;
    bitcnt -= count;
    return v;
  }
  void align() { bitbuf = 0; bitcnt = 0; }
};

struct Huffman {
  u16 count[16];  // codes per length
  u16 symbol[320];
};

// Builds canonical tables from code lengths. Returns false for over-subscribed sets.
bool build(Huffman& h, const u8* lengths, u32 n) {
  for (u32 i = 0; i < 16; ++i) h.count[i] = 0;
  for (u32 i = 0; i < n; ++i) h.count[lengths[i]]++;
  h.count[0] = 0;
  i32 left = 1;
  for (u32 len = 1; len < 16; ++len) {
    left <<= 1;
    left -= h.count[len];
    if (left < 0) return false;
  }
  u16 offs[16];
  offs[1] = 0;
  for (u32 len = 1; len < 15; ++len) offs[len + 1] = (u16)(offs[len] + h.count[len]);
  for (u32 i = 0; i < n; ++i)
    if (lengths[i]) h.symbol[offs[lengths[i]]++] = (u16)i;
  return true;
}

// Decodes one symbol, reading the code MSB-first one bit at a time (puff.c style).
i32 decode(BitReader& br, const Huffman& h) {
  i32 code = 0, first = 0, index = 0;
  for (u32 len = 1; len < 16; ++len) {
    code |= (i32)br.bits(1);
    i32 count = h.count[len];
    if (code - count < first) return h.symbol[index + (code - first)];
    index += count;
    first += count;
    first <<= 1;
    code <<= 1;
  }
  return -1;
}

const u16 kLenBase[29] = {3, 4, 5, 6, 7, 8, 9, 10, 11, 13, 15, 17, 19, 23, 27, 31,
                          35, 43, 51, 59, 67, 83, 99, 115, 131, 163, 195, 227, 258};
const u8 kLenExtra[29] = {0, 0, 0, 0, 0, 0, 0, 0, 1, 1, 1, 1, 2, 2, 2, 2, 3, 3, 3, 3, 4, 4, 4, 4, 5, 5, 5, 5, 0};
const u16 kDistBase[30] = {1, 2, 3, 4, 5, 7, 9, 13, 17, 25, 33, 49, 65, 97, 129, 193,
                           257, 385, 513, 769, 1025, 1537, 2049, 3073, 4097, 6145, 8193, 12289, 16385, 24577};
const u8 kDistExtra[30] = {0, 0, 0, 0, 1, 1, 2, 2, 3, 3, 4, 4, 5, 5, 6, 6,
                           7, 7, 8, 8, 9, 9, 10, 10, 11, 11, 12, 12, 13, 13};

bool codes(BitReader& br, const Huffman& lit, const Huffman& dist, Array<u8>& out) {
  for (;;) {
    i32 sym = decode(br, lit);
    if (sym < 0 || br.overrun) return false;
    if (sym < 256) { out.push((u8)sym); continue; }
    if (sym == 256) return true;
    sym -= 257;
    if (sym >= 29) return false;
    u32 len = kLenBase[sym] + br.bits(kLenExtra[sym]);
    i32 ds = decode(br, dist);
    if (ds < 0 || ds >= 30) return false;
    u32 d = kDistBase[ds] + br.bits(kDistExtra[ds]);
    if (d > out.size()) return false;
    u32 from = out.size() - d;
    for (u32 k = 0; k < len; ++k) out.push(out[from + k]);
  }
}

bool fixed_block(BitReader& br, Array<u8>& out) {
  // Rebuilt per block (cheap) so decoding is thread-safe without shared state.
  Huffman lit, dist;
  {
    u8 l[288];
    u32 i = 0;
    for (; i < 144; ++i) l[i] = 8;
    for (; i < 256; ++i) l[i] = 9;
    for (; i < 280; ++i) l[i] = 7;
    for (; i < 288; ++i) l[i] = 8;
    build(lit, l, 288);
    u8 d[30];
    for (i = 0; i < 30; ++i) d[i] = 5;
    build(dist, d, 30);
  }
  return codes(br, lit, dist, out);
}

bool dynamic_block(BitReader& br, Array<u8>& out) {
  static const u8 order[19] = {16, 17, 18, 0, 8, 7, 9, 6, 10, 5, 11, 4, 12, 3, 13, 2, 14, 1, 15};
  u32 nlen = br.bits(5) + 257, ndist = br.bits(5) + 1, ncode = br.bits(4) + 4;
  if (nlen > 286 || ndist > 30) return false;
  u8 lengths[320] = {0};
  for (u32 i = 0; i < ncode; ++i) lengths[order[i]] = (u8)br.bits(3);
  Huffman lencode;
  if (!build(lencode, lengths, 19)) return false;
  u32 idx = 0;
  while (idx < nlen + ndist) {
    i32 sym = decode(br, lencode);
    if (sym < 0 || br.overrun) return false;
    if (sym < 16) { lengths[idx++] = (u8)sym; continue; }
    u8 val = 0;
    u32 rep;
    if (sym == 16) {
      if (idx == 0) return false;
      val = lengths[idx - 1];
      rep = 3 + br.bits(2);
    } else if (sym == 17) {
      rep = 3 + br.bits(3);
    } else {
      rep = 11 + br.bits(7);
    }
    if (idx + rep > nlen + ndist) return false;
    while (rep--) lengths[idx++] = val;
  }
  if (lengths[256] == 0) return false;
  Huffman lit, dist;
  if (!build(lit, lengths, nlen) || !build(dist, lengths + nlen, ndist)) return false;
  return codes(br, lit, dist, out);
}

}  // namespace

bool inflate_raw(const u8* src, u32 size, Array<u8>& out) {
  BitReader br{src, size};
  for (;;) {
    u32 last = br.bits(1);
    u32 type = br.bits(2);
    bool ok;
    if (type == 0) {
      br.align();
      if (br.pos + 4 > size) return false;
      u32 len = (u32)src[br.pos] | ((u32)src[br.pos + 1] << 8);
      u32 nlen = (u32)src[br.pos + 2] | ((u32)src[br.pos + 3] << 8);
      br.pos += 4;
      if (len != (~nlen & 0xFFFF) || br.pos + len > size) return false;
      for (u32 i = 0; i < len; ++i) out.push(src[br.pos + i]);
      br.pos += len;
      ok = true;
    } else if (type == 1) {
      ok = fixed_block(br, out);
    } else if (type == 2) {
      ok = dynamic_block(br, out);
    } else {
      return false;
    }
    if (!ok || br.overrun) return false;
    if (last) return true;
  }
}

bool zlib_inflate(const u8* src, u32 size, Array<u8>& out) {
  if (size < 6) return false;
  u8 cmf = src[0], flg = src[1];
  if ((cmf & 0x0F) != 8 || ((cmf << 8) | flg) % 31 != 0 || (flg & 0x20)) return false;
  out.clear();
  if (!inflate_raw(src + 2, size - 6, out)) return false;
  u32 a = 1, b = 0;
  for (u32 i = 0; i < out.size(); ++i) {
    a = (a + out[i]) % 65521;
    b = (b + a) % 65521;
  }
  const u8* t = src + size - 4;
  u32 expected = ((u32)t[0] << 24) | ((u32)t[1] << 16) | ((u32)t[2] << 8) | t[3];
  return ((b << 16) | a) == expected;
}

}  // namespace brain
