#include "content/pack.h"

#include <string.h>

#include "codec/codec.h"

namespace brain {

namespace {
void push32(Array<u8>& b, u32 v) { for (int i = 0; i < 4; ++i) b.push((u8)(v >> (i * 8))); }
void push16(Array<u8>& b, u16 v) { b.push((u8)v); b.push((u8)(v >> 8)); }
u32 get32(const u8* p) { return (u32)p[0] | ((u32)p[1] << 8) | ((u32)p[2] << 16) | ((u32)p[3] << 24); }
u16 get16(const u8* p) { return (u16)(p[0] | (p[1] << 8)); }
}  // namespace

bool PackWriter::add(StrView path, u32 type, const u8* data, u32 size, String* collision_with) {
  u32 id = asset_id(path);
  if (u32* existing = by_id_.find(id)) {
    if (collision_with) *collision_with = entries_[*existing].path;
    return false;
  }
  Entry& e = entries_.push();
  e.id = id;
  e.type = type;
  e.path = path;
  e.raw_size = size;
  e.codec = PackCodec::Stored;
  if (size > 64) {
    lz4_compress(data, size, e.payload);
    if (e.payload.size() < size) e.codec = PackCodec::Lz4;
  }
  if (e.codec == PackCodec::Stored) {
    e.payload.clear();
    e.payload.resize(size);
    if (size) memcpy(e.payload.data(), data, size);
  }
  by_id_.set(id, entries_.size() - 1);
  return true;
}

void PackWriter::finish(Array<u8>& out) const {
  // Sort indices by id (insertion sort is fine for a few hundred entries).
  Array<u32> order;
  for (u32 i = 0; i < entries_.size(); ++i) {
    order.push(i);
    for (u32 k = order.size() - 1; k > 0 && entries_[order[k - 1]].id > entries_[order[k]].id; --k)
      swap(order[k - 1], order[k]);
  }
  u32 toc_off = PACK_HEADER_SIZE;
  u32 paths_off = toc_off + entries_.size() * PACK_TOC_ENTRY_SIZE;
  Array<u8> paths;
  for (u32 i : order) {
    const String& p = entries_[i].path;
    for (u32 k = 0; k < p.size(); ++k) paths.push((u8)p[k]);
    paths.push(0);
  }
  u32 data_off = (paths_off + paths.size() + 15) & ~15u;

  out.clear();
  out.reserve(data_off);
  push32(out, PACK_MAGIC);
  push16(out, PACK_VERSION);
  push16(out, 0);
  push32(out, entries_.size());
  push32(out, toc_off);
  push32(out, paths_off);
  u32 hash_pos = out.size();
  push32(out, 0);  // content hash, filled below
  push32(out, 0);
  push32(out, 0);

  u32 off = data_off;
  for (u32 i : order) {
    const Entry& e = entries_[i];
    push32(out, e.id);
    push32(out, e.type);
    push32(out, off);
    push32(out, e.payload.size());
    push32(out, e.raw_size);
    push16(out, (u16)e.codec);
    push16(out, 0);
    off = (off + e.payload.size() + 15) & ~15u;
  }
  for (u8 b : paths) out.push(b);
  while (out.size() < data_off) out.push(0);
  for (u32 i : order) {
    const Entry& e = entries_[i];
    for (u8 b : e.payload) out.push(b);
    while (out.size() & 15) out.push(0);
  }
  // Content hash: CRC-32 of everything after the header (TOC, paths, payloads).
  u32 h = crc32(out.data() + PACK_HEADER_SIZE, out.size() - PACK_HEADER_SIZE);
  for (int k = 0; k < 4; ++k) out[hash_pos + k] = (u8)(h >> (k * 8));
}

bool PackReader::open(const u8* data, u32 size, String* error) {
  auto fail = [error](const char* m) { if (error) *error = m; return false; };
  entries_.clear();
  if (size < PACK_HEADER_SIZE || get32(data) != PACK_MAGIC) return fail("not a pack file");
  if (get16(data + 4) != PACK_VERSION) return fail("unsupported pack version");
  u32 count = get32(data + 8), toc = get32(data + 12), paths = get32(data + 16);
  content_hash_ = get32(data + 20);
  if (toc != PACK_HEADER_SIZE || (u64)toc + (u64)count * PACK_TOC_ENTRY_SIZE > size || paths > size)
    return fail("pack table of contents out of range");
  if (crc32(data + PACK_HEADER_SIZE, size - PACK_HEADER_SIZE) != content_hash_) return fail("pack checksum mismatch");
  data_ = data;
  size_ = size;
  u32 path_pos = paths;
  for (u32 i = 0; i < count; ++i) {
    const u8* t = data + toc + i * PACK_TOC_ENTRY_SIZE;
    PackEntry e;
    e.id = get32(t);
    e.type = get32(t + 4);
    e.offset = get32(t + 8);
    e.size = get32(t + 12);
    e.raw_size = get32(t + 16);
    e.codec = (PackCodec)get16(t + 20);
    if ((u64)e.offset + e.size > size) return fail("pack entry out of range");
    if (i && e.id <= entries_.back().id) return fail("pack entries not sorted");
    u32 end = path_pos;
    while (end < size && data[end]) ++end;
    if (end >= size) return fail("pack paths out of range");
    e.path = StrView((const char*)data + path_pos, end - path_pos);
    path_pos = end + 1;
    entries_.push(e);
  }
  return true;
}

const PackEntry* PackReader::find(u32 id) const {
  u32 lo = 0, hi = entries_.size();
  while (lo < hi) {
    u32 mid = (lo + hi) / 2;
    if (entries_[mid].id == id) return &entries_[mid];
    if (entries_[mid].id < id) lo = mid + 1;
    else hi = mid;
  }
  return nullptr;
}

bool PackReader::read(const PackEntry& e, Array<u8>& out) const {
  out.resize(e.raw_size);
  if (e.codec == PackCodec::Stored) {
    if (e.size != e.raw_size) return false;
    if (e.size) memcpy(out.data(), data_ + e.offset, e.size);
    return true;
  }
  if (e.codec == PackCodec::Lz4) return lz4_decompress(data_ + e.offset, e.size, out.data(), e.raw_size);
  return false;
}

}  // namespace brain
