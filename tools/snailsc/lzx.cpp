// LZX decompression as used by XNA content (.xnb, flag 0x80).
//
// Container: the compressed data is a series of frames. Each frame starts with a big-endian header:
//   [hi lo]            block size (input bytes), frame size 0x8000 (output bytes)
//   [0xFF fh fl bh bl] frame size, then block size (the last frame is usually shorter)
// The LZX state (window, repeated offsets, Huffman lengths, the current block) carries across frames;
// the bit reader restarts at each frame because frames are 16-bit aligned byte ranges.
//
// LZX itself (window 2^16, so 32 position slots): blocks are verbatim (1), aligned offset (2) or
// uncompressed (3). Huffman code lengths are sent delta-coded against the previous block through a
// 20-symbol pretree. Bits are read MSB-first from 16-bit little-endian words.

#include <string.h>

#include "xnb.h"

using namespace brain;

namespace snailsc {

namespace {

constexpr u32 WINDOW_BITS = 16;
constexpr u32 WINDOW_SIZE = 1u << WINDOW_BITS;
constexpr u32 NUM_POSITION_SLOTS = 32;
constexpr u32 NUM_CHARS = 256;
constexpr u32 MAIN_SIZE = NUM_CHARS + NUM_POSITION_SLOTS * 8;
constexpr u32 LENGTH_SIZE = 249;
constexpr u32 PRETREE_SIZE = 20;
constexpr u32 ALIGNED_SIZE = 8;
constexpr u32 MIN_MATCH = 2;
constexpr u32 NUM_PRIMARY_LENGTHS = 7;

enum BlockType { BLOCK_NONE = 0, BLOCK_VERBATIM = 1, BLOCK_ALIGNED = 2, BLOCK_UNCOMPRESSED = 3 };

// Canonical Huffman decoder (same canonical code assignment as DEFLATE), decoded bit by bit.
struct Huffman {
  u16 count[17];
  u16 symbol[MAIN_SIZE];
  bool empty = true;

  bool build(const u8* lengths, u32 n) {
    for (u32 i = 0; i < 17; ++i) count[i] = 0;
    for (u32 i = 0; i < n; ++i) count[lengths[i]]++;
    empty = count[0] == n;
    count[0] = 0;
    i32 left = 1;
    for (u32 len = 1; len <= 16; ++len) {
      left <<= 1;
      left -= count[len];
      if (left < 0) return false;
    }
    u16 offs[17];
    offs[1] = 0;
    for (u32 len = 1; len < 16; ++len) offs[len + 1] = (u16)(offs[len] + count[len]);
    for (u32 i = 0; i < n; ++i)
      if (lengths[i]) symbol[offs[lengths[i]]++] = (u16)i;
    return true;
  }
};

struct BitReader {
  const u8* p = nullptr;
  u32 end = 0;
  u32 pos = 0;
  u32 buf = 0;   // left-aligned
  u32 left = 0;  // valid bits in buf

  void init(const u8* data, u32 start, u32 stop) { p = data; pos = start; end = stop; buf = 0; left = 0; }
  void ensure(u32 n) {
    while (left < n) {
      u32 b0 = pos < end ? p[pos] : 0, b1 = pos + 1 < end ? p[pos + 1] : 0;
      pos += 2;
      buf |= ((b1 << 8) | b0) << (16 - left);
      left += 16;
    }
  }
  u32 peek(u32 n) { ensure(n); return buf >> (32 - n); }
  void remove(u32 n) { buf <<= n; left -= n; }
  u32 read(u32 n) {
    if (n == 0) return 0;
    if (n > 16) { u32 hi = read(16); return (hi << (n - 16)) | read(n - 16); }
    u32 v = peek(n);
    remove(n);
    return v;
  }
  i32 decode(const Huffman& h) {
    i32 code = 0, first = 0, index = 0;
    for (u32 len = 1; len <= 16; ++len) {
      code |= (i32)read(1);
      i32 count = h.count[len];
      if (code - count < first) return h.symbol[index + (code - first)];
      index += count;
      first += count;
      first <<= 1;
      code <<= 1;
    }
    return -1;
  }
};

struct Lzx {
  u8 window[WINDOW_SIZE];
  u32 window_pos = 0;
  u32 r0 = 1, r1 = 1, r2 = 1;
  u8 main_len[MAIN_SIZE];
  u8 length_len[LENGTH_SIZE];
  u8 aligned_len[ALIGNED_SIZE];
  Huffman main, length, aligned, pre;
  BlockType block_type = BLOCK_NONE;
  u32 block_length = 0;
  u32 block_remaining = 0;
  bool header_read = false;
  u32 extra_bits[51];
  u32 position_base[51];
  const char* error = nullptr;

  Lzx() {
    memset(window, 0, sizeof window);
    memset(main_len, 0, sizeof main_len);
    memset(length_len, 0, sizeof length_len);
    memset(aligned_len, 0, sizeof aligned_len);
    for (u32 i = 0, j = 0; i < 51; i += 2) {
      extra_bits[i] = j;
      if (i + 1 < 51) extra_bits[i + 1] = j;
      if (i != 0 && j < 17) ++j;
    }
    position_base[0] = 0;
    for (u32 i = 0; i < 50; ++i) position_base[i + 1] = position_base[i] + (1u << extra_bits[i]);
  }

  bool fail(const char* m) { error = m; return false; }

  // Code lengths for [first, last), delta-coded against the previous values through the pretree.
  bool read_lengths(BitReader& br, u8* lens, u32 first, u32 last) {
    u8 pre_len[PRETREE_SIZE];
    for (u32 i = 0; i < PRETREE_SIZE; ++i) pre_len[i] = (u8)br.read(4);
    if (!pre.build(pre_len, PRETREE_SIZE)) return fail("bad pretree");
    for (u32 x = first; x < last;) {
      i32 z = br.decode(pre);
      if (z < 0) return fail("bad pretree symbol");
      if (z == 17) {
        u32 y = 4 + br.read(4);
        while (y-- && x < last) lens[x++] = 0;
      } else if (z == 18) {
        u32 y = 20 + br.read(5);
        while (y-- && x < last) lens[x++] = 0;
      } else if (z == 19) {
        u32 y = 4 + br.read(1);
        i32 w = br.decode(pre);
        if (w < 0 || w > 16) return fail("bad pretree run");
        i32 v = (i32)lens[x] - w;
        if (v < 0) v += 17;
        while (y-- && x < last) lens[x++] = (u8)v;
      } else {
        i32 v = (i32)lens[x] - z;
        if (v < 0) v += 17;
        lens[x++] = (u8)v;
      }
    }
    return true;
  }

  bool read_block_header(BitReader& br, const u8* data) {
    if (block_type == BLOCK_UNCOMPRESSED) {
      if (block_length & 1) br.pos++;  // realign after an odd-length uncompressed block
      br.buf = 0;
      br.left = 0;
    }
    block_type = (BlockType)br.read(3);
    u32 hi = br.read(16), lo = br.read(8);
    block_length = block_remaining = (hi << 8) | lo;
    switch (block_type) {
      case BLOCK_ALIGNED:
        for (u32 i = 0; i < ALIGNED_SIZE; ++i) aligned_len[i] = (u8)br.read(3);
        if (!aligned.build(aligned_len, ALIGNED_SIZE)) return fail("bad aligned tree");
        [[fallthrough]];
      case BLOCK_VERBATIM:
        if (!read_lengths(br, main_len, 0, NUM_CHARS) || !read_lengths(br, main_len, NUM_CHARS, MAIN_SIZE)) return false;
        if (!main.build(main_len, MAIN_SIZE)) return fail("bad main tree");
        if (!read_lengths(br, length_len, 0, LENGTH_SIZE)) return false;
        if (!length.build(length_len, LENGTH_SIZE)) return fail("bad length tree");
        return true;
      case BLOCK_UNCOMPRESSED: {
        // Drop to a 16-bit boundary: give back a fully buffered word, discard the partial one.
        br.ensure(16);
        if (br.left > 16) br.pos -= 2;
        br.buf = 0;
        br.left = 0;
        if (br.pos + 12 > br.end) return fail("truncated uncompressed block header");
        auto le32 = [&](u32 at) {
          return (u32)data[at] | ((u32)data[at + 1] << 8) | ((u32)data[at + 2] << 16) | ((u32)data[at + 3] << 24);
        };
        r0 = le32(br.pos);
        r1 = le32(br.pos + 4);
        r2 = le32(br.pos + 8);
        br.pos += 12;
        return true;
      }
      default:
        return fail("bad block type");
    }
  }

  // Produces frame_size bytes into out from the frame's input bytes [start, stop).
  bool frame(const u8* data, u32 start, u32 stop, u32 frame_size, Array<u8>& out) {
    BitReader br;
    br.init(data, start, stop);
    if (!header_read) {
      if (br.read(1)) return fail("Intel E8 translation is not used by XNA");
      header_read = true;
    }
    u32 frame_start = window_pos;
    i32 togo = (i32)frame_size;
    while (togo > 0) {
      if (block_remaining == 0 && !read_block_header(br, data)) return false;
      i32 this_run = (i32)min((u32)togo, block_remaining);
      togo -= this_run;
      block_remaining -= (u32)this_run;
      if (block_type == BLOCK_UNCOMPRESSED) {
        if (br.pos + (u32)this_run > br.end) return fail("truncated uncompressed block");
        for (i32 i = 0; i < this_run; ++i) {
          window[window_pos] = data[br.pos++];
          window_pos = (window_pos + 1) & (WINDOW_SIZE - 1);
        }
        continue;
      }
      while (this_run > 0) {
        i32 element = br.decode(main);
        if (element < 0) return fail("bad main symbol");
        if (element < (i32)NUM_CHARS) {
          window[window_pos] = (u8)element;
          window_pos = (window_pos + 1) & (WINDOW_SIZE - 1);
          --this_run;
          continue;
        }
        element -= NUM_CHARS;
        u32 match_length = (u32)element & NUM_PRIMARY_LENGTHS;
        if (match_length == NUM_PRIMARY_LENGTHS) {
          i32 footer = br.decode(length);
          if (footer < 0) return fail("bad length symbol");
          match_length += (u32)footer;
        }
        match_length += MIN_MATCH;
        u32 slot = (u32)element >> 3;
        u32 offset;
        if (slot > 2) {
          u32 extra = slot >= 36 ? 17 : extra_bits[slot];
          offset = position_base[slot] - 2;
          if (block_type == BLOCK_ALIGNED) {
            if (extra > 3) {
              offset += br.read(extra - 3) << 3;
              i32 a = br.decode(aligned);
              if (a < 0) return fail("bad aligned symbol");
              offset += (u32)a;
            } else if (extra == 3) {
              i32 a = br.decode(aligned);
              if (a < 0) return fail("bad aligned symbol");
              offset += (u32)a;
            } else if (extra > 0) {
              offset += br.read(extra);
            } else {
              offset = 1;
            }
          } else {
            offset = extra ? offset + br.read(extra) : 1;
          }
          r2 = r1;
          r1 = r0;
          r0 = offset;
        } else if (slot == 0) {
          offset = r0;
        } else if (slot == 1) {
          offset = r1;
          r1 = r0;
          r0 = offset;
        } else {
          offset = r2;
          r2 = r0;
          r0 = offset;
        }
        if (offset == 0 || offset > WINDOW_SIZE) return fail("bad match offset");
        for (u32 k = 0; k < match_length; ++k) {
          window[window_pos] = window[(window_pos - offset) & (WINDOW_SIZE - 1)];
          window_pos = (window_pos + 1) & (WINDOW_SIZE - 1);
        }
        this_run -= (i32)match_length;
      }
      // A match may run past the end of this run; it then uses up part of the rest of the block.
      if (this_run < 0) {
        if ((u32)-this_run > block_remaining) return fail("match runs past the block");
        block_remaining -= (u32)-this_run;
      }
    }
    // LZX matches never cross a frame boundary, so the window must be exactly one frame further on.
    if (((window_pos - frame_start) & (WINDOW_SIZE - 1)) != (frame_size & (WINDOW_SIZE - 1)))
      return fail("match crosses a frame boundary");
    for (u32 i = 0; i < frame_size; ++i) out.push(window[(frame_start + i) & (WINDOW_SIZE - 1)]);
    return true;
  }
};

}  // namespace

bool lzx_decompress_xnb(const u8* src, u32 size, u32 out_size, Array<u8>& out, String* error) {
  Lzx* lzx = new Lzx();  // 64 KB window: keep it off the stack
  out.clear();
  out.reserve(out_size);
  u32 pos = 0;
  bool ok = true;
  while (pos < size && out.size() < out_size) {
    if (pos + 2 > size) { ok = lzx->fail("truncated frame header"); break; }
    u32 hi = src[pos], lo = src[pos + 1];
    u32 block = (hi << 8) | lo, frame = 0x8000;
    pos += 2;
    if (hi == 0xFF) {
      if (pos + 3 > size) { ok = lzx->fail("truncated frame header"); break; }
      frame = (lo << 8) | src[pos];
      block = ((u32)src[pos + 1] << 8) | src[pos + 2];
      pos += 3;
    }
    if (block == 0 || frame == 0) break;
    if (pos + block > size) { ok = lzx->fail("frame runs past the end"); break; }
    if (!lzx->frame(src, pos, pos + block, frame, out)) { ok = false; break; }
    pos += block;
  }
  if (ok && out.size() != out_size) ok = lzx->fail("decompressed size mismatch");
  if (!ok && error) *error = String::format("LZX: %s", lzx->error ? lzx->error : "error");
  delete lzx;
  return ok;
}

}  // namespace snailsc
