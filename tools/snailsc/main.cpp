// snailsc: the Snails content compiler (docs/PLAN.md section 5.3).
//
//   snailsc import-legacy <legacy-dir> <out-dir>   legacy XML data -> typed record JSON (verified)
//   snailsc convert <in> <out>                     between .xdf/.xml (legacy XML), .bdf and .json
//   snailsc dump <file>                            print a data file as record JSON

#include <stdio.h>
#include <string.h>

#include "core/file.h"
#include "core/log.h"
#include "data/record_io.h"
#include "legacy_import.h"

using namespace brain;
using namespace snailsc;

namespace {

// Legacy files that are DataFile XML (XmlDataFileReader input).
const char* const kLegacyDataExts[] = {
    ".xdf", ".ss", ".sd", ".fnt", ".fntProj", ".tut", ".scrConfig", ".saSol", ".customStage", ".customstage",
};
// Other legacy files: handled by later importers (images, audio, shaders, XNA sprite fonts).
const char* const kLegacyOtherExts[] = {".png", ".mp3", ".ogg", ".fx", ".spritefont"};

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
    return record_from_json(v, out, &err);
  }
  return record_load_xml_text(text, out, &err);
}

bool write_json(const char* path, const Record& rec, String& err) {
  JsonValue v;
  if (!record_to_json(rec, v, &err)) return false;
  String text;
  json_write(v, text);
  if (!dir_create_all(parent_dir(path).c_str()) || !file_write_atomic(path, text.c_str(), text.size())) {
    err = "cannot write file";
    return false;
  }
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
  u32 imported = 0, failed = 0, deferred = 0, ignored = 0;
  for (const String& rel : files) {
    if (!has_ext(rel, kLegacyDataExts, countof(kLegacyDataExts))) {
      if (has_ext(rel, kLegacyOtherExts, countof(kLegacyOtherExts))) ++deferred;
      else ++ignored;
      continue;
    }
    String src = String::format("%s/%s", in_dir, rel.c_str());
    String dst = String::format("%s/%s.json", out_dir, rel.c_str());
    String err;

    Record original;
    if (!load_record_file(src.c_str(), original, err)) {
      BRAIN_LOG_ERROR("%s: %s", rel.c_str(), err.c_str());
      ++failed;
      continue;
    }
    Record typed = original;
    legacy_type_record(typed, stats);
    if (!write_json(dst.c_str(), typed, err)) {
      BRAIN_LOG_ERROR("%s: %s", rel.c_str(), err.c_str());
      ++failed;
      continue;
    }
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
  printf("import-legacy: %u data files imported and verified, %u failed\n", imported, failed);
  printf("  fields: %u typed, %u kept as text, %u not read by name in the C# code (kept as text)\n",
         stats.typed, stats.kept_string, stats.unknown_field);
  printf("  %u image/audio/shader/font files left for the asset importers, %u other files ignored\n",
         deferred, ignored);
  return failed ? 1 : 0;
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
    if (!write_json(out, rec, err)) { BRAIN_LOG_ERROR("%s: %s", out, err.c_str()); return 1; }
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

int cmd_dump(const char* path) {
  Record rec;
  String err;
  if (!load_record_file(path, rec, err)) {
    BRAIN_LOG_ERROR("%s: %s", path, err.c_str());
    return 1;
  }
  JsonValue v;
  if (!record_to_json(rec, v, &err)) { BRAIN_LOG_ERROR("%s", err.c_str()); return 1; }
  String text;
  json_write(v, text);
  fwrite(text.c_str(), 1, text.size(), stdout);
  return 0;
}

int usage() {
  fprintf(stderr,
          "usage:\n"
          "  snailsc import-legacy <legacy-dir> <out-dir>\n"
          "  snailsc convert <in.xdf|.bdf|.json> <out.json|.bdf>\n"
          "  snailsc dump <file>\n");
  return 2;
}

}  // namespace

int main(int argc, char** argv) {
  if (argc < 2) return usage();
  StrView cmd(argv[1]);
  if (cmd == "import-legacy" && argc == 4) return cmd_import_legacy(argv[2], argv[3]);
  if (cmd == "convert" && argc == 4) return cmd_convert(argv[2], argv[3]);
  if (cmd == "dump" && argc == 3) return cmd_dump(argv[2]);
  return usage();
}
