// snailsc: the Snails content compiler (docs/PLAN.md section 5.3).
//
//   snailsc import-legacy <legacy-dir> <src-dir>  legacy XML data -> typed record JSON (verified);
//                                                images and shaders are copied unchanged
//   snailsc import-fonts <xnb-dir> <src-dir>      compiled XNA SpriteFonts -> PNG atlas + record
//   snailsc build <src-dir> <out-dir>             sources -> .spk packs (verified)
//   snailsc verify <src-dir>                      references, collisions, translations, levels sync
//   snailsc convert <in> <out>                    between .xdf/.xml (legacy XML), .bdf and .json
//   snailsc dump <file> [asset-path]              print a data file, or a pack's contents
//   snailsc xnb-sound <in.xnb> <out.wav>          recover the PCM of a compiled XNA SoundEffect

#include <stdio.h>
#include <string.h>

#include "codec/audio.h"
#include "codec/codec.h"
#include "content/pack.h"
#include "core/file.h"
#include "core/log.h"
#include "data/record_io.h"
#include "data/schemas.h"
#include "legacy_import.h"
#include "verify.h"
#include "xnb.h"

using namespace brain;
using namespace snailsc;

namespace {

// Legacy files that are DataFile XML (XmlDataFileReader input).
const char* const kLegacyDataExts[] = {
    ".xdf", ".ss", ".sd", ".fnt", ".fntProj", ".tut", ".scrConfig", ".saSol", ".customStage", ".customstage",
};
// Legacy files copied unchanged into the sources.
const char* const kCopyExts[] = {".png", ".fx"};
// Legacy files handled by later importers.
const char* const kDeferredExts[] = {".mp3", ".ogg", ".spritefont"};
// Editor-only sources, never packed.
const char* const kEditorOnlyExts[] = {".fntProj.json", ".saSol.json"};

bool has_ext(StrView path, const char* const* exts, size_t n) {
  for (size_t i = 0; i < n; ++i)
    if (path.ends_with(exts[i])) return true;
  return false;
}

String parent_dir(StrView path) {
  for (u32 i = path.len; i > 0; --i)
    if (path[i - 1] == '/') return String(path.ptr, i - 1);
  return String(".");
}

bool write_file(const String& path, const void* data, u32 size) {
  return dir_create_all(parent_dir(path).c_str()) && file_write_atomic(path.c_str(), data, size);
}

bool load_record_file(const char* path, Record& out, String& err) {
  Array<u8> bytes;
  if (!file_read(path, bytes)) { err = "cannot read file"; return false; }
  StrView p(path);
  if (p.ends_with(".bdf")) return record_load_bdf(bytes.data(), bytes.size(), out, &err);
  String text = text_to_utf8(bytes.data(), bytes.size());
  if (p.ends_with(".json")) {
    JsonValue v;
    JsonParseResult r = json_parse(text, v);
    if (!r.ok) { err = r.error; return false; }
    if (p.ends_with(".stage.json")) return snails::stage_from_json(v, out, &err);
    if (p.ends_with(".loc.json")) return snails::loc_from_json(v, out, &err);
    return record_from_json(v, out, &err);
  }
  return record_load_xml_text(text, out, &err);
}

// Strips the legacy extension: "stages/ThemeA/ThemeA_01.xdf" -> "stages/ThemeA/ThemeA_01".
String strip_ext(StrView rel) {
  for (u32 i = rel.len; i > 0; --i) {
    if (rel[i - 1] == '/') break;
    if (rel[i - 1] == '.') return String(rel.ptr, i - 1);
  }
  return String(rel);
}

// Writes a typed legacy record in its source format: a dedicated schema when there is one
// (Stage -> .stage.json, localization -> .loc.json), record JSON otherwise. Returns the path written.
bool write_source(const char* out_dir, StrView rel, const Record& rec, String& dst, String& err) {
  JsonValue v;
  bool ok;
  if (rec.name == StrView("Stage")) {
    dst = String::format("%s/%s.stage.json", out_dir, strip_ext(rel).c_str());
    ok = snails::stage_to_json(rec, v, &err);
  } else if (rec.name == StrView("localization")) {
    dst = String::format("%s/%s.loc.json", out_dir, strip_ext(rel).c_str());
    ok = snails::loc_to_json(rec, v, &err);
  } else {
    dst = String::format("%s/%.*s.json", out_dir, (int)rel.len, rel.ptr);
    ok = record_to_json(rec, v, &err);
  }
  if (!ok) return false;
  String text;
  json_write(v, text);
  if (!write_file(dst, text.c_str(), text.size())) { err = "cannot write file"; return false; }
  return true;
}

bool write_json(const String& path, const Record& rec, String& err) {
  JsonValue v;
  if (!record_to_json(rec, v, &err)) return false;
  String text;
  json_write(v, text);
  if (!write_file(path, text.c_str(), text.size())) { err = "cannot write file"; return false; }
  return true;
}

// Exact structural equality, used to verify binary encodings.
bool records_identical(const Record& a, const Record& b) {
  if (a.name != b.name.view() || a.fields.size() != b.fields.size() || a.children.size() != b.children.size())
    return false;
  for (u32 i = 0; i < a.fields.size(); ++i) {
    const FieldValue &x = a.fields[i].value, &y = b.fields[i].value;
    if (a.fields[i].name != b.fields[i].name.view()) return false;
    bool same_kind = x.type == y.type;
    if (!same_kind || legacy::to_string(x) != legacy::to_string(y).view()) return false;
  }
  for (u32 i = 0; i < a.children.size(); ++i)
    if (!records_identical(a.children[i], b.children[i])) return false;
  return true;
}

// -----------------------------------------------------------------------------------------------

int cmd_import_legacy(const char* in_dir, const char* out_dir) {
  Array<String> files;
  if (!dir_list_files(in_dir, files)) {
    BRAIN_LOG_ERROR("cannot list %s", in_dir);
    return 1;
  }
  TypingStats stats;
  u32 imported = 0, copied = 0, failed = 0, deferred = 0, ignored = 0, stages = 0, locs = 0;
  for (const String& rel : files) {
    String src = String::format("%s/%s", in_dir, rel.c_str());
    if (has_ext(rel, kCopyExts, countof(kCopyExts))) {
      Array<u8> bytes;
      if (!file_read(src.c_str(), bytes) ||
          !write_file(String::format("%s/%s", out_dir, rel.c_str()), bytes.data(), bytes.size())) {
        BRAIN_LOG_ERROR("%s: copy failed", rel.c_str());
        ++failed;
      } else {
        ++copied;
      }
      continue;
    }
    if (!has_ext(rel, kLegacyDataExts, countof(kLegacyDataExts))) {
      if (has_ext(rel, kDeferredExts, countof(kDeferredExts))) ++deferred;
      else ++ignored;
      continue;
    }
    String dst;
    String err;

    Record original;
    if (!load_record_file(src.c_str(), original, err)) {
      BRAIN_LOG_ERROR("%s: %s", rel.c_str(), err.c_str());
      ++failed;
      continue;
    }
    Record typed = original;
    legacy_type_record(typed, stats);
    if (!write_source(out_dir, rel, typed, dst, err)) {
      BRAIN_LOG_ERROR("%s: %s", rel.c_str(), err.c_str());
      ++failed;
      continue;
    }
    if (dst.view().ends_with(".stage.json")) ++stages;
    else if (dst.view().ends_with(".loc.json")) ++locs;
    // Verify: read the JSON back and check every value the game reads is unchanged.
    Record reread;
    String where;
    if (!load_record_file(dst.c_str(), reread, err)) {
      BRAIN_LOG_ERROR("%s: re-reading output failed: %s", rel.c_str(), err.c_str());
      ++failed;
    } else if (!legacy_records_equivalent(original, reread, where)) {
      BRAIN_LOG_ERROR("%s: round trip changed a value: %s", rel.c_str(), where.c_str());
      ++failed;
    } else {
      ++imported;
    }
  }
  printf("import-legacy: %u data files imported and verified (%u stages, %u languages), %u files copied, %u failed\n",
         imported, stages, locs, copied, failed);
  printf("  fields: %u typed, %u kept as text, %u not read by name in the C# code (kept as text)\n",
         stats.typed, stats.kept_string, stats.unknown_field);
  printf("  %u audio/sprite-font files left for the asset importers, %u other files ignored\n", deferred, ignored);
  return failed ? 1 : 0;
}

// Pack group: one pack per theme (stage, art and sound content for that theme), "custom" for user
// stages, "core" for everything else (docs/PLAN.md 5.2).
String pack_group(StrView rel) {
  static const char* const themes[] = {"ThemeA", "ThemeB", "ThemeC", "ThemeD"};
  u32 start = 0;
  for (u32 i = 0; i <= rel.len; ++i) {
    if (i == rel.len || rel[i] == '/') {
      StrView seg = rel.sub(start, i - start);
      for (const char* t : themes)
        if (seg.equals_nocase(t) || (seg.starts_with(t) && seg.len > 6 && seg[6] == '_')) {
          String g("theme");
          g.push(t[5]);
          return g;
        }
      if (seg.equals_nocase("Custom")) return String("custom");
      if (start == 0 && seg == "musics") return String("music");
      start = i + 1;
    }
  }
  return String("core");
}

struct Group {
  String name;
  PackWriter writer;
};

int cmd_build(const char* src_dir, const char* out_dir) {
  Array<String> files;
  if (!dir_list_files(src_dir, files)) {
    BRAIN_LOG_ERROR("cannot list %s", src_dir);
    return 1;
  }
  Array<Group> groups;
  u32 records = 0, textures = 0, sounds = 0, skipped = 0, failed = 0;
  f64 min_snr = 1e9;
  String min_snr_path;
  for (const String& rel : files) {
    bool is_record = rel.view().ends_with(".json") && !has_ext(rel, kEditorOnlyExts, countof(kEditorOnlyExts));
    bool is_texture = rel.view().ends_with(".png");
    bool is_audio = rel.view().ends_with(".wav");
    if (!is_record && !is_texture && !is_audio) { ++skipped; continue; }

    String src = String::format("%s/%s", src_dir, rel.c_str());
    String err;
    Array<u8> payload;
    u32 type;
    if (is_record) {
      Record rec;
      if (!load_record_file(src.c_str(), rec, err)) {
        BRAIN_LOG_ERROR("%s: %s", rel.c_str(), err.c_str());
        ++failed;
        continue;
      }
      rec1_encode(rec, payload);
      Record check;
      if (!rec1_decode(payload.data(), payload.size(), check, &err) || !records_identical(rec, check)) {
        BRAIN_LOG_ERROR("%s: REC1 encoding does not round-trip %s", rel.c_str(), err.c_str());
        ++failed;
        continue;
      }
      type = ASSET_REC1;
      ++records;
    } else if (is_audio) {
      Array<u8> bytes;
      PcmAudio pcm;
      if (!file_read(src.c_str(), bytes) || !wav_decode(bytes.data(), bytes.size(), pcm, &err) ||
          pcm.channels == 0 || pcm.channels > QOA_MAX_CHANNELS || pcm.frames() == 0) {
        BRAIN_LOG_ERROR("%s: %s", rel.c_str(), err.empty() ? "unusable audio" : err.c_str());
        ++failed;
        continue;
      }
      bool music = rel.view().starts_with("musics/");
      Array<u8> data;
      if (music) {
        qoa_encode(pcm, data);
        PcmAudio check;
        if (!qoa_decode(data.data(), data.size(), check, &err) || check.samples.size() != pcm.samples.size()) {
          BRAIN_LOG_ERROR("%s: QOA round trip failed %s", rel.c_str(), err.c_str());
          ++failed;
          continue;
        }
        f64 snr = pcm_snr_db(pcm, check);
        if (snr < min_snr) { min_snr = snr; min_snr_path = rel; }
      } else {
        for (i16 smp : pcm.samples) { data.push((u8)smp); data.push((u8)((u16)smp >> 8)); }
      }
      u32 frames = pcm.frames();
      u8 hdr[AUDIO_HEADER_SIZE] = {(u8)pcm.sample_rate, (u8)(pcm.sample_rate >> 8), (u8)(pcm.sample_rate >> 16),
                                   (u8)(pcm.sample_rate >> 24), (u8)pcm.channels, (u8)(music ? 1 : 0),
                                   (u8)(music ? AudioCodec::Qoa : AudioCodec::Pcm16), 0,
                                   (u8)frames, (u8)(frames >> 8), (u8)(frames >> 16), (u8)(frames >> 24)};
      for (u8 b : hdr) payload.push(b);
      for (u8 b : data) payload.push(b);
      type = music ? ASSET_MUS1 : ASSET_SND1;
      ++sounds;
    } else {
      Array<u8> bytes;
      Image img;
      if (!file_read(src.c_str(), bytes) || !png_decode(bytes.data(), bytes.size(), img, &err)) {
        BRAIN_LOG_ERROR("%s: %s", rel.c_str(), err.empty() ? "cannot read" : err.c_str());
        ++failed;
        continue;
      }
      if (img.width > 0xFFFF || img.height > 0xFFFF) {
        BRAIN_LOG_ERROR("%s: texture too large", rel.c_str());
        ++failed;
        continue;
      }
      premultiply_alpha(img);
      u8 hdr[TEX1_HEADER_SIZE] = {(u8)img.width, (u8)(img.width >> 8), (u8)img.height, (u8)(img.height >> 8),
                                  (u8)TexFormat::Rgba8Premultiplied, (u8)TexAddress::Clamp, (u8)TexFilter::Linear, 0};
      for (u8 b : hdr) payload.push(b);
      for (u8 b : img.rgba) payload.push(b);
      type = ASSET_TEX1;
      ++textures;
    }

    String group = pack_group(rel);
    Group* g = nullptr;
    for (Group& x : groups)
      if (x.name == group.view()) g = &x;
    if (!g) {
      g = &groups.push();
      g->name = group;
    }
    String path = asset_path_of(rel);
    String other;
    if (!g->writer.add(path, type, payload.data(), payload.size(), &other)) {
      BRAIN_LOG_ERROR("%s: asset id collides with '%s' in pack '%s'", rel.c_str(), other.c_str(), group.c_str());
      ++failed;
    }
  }
  if (failed) {
    printf("build: %u failed, no packs written\n", failed);
    return 1;
  }
  for (Group& g : groups) {
    Array<u8> bytes;
    g.writer.finish(bytes);
    String out = String::format("%s/%s.spk", out_dir, g.name.c_str());
    if (!write_file(out, bytes.data(), bytes.size())) {
      BRAIN_LOG_ERROR("cannot write %s", out.c_str());
      return 1;
    }
    // Verify every entry decompresses.
    PackReader reader;
    String err;
    if (!reader.open(bytes.data(), bytes.size(), &err)) {
      BRAIN_LOG_ERROR("%s: %s", out.c_str(), err.c_str());
      return 1;
    }
    Array<u8> tmp;
    for (u32 i = 0; i < reader.count(); ++i)
      if (!reader.read(reader.entry(i), tmp)) {
        BRAIN_LOG_ERROR("%s: entry %.*s does not decompress", out.c_str(), (int)reader.entry(i).path.len,
                        reader.entry(i).path.ptr);
        return 1;
      }
    printf("  %-10s %4u assets  %8.1f KB\n", g.name.c_str(), g.writer.count(), bytes.size() / 1024.0);
  }
  printf("build: %u records, %u textures, %u sounds in %u packs (%u source files not packed)\n", records,
         textures, sounds, groups.size(), skipped);
  if (!min_snr_path.empty()) printf("  music: lowest QOA signal-to-noise %.1f dB (%s)\n", min_snr, min_snr_path.c_str());
  return 0;
}

int cmd_convert(const char* in, const char* out) {
  Record rec;
  String err;
  if (!load_record_file(in, rec, err)) {
    BRAIN_LOG_ERROR("%s: %s", in, err.c_str());
    return 1;
  }
  StrView o(out);
  if (o.ends_with(".json")) {
    if (!write_json(String(out), rec, err)) { BRAIN_LOG_ERROR("%s: %s", out, err.c_str()); return 1; }
    return 0;
  }
  if (o.ends_with(".bdf")) {
    Array<u8> bytes;
    record_save_bdf(rec, bytes);
    if (!file_write_atomic(out, bytes.data(), bytes.size())) { BRAIN_LOG_ERROR("cannot write %s", out); return 1; }
    return 0;
  }
  BRAIN_LOG_ERROR("convert: output must be .json or .bdf (legacy XML is read-only)");
  return 1;
}

int print_record(const Record& rec) {
  JsonValue v;
  String err;
  if (!record_to_json(rec, v, &err)) { BRAIN_LOG_ERROR("%s", err.c_str()); return 1; }
  String text;
  json_write(v, text);
  fwrite(text.c_str(), 1, text.size(), stdout);
  return 0;
}

const char* type_name(u32 type, char buf[5]) {
  for (int i = 0; i < 4; ++i) buf[i] = (char)(type >> (i * 8));
  buf[4] = 0;
  return buf;
}

int cmd_dump_pack(const char* path, const char* asset) {
  Array<u8> bytes;
  PackReader reader;
  String err;
  if (!file_read(path, bytes) || !reader.open(bytes.data(), bytes.size(), &err)) {
    BRAIN_LOG_ERROR("%s: %s", path, err.empty() ? "cannot read" : err.c_str());
    return 1;
  }
  char tn[5];
  if (!asset) {
    printf("%s: %u assets, content hash %08x\n", path, reader.count(), reader.content_hash());
    for (u32 i = 0; i < reader.count(); ++i) {
      const PackEntry& e = reader.entry(i);
      printf("  %08x %s %8u -> %8u %s  %.*s\n", e.id, type_name(e.type, tn), e.size, e.raw_size,
             e.codec == PackCodec::Lz4 ? "lz4" : "   ", (int)e.path.len, e.path.ptr);
    }
    return 0;
  }
  const PackEntry* e = reader.find(StrView(asset));
  Array<u8> payload;
  if (!e || !reader.read(*e, payload)) {
    BRAIN_LOG_ERROR("%s: no asset '%s'", path, asset);
    return 1;
  }
  if (e->type == ASSET_REC1) {
    Record rec;
    if (!rec1_decode(payload.data(), payload.size(), rec, &err)) { BRAIN_LOG_ERROR("%s", err.c_str()); return 1; }
    return print_record(rec);
  }
  if (e->type == ASSET_SND1 || e->type == ASSET_MUS1) {
    u32 rate = payload[0] | (payload[1] << 8) | (payload[2] << 16) | ((u32)payload[3] << 24);
    u32 frames = payload[8] | (payload[9] << 8) | (payload[10] << 16) | ((u32)payload[11] << 24);
    printf("%s %u Hz, %u channels, %.2f s, %s\n", e->type == ASSET_MUS1 ? "music" : "sound", rate, payload[4],
           rate ? (f64)frames / rate : 0.0, payload[6] == (u8)AudioCodec::Qoa ? "QOA" : "PCM16");
    return 0;
  }
  if (e->type == ASSET_TEX1) {
    printf("texture %ux%u format %u\n", payload[0] | (payload[1] << 8), payload[2] | (payload[3] << 8), payload[4]);
    return 0;
  }
  printf("asset type %s, %u bytes\n", type_name(e->type, tn), payload.size());
  return 0;
}

int cmd_dump(const char* path, const char* asset) {
  if (StrView(path).ends_with(".spk")) return cmd_dump_pack(path, asset);
  if (StrView(path).ends_with(".png")) {
    Array<u8> bytes;
    Image img;
    String err;
    if (!file_read(path, bytes) || !png_decode(bytes.data(), bytes.size(), img, &err)) {
      BRAIN_LOG_ERROR("%s: %s", path, err.empty() ? "cannot read" : err.c_str());
      return 1;
    }
    printf("%ux%u rgba-crc32 %08x\n", img.width, img.height, crc32(img.rgba.data(), img.rgba.size()));
    return 0;
  }
  Record rec;
  String err;
  if (!load_record_file(path, rec, err)) {
    BRAIN_LOG_ERROR("%s: %s", path, err.c_str());
    return 1;
  }
  return print_record(rec);
}

// Compiled XNA SoundEffect (.xnb, uncompressed): header, type readers, then
// u32 formatSize | WAVEFORMATEX | u32 dataSize | PCM data | loop start | loop length | duration.
int cmd_xnb_sound(const char* in, const char* out) {
  Array<u8> b;
  if (!file_read(in, b)) { BRAIN_LOG_ERROR("cannot read %s", in); return 1; }
  u32 pos = 0;
  auto need = [&](u32 n) { return pos + n <= b.size(); };
  auto u32le = [&]() { u32 v = (u32)b[pos] | ((u32)b[pos + 1] << 8) | ((u32)b[pos + 2] << 16) | ((u32)b[pos + 3] << 24); pos += 4; return v; };
  auto v7 = [&]() { u32 v = 0, sh = 0; while (need(1)) { u8 c = b[pos++]; v |= (u32)(c & 0x7F) << sh; sh += 7; if (!(c & 0x80) || sh > 28) break; } return v; };
  if (!need(10) || memcmp(b.data(), "XNB", 3) != 0) { BRAIN_LOG_ERROR("%s: not an XNB file", in); return 1; }
  if (b[5] & 0x80) { BRAIN_LOG_ERROR("%s: compressed XNB files are not supported here", in); return 1; }
  pos = 10;
  u32 readers = v7();
  bool is_sound = false;
  for (u32 i = 0; i < readers; ++i) {
    u32 len = v7();
    if (!need(len + 4)) { BRAIN_LOG_ERROR("%s: truncated", in); return 1; }
    if (StrView((const char*)b.data() + pos, len).starts_with("Microsoft.Xna.Framework.Content.SoundEffectReader")) is_sound = true;
    pos += len + 4;
  }
  v7();  // shared resources
  v7();  // reader index of the primary object
  if (!is_sound || !need(4)) { BRAIN_LOG_ERROR("%s: not a SoundEffect", in); return 1; }
  u32 fmt_size = u32le();
  if (fmt_size < 16 || !need(fmt_size + 4)) { BRAIN_LOG_ERROR("%s: bad format block", in); return 1; }
  const u8* fmt = b.data() + pos;
  u16 tag = (u16)(fmt[0] | (fmt[1] << 8)), channels = (u16)(fmt[2] | (fmt[3] << 8)), bits = (u16)(fmt[14] | (fmt[15] << 8));
  u32 rate = (u32)fmt[4] | ((u32)fmt[5] << 8) | ((u32)fmt[6] << 16) | ((u32)fmt[7] << 24);
  pos += fmt_size;
  u32 data_size = u32le();
  if (tag != 1 || bits != 16 || channels == 0 || !need(data_size)) { BRAIN_LOG_ERROR("%s: only 16-bit PCM is supported", in); return 1; }
  PcmAudio pcm;
  pcm.sample_rate = rate;
  pcm.channels = channels;
  pcm.samples.resize(data_size / 2);
  for (u32 i = 0; i < pcm.samples.size(); ++i) pcm.samples[i] = (i16)(b[pos + i * 2] | (b[pos + i * 2 + 1] << 8));
  Array<u8> wav;
  wav_encode(pcm, wav);
  if (!write_file(String(out), wav.data(), wav.size())) { BRAIN_LOG_ERROR("cannot write %s", out); return 1; }
  printf("%s: %u Hz, %u channels, %u frames\n", out, rate, channels, pcm.frames());
  return 0;
}

// Encodes a WAV to a standalone .qoa file and decodes it back (for listening tests and for checking
// the codec against other QOA decoders).
int cmd_qoa(const char* in, const char* out) {
  Array<u8> bytes;
  PcmAudio pcm, back;
  String err;
  if (!file_read(in, bytes) || !wav_decode(bytes.data(), bytes.size(), pcm, &err)) {
    BRAIN_LOG_ERROR("%s: %s", in, err.empty() ? "cannot read" : err.c_str());
    return 1;
  }
  Array<u8> qoa;
  qoa_encode(pcm, qoa);
  if (!qoa_decode(qoa.data(), qoa.size(), back, &err)) { BRAIN_LOG_ERROR("%s", err.c_str()); return 1; }
  if (StrView(out).ends_with(".wav")) wav_encode(back, qoa);  // write the decoded result instead
  if (!write_file(String(out), qoa.data(), qoa.size())) { BRAIN_LOG_ERROR("cannot write %s", out); return 1; }
  printf("%s: %u Hz, %u ch, %u frames, SNR %.1f dB\n", out, pcm.sample_rate, pcm.channels, pcm.frames(),
         pcm_snr_db(pcm, back));
  return 0;
}

// Checks the XNB reader and the premultiply rule: decodes a compiled Texture2D and compares it with
// the source PNG after premultiply_alpha. Prints the number of differing channels.
int cmd_xnb_compare(const char* xnb_path, const char* png_path) {
  Array<u8> xb, pb;
  XnbFile xnb;
  XnbTexture tex;
  Image img;
  String err;
  if (!file_read(xnb_path, xb) || !xnb_read(xb.data(), xb.size(), xnb, &err) || !xnb_texture(xnb, tex, &err)) {
    BRAIN_LOG_ERROR("%s: %s", xnb_path, err.empty() ? "cannot read" : err.c_str());
    return 1;
  }
  if (!file_read(png_path, pb) || !png_decode(pb.data(), pb.size(), img, &err)) {
    BRAIN_LOG_ERROR("%s: %s", png_path, err.empty() ? "cannot read" : err.c_str());
    return 1;
  }
  if (img.width != tex.width || img.height != tex.height) {
    printf("%s: size differs (%ux%u vs %ux%u)\n", png_path, tex.width, tex.height, img.width, img.height);
    return 1;
  }
  premultiply_alpha(img);
  u32 diff = 0, maxd = 0;
  for (u32 i = 0; i < img.rgba.size(); ++i) {
    u32 d = img.rgba[i] > tex.rgba[i] ? img.rgba[i] - tex.rgba[i] : tex.rgba[i] - img.rgba[i];
    if (d) ++diff;
    if (d > maxd) maxd = d;
  }
  printf("%s: format %d, %u of %u channels differ (max %u)\n", png_path, tex.format, diff, img.rgba.size(), maxd);
  return diff ? 1 : 0;
}

// Bakes compiled XNA SpriteFonts (decision 2: keep the same fonts) into source assets under <src-dir>:
//   fonts/<name>-texture.png      glyph atlas, straight alpha
//   fonts/<name>.spritefont.json  record: SpriteFont { texture, lineSpacing, spacing, defaultCharacter }
//                                 with one Glyph child per character (glyph rect, cropping, kerning)
int cmd_import_fonts(const char* xnb_dir, const char* out_dir) {
  Array<String> files;
  if (!dir_list_files(xnb_dir, files)) { BRAIN_LOG_ERROR("cannot list %s", xnb_dir); return 1; }
  u32 baked = 0, failed = 0;
  for (const String& rel : files) {
    if (!rel.view().ends_with(".xnb")) continue;
    String src = String::format("%s/%s", xnb_dir, rel.c_str());
    String name = String::format("fonts/%s", asset_path_of(rel).c_str());  // content path, as the game loads it
    Array<u8> bytes;
    XnbFile xnb;
    XnbSpriteFont font;
    String err;
    if (!file_read(src.c_str(), bytes) || !xnb_read(bytes.data(), bytes.size(), xnb, &err)) {
      BRAIN_LOG_ERROR("%s: %s", rel.c_str(), err.empty() ? "cannot read" : err.c_str());
      ++failed;
      continue;
    }
    if (!xnb_sprite_font(xnb, font, &err)) {
      if (err == "not a SpriteFont") continue;  // TextFont data or other content in the folder
      BRAIN_LOG_ERROR("%s: %s", rel.c_str(), err.c_str());
      ++failed;
      continue;
    }
    // XNA font textures are premultiplied white glyphs: r = g = b = a. Undo that exactly.
    Image img;
    img.width = font.texture.width;
    img.height = font.texture.height;
    img.rgba = font.texture.rgba;
    bool white = true;
    for (u32 i = 0; i < img.rgba.size(); i += 4) {
      u8* px = &img.rgba[i];
      if (px[0] != px[3] || px[1] != px[3] || px[2] != px[3]) white = false;
      px[0] = px[1] = px[2] = 255;
    }
    if (!white) {
      BRAIN_LOG_ERROR("%s: font texture is not premultiplied white; cannot restore straight alpha exactly", rel.c_str());
      ++failed;
      continue;
    }
    Array<u8> png;
    png_encode(img, png);
    String tex_path = String::format("%s-texture", name.c_str());
    if (!write_file(String::format("%s/%s.png", out_dir, tex_path.c_str()), png.data(), png.size())) {
      BRAIN_LOG_ERROR("%s: cannot write texture", rel.c_str());
      ++failed;
      continue;
    }
    Record rec("SpriteFont");
    rec.add("texture", FieldValue::str(tex_path));
    rec.add("lineSpacing", FieldValue::int32(font.line_spacing));
    rec.add("spacing", FieldValue::float64(font.spacing));
    if (font.has_default_char) rec.add("defaultCharacter", FieldValue::character(font.default_char));
    for (u32 i = 0; i < font.characters.size(); ++i) {
      Record& g = rec.add_child("Glyph");
      g.add("char", FieldValue::character(font.characters[i]));
      const Rectangle& gr = font.glyphs[i];
      const Rectangle& cr = font.cropping[i];
      g.add("x", FieldValue::int32(gr.x));
      g.add("y", FieldValue::int32(gr.y));
      g.add("width", FieldValue::int32(gr.width));
      g.add("height", FieldValue::int32(gr.height));
      g.add("cropX", FieldValue::int32(cr.x));
      g.add("cropY", FieldValue::int32(cr.y));
      g.add("cropWidth", FieldValue::int32(cr.width));
      g.add("cropHeight", FieldValue::int32(cr.height));
      g.add("leftBearing", FieldValue::float64(font.kerning_xz[i].x));
      g.add("advance", FieldValue::float64(font.kerning_width[i]));
      g.add("rightBearing", FieldValue::float64(font.kerning_xz[i].y));
    }
    if (!write_json(String::format("%s/%s.spritefont.json", out_dir, name.c_str()), rec, err)) {
      BRAIN_LOG_ERROR("%s: %s", rel.c_str(), err.c_str());
      ++failed;
      continue;
    }
    printf("  %-28s %3u glyphs, %ux%u atlas (stored as SurfaceFormat %d)\n", name.c_str(), font.characters.size(),
           img.width, img.height, font.texture.format);
    ++baked;
  }
  printf("import-fonts: %u sprite fonts baked, %u failed\n", baked, failed);
  return failed ? 1 : 0;
}

int cmd_verify(const char* src_dir) { return verify_sources(src_dir, &load_record_file); }

int usage() {
  fprintf(stderr,
          "usage:\n"
          "  snailsc import-legacy <legacy-dir> <src-dir>\n"
          "  snailsc build <src-dir> <out-dir>\n"
          "  snailsc verify <src-dir>\n"
          "  snailsc import-fonts <xnb-fonts-dir> <src-dir>\n"
          "  snailsc convert <in.xdf|.bdf|.json> <out.json|.bdf>\n"
          "  snailsc dump <file|pack.spk> [asset-path]\n"
          "  snailsc xnb-sound <in.xnb> <out.wav>\n"
          "  snailsc qoa <in.wav> <out.qoa|out.wav>\n");
  return 2;
}

}  // namespace

int main(int argc, char** argv) {
  if (argc < 2) return usage();
  StrView cmd(argv[1]);
  if (cmd == "import-legacy" && argc == 4) return cmd_import_legacy(argv[2], argv[3]);
  if (cmd == "import-fonts" && argc == 4) return cmd_import_fonts(argv[2], argv[3]);
  if (cmd == "verify" && argc == 3) return cmd_verify(argv[2]);
  if (cmd == "build" && argc == 4) return cmd_build(argv[2], argv[3]);
  if (cmd == "convert" && argc == 4) return cmd_convert(argv[2], argv[3]);
  if (cmd == "xnb-compare" && argc == 4) return cmd_xnb_compare(argv[2], argv[3]);
  if (cmd == "qoa" && argc == 4) return cmd_qoa(argv[2], argv[3]);
  if (cmd == "xnb-sound" && argc == 4) return cmd_xnb_sound(argv[2], argv[3]);
  if (cmd == "dump" && (argc == 3 || argc == 4)) return cmd_dump(argv[2], argc == 4 ? argv[3] : nullptr);
  return usage();
}
