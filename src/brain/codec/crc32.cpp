#include "codec/codec.h"

namespace brain {

static u32 g_table[256];
static bool g_table_ready = false;

static void build_table() {
  for (u32 i = 0; i < 256; ++i) {
    u32 c = i;
    for (int k = 0; k < 8; ++k) c = (c & 1) ? 0xEDB88320u ^ (c >> 1) : c >> 1;
    g_table[i] = c;
  }
  g_table_ready = true;
}

u32 crc32(const void* data, u32 size, u32 crc) {
  if (!g_table_ready) build_table();
  const u8* p = (const u8*)data;
  crc = ~crc;
  for (u32 i = 0; i < size; ++i) crc = g_table[(crc ^ p[i]) & 0xFF] ^ (crc >> 8);
  return ~crc;
}

}  // namespace brain
