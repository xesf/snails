#include <stdlib.h>
#include <string.h>

#include "codec/codec.h"
#include "content/pack.h"
#include "core/file.h"
#include "data/record_io.h"
#include "test.h"

using namespace brain;

// Vectors generated with Python's zlib (filters 1, 3 and 4 in the RGBA image; palette + tRNS).
static const unsigned char kPngRgbaFiltered[] = {137,80,78,71,13,10,26,10,0,0,0,13,73,72,68,82,0,0,0,3,0,0,0,3,8,6,0,0,0,86,40,181,191,0,0,0,40,73,68,65,84,120,218,99,228,18,145,251,47,39,39,215,8,196,13,44,172,172,172,12,48,204,124,240,216,233,134,238,166,74,207,75,231,78,254,4,0,149,35,11,41,218,25,107,255,0,0,0,0,73,69,78,68,174,66,96,130};
static const unsigned char kPngPalette[] = {137,80,78,71,13,10,26,10,0,0,0,13,73,72,68,82,0,0,0,2,0,0,0,1,8,3,0,0,0,195,252,143,184,0,0,0,6,80,76,84,69,255,0,0,0,255,0,210,135,239,113,0,0,0,1,116,82,78,83,128,173,94,91,70,0,0,0,11,73,68,65,84,120,218,99,96,96,4,0,0,4,0,2,44,222,72,173,0,0,0,0,73,69,78,68,174,66,96,130};
static const unsigned char kZlibText[] = {120,218,11,201,72,85,40,44,205,76,206,86,72,42,202,47,207,83,72,203,175,80,200,42,205,45,40,86,200,47,75,45,82,40,1,74,231,36,86,85,42,164,228,167,235,41,132,140,42,30,85,60,170,120,84,241,168,226,81,197,195,75,49,3,35,19,51,11,43,27,59,7,39,23,55,15,47,31,191,128,160,144,176,136,168,152,184,132,164,148,180,140,172,156,188,130,162,146,178,138,170,154,186,134,166,150,182,142,174,158,190,129,161,145,177,137,169,153,185,133,165,149,181,141,173,157,189,131,163,147,179,139,171,155,187,135,167,151,183,143,175,159,127,64,96,80,112,72,104,88,120,68,100,84,116,76,108,92,124,66,98,82,114,74,106,90,122,70,102,86,118,78,110,94,126,65,97,81,113,73,105,89,121,69,101,85,117,77,109,93,125,67,99,83,115,75,107,91,123,71,103,87,119,79,111,95,255,132,137,147,38,79,153,58,109,250,140,153,179,102,207,153,59,111,254,130,133,139,22,47,89,186,108,249,138,149,171,86,175,89,187,110,253,134,141,155,54,111,217,186,109,251,142,157,187,118,239,217,187,111,255,129,131,135,14,31,57,122,236,248,137,147,167,78,159,57,123,238,252,133,139,151,46,95,185,122,237,250,141,155,183,110,223,185,123,239,254,131,135,143,30,63,121,250,236,249,139,151,175,94,191,121,251,238,253,135,143,159,62,127,249,250,237,251,143,159,191,126,255,249,251,239,63,0,115,233,5,198};
static const unsigned char kRgbaExpected[] = {10,20,30,255,40,50,60,128,70,80,90,0,15,25,35,255,45,55,65,128,75,85,95,0,200,210,220,255,5,6,7,8,250,251,252,253};

TEST(crc32_reference) {
  CHECK(crc32("123456789", 9) == 0xCBF43926u);
  CHECK(crc32("", 0) == 0);
}

static void lz4_round_trip(const u8* data, u32 n) {
  Array<u8> packed;
  lz4_compress(data, n, packed);
  Array<u8> back;
  back.resize(n);
  CHECK(lz4_decompress(packed.data(), packed.size(), back.data(), n));
  CHECK(n == 0 || memcmp(back.data(), data, n) == 0);
}

TEST(lz4_round_trips) {
  lz4_round_trip(nullptr, 0);
  const char* small = "abc";
  lz4_round_trip((const u8*)small, 3);
  Array<u8> rep, rnd;
  for (u32 i = 0; i < 100000; ++i) rep.push((u8)("snails"[i % 6]));
  srand(1234);
  for (u32 i = 0; i < 70000; ++i) rnd.push((u8)(rand() & 0xFF));
  lz4_round_trip(rep.data(), rep.size());
  lz4_round_trip(rnd.data(), rnd.size());
  Array<u8> packed;
  lz4_compress(rep.data(), rep.size(), packed);
  CHECK(packed.size() < rep.size() / 50);  // repetitive data compresses well
  Array<u8> out;
  out.resize(rep.size());
  CHECK(!lz4_decompress(packed.data(), packed.size() - 1, out.data(), out.size()));  // truncated
}

TEST(zlib_inflate_dynamic_huffman) {
  Array<u8> out;
  CHECK(zlib_inflate(kZlibText, sizeof kZlibText, out));
  CHECK(out.size() == 45 * 40 + 256);
  CHECK(memcmp(out.data(), "The quick brown fox", 19) == 0);
  CHECK(out[out.size() - 1] == 255 && out[45 * 40] == 0);
  u8 bad[sizeof kZlibText];
  memcpy(bad, kZlibText, sizeof bad);
  bad[sizeof bad - 1] ^= 1;  // Adler-32 mismatch
  CHECK(!zlib_inflate(bad, sizeof bad, out));
}

TEST(png_rgba_with_filters) {
  Image img;
  String err;
  CHECK(png_decode(kPngRgbaFiltered, sizeof kPngRgbaFiltered, img, &err));
  CHECK(img.width == 3 && img.height == 3);
  CHECK(img.rgba.size() == sizeof kRgbaExpected && memcmp(img.rgba.data(), kRgbaExpected, sizeof kRgbaExpected) == 0);
  premultiply_alpha(img);
  CHECK(img.rgba[4] == 40 * 128 / 255 && img.rgba[7] == 128);  // pixel (1,0)
  CHECK(img.rgba[8] == 0 && img.rgba[11] == 0);                 // fully transparent
}

TEST(png_palette_with_transparency) {
  Image img;
  CHECK(png_decode(kPngPalette, sizeof kPngPalette, img));
  const u8 expected[] = {255, 0, 0, 128, 0, 255, 0, 255};
  CHECK(img.width == 2 && img.height == 1 && memcmp(img.rgba.data(), expected, 8) == 0);
  u8 bad[sizeof kPngPalette];
  memcpy(bad, kPngPalette, sizeof bad);
  bad[20] ^= 1;  // corrupt IHDR -> CRC mismatch
  CHECK(!png_decode(bad, sizeof bad, img));
}

TEST(png_decodes_all_legacy_atlases) {
  Array<String> files;
  if (!dir_list_files(SNAILS_SOURCE_DIR "/assets/legacy/images", files)) {
    printf("  (skipped: assets/legacy not present)\n");
    return;
  }
  u32 n = 0;
  for (const String& f : files) {
    if (!f.view().ends_with(".png")) continue;
    Array<u8> bytes;
    Image img;
    String err;
    String path = String::format("%s/assets/legacy/images/%s", SNAILS_SOURCE_DIR, f.c_str());
    CHECK(file_read(path.c_str(), bytes));
    bool ok = png_decode(bytes.data(), bytes.size(), img, &err);
    if (!ok) printf("  %s: %s\n", f.c_str(), err.c_str());
    CHECK(ok);
    ++n;
  }
  CHECK(n == 38);
}

// --- REC1 and packs ------------------------------------------------------------------------------

TEST(rec1_round_trip_all_types) {
  Record root("Root");
  root.add("s", FieldValue::str("text"));
  root.add("s2", FieldValue::str("text"));  // deduplicated in the string table
  root.add("i", FieldValue::int32(-7));
  root.add("l", FieldValue::int64(1LL << 40));
  root.add("f", FieldValue::float32(0.87f));
  root.add("d", FieldValue::float64(0.1));
  root.add("b", FieldValue::boolean(true));
  root.add("c", FieldValue::character(0xE9));
  root.add("t", FieldValue::time_ticks(305000000));
  root.add("col", FieldValue::rgba(Color(1, 2, 3, 4)));
  root.add("v", FieldValue::vector2(Vector2(1.5f, -2.25f)));
  root.add("n", FieldValue());
  Record& a = root.add_child("A");
  a.add_child("A1").add("x", FieldValue::int32(1));
  a.add_child("A2");
  root.add_child("B").add("y", FieldValue::int32(2));

  Array<u8> bytes;
  rec1_encode(root, bytes);
  Record back;
  String err;
  CHECK(rec1_decode(bytes.data(), bytes.size(), back, &err));
  CHECK(back.fields.size() == root.fields.size());
  for (u32 i = 0; i < root.fields.size(); ++i) {
    CHECK(back.fields[i].name == root.fields[i].name.view());
    CHECK(back.fields[i].value.type == root.fields[i].value.type);
    CHECK(legacy::to_string(back.fields[i].value) == legacy::to_string(root.fields[i].value).view());
  }
  CHECK(back.children.size() == 2 && back.children[0].children.size() == 2);
  CHECK(back.children[0].children[0].get_int("x") == 1);
  CHECK(back.children[1].name == "B" && back.children[1].get_int("y") == 2);
  CHECK(!rec1_decode(bytes.data(), bytes.size() - 1, back));  // size mismatch is rejected
}

TEST(pack_round_trip) {
  PackWriter w;
  Array<u8> big;
  for (u32 i = 0; i < 5000; ++i) big.push((u8)(i % 7));
  CHECK(w.add("images/Stage-Objects", ASSET_TEX1, big.data(), big.size()));
  CHECK(w.add("stages/levels", ASSET_REC1, (const u8*)"tiny", 4));
  String other;
  CHECK(!w.add("Images\\stage-objects", ASSET_TEX1, big.data(), big.size(), &other));  // same normalized id
  CHECK(other == "images/Stage-Objects");
  Array<u8> bytes;
  w.finish(bytes);
  PackReader r;
  String err;
  CHECK(r.open(bytes.data(), bytes.size(), &err));
  CHECK(r.count() == 2);
  const PackEntry* e = r.find(StrView("IMAGES/stage-objects"));
  CHECK(e && e->codec == PackCodec::Lz4 && e->size < big.size() && (e->offset & 15) == 0);
  Array<u8> out;
  CHECK(e && r.read(*e, out) && out.size() == big.size() && memcmp(out.data(), big.data(), big.size()) == 0);
  const PackEntry* t = r.find(StrView("stages/levels"));
  CHECK(t && t->codec == PackCodec::Stored && r.read(*t, out) && memcmp(out.data(), "tiny", 4) == 0);
  bytes[bytes.size() - 1] ^= 1;
  CHECK(!r.open(bytes.data(), bytes.size()));  // checksum catches corruption
}

// --- Audio ---------------------------------------------------------------------------------------

#include <math.h>

#include "codec/audio.h"

static PcmAudio make_tone(u32 rate, u32 channels, u32 frames) {
  PcmAudio a;
  a.sample_rate = rate;
  a.channels = channels;
  a.samples.resize(frames * channels);
  for (u32 i = 0; i < frames; ++i)
    for (u32 c = 0; c < channels; ++c)
      a.samples[i * channels + c] = (i16)(12000 * sin(i * (0.031 + 0.013 * c)) + 3000 * sin(i * 0.4));
  return a;
}

TEST(wav_round_trip) {
  PcmAudio a = make_tone(22050, 2, 1000);
  Array<u8> bytes;
  wav_encode(a, bytes);
  PcmAudio b;
  CHECK(wav_decode(bytes.data(), bytes.size(), b));
  CHECK(b.sample_rate == 22050 && b.channels == 2 && b.frames() == 1000);
  CHECK(memcmp(a.samples.data(), b.samples.data(), a.samples.size() * 2) == 0);
}

TEST(qoa_round_trip_quality) {
  // Not a multiple of the frame (5120) or slice (20) length, to cover the short tails.
  PcmAudio a = make_tone(44100, 2, 5120 * 2 + 77);
  Array<u8> q;
  qoa_encode(a, q);
  // Size: 8 header + per frame (8 + 16 per channel) + 8 bytes per 20 samples per channel.
  u32 slices = 256 + 256 + 4;
  CHECK(q.size() == 8 + 3 * (8 + 32) + slices * 2 * 8);
  PcmAudio b;
  String err;
  CHECK(qoa_decode(q.data(), q.size(), b, &err));
  CHECK(b.sample_rate == 44100 && b.channels == 2 && b.frames() == a.frames());
  CHECK(pcm_snr_db(a, b) > 30.0);
  CHECK(!qoa_decode(q.data(), q.size() - 1, b));  // truncated
}

TEST(png_encode_round_trip) {
  Image img;
  img.width = 300;  // > 65535 bytes of scanlines: several stored blocks
  img.height = 60;
  img.rgba.resize(img.width * img.height * 4);
  for (u32 i = 0; i < img.rgba.size(); ++i) img.rgba[i] = (u8)(i * 7 + (i >> 9));
  Array<u8> png;
  png_encode(img, png);
  Image back;
  String err;
  CHECK(png_decode(png.data(), png.size(), back, &err));
  CHECK(back.width == 300 && back.height == 60);
  CHECK(back.rgba.size() == img.rgba.size() && memcmp(back.rgba.data(), img.rgba.data(), img.rgba.size()) == 0);
}
