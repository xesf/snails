// snailsc verify: integrity checks over a source tree (docs/PLAN.md 5.3).
//   errors   : a source that does not load, two sources with the same asset id
//   warnings : references to missing assets or sprites, missing translations, levels.xdf values that
//              disagree with the stage files (what LevelsUpdater used to sync)

#include "verify.h"

#include <stdio.h>

#include "core/file.h"
#include "core/hashmap.h"
#include "core/log.h"

using namespace brain;

namespace snailsc {

namespace {

const char* const kThemes[] = {"ThemeA", "ThemeB", "ThemeC", "ThemeD"};
const char* const kRefPrefixes[] = {"images/", "spriteset/", "sfx/", "musics/", "fonts/", "stages/", "screens/", "tutorials/"};

// LevelsUpdater constants.
constexpr i32 BONUS_SNAILS_DELIVERED = 5, BONUS_GOLD_COINS = 100, BONUS_SILVER_COINS = 50, BONUS_BRONZE_COINS = 20;

}  // namespace

String asset_path_of(StrView rel) {
  u32 slash = 0;
  for (u32 i = 0; i < rel.len; ++i)
    if (rel[i] == '/') slash = i + 1;
  for (u32 i = slash; i < rel.len; ++i)
    if (rel[i] == '.') return String(rel.ptr, i);
  return String(rel);
}

namespace {

String lower(StrView s) {
  String o;
  for (u32 i = 0; i < s.len; ++i) o.push((s[i] >= 'A' && s[i] <= 'Z') ? (char)(s[i] - 'A' + 'a') : s[i]);
  return o;
}

struct Source {
  String rel;
  String asset;  // content path
  Record rec;    // loaded data (empty for binary assets)
  bool is_data = false;
};

struct Checker {
  Array<Source> sources;
  StrMap<u32> assets;                // lowercased asset path -> source index
  StrMap<StrMap<u8>> sprites;        // lowercased spriteset path -> lowercased sprite ids
  StrMap<u32> warned;                // dangling reference -> occurrences
  StrMap<String> warned_first;       // dangling reference -> first file
  u32 errors = 0, warnings = 0;

  bool has_asset(StrView path) { return assets.find(lower(path)) != nullptr; }

  void dangling(StrView ref, StrView file) {
    String key(ref);
    if (u32* n = warned.find(key)) { ++*n; return; }
    warned.set(key, 1);
    warned_first.set(key, String(file));
  }

  // Resolves a content reference; returns false if it points nowhere.
  bool resolve(StrView ref) {
    if (ref.starts_with("spriteset/")) {
      // Longest prefix that names a sprite set; the rest (if any) is a sprite id inside it.
      for (u32 i = ref.len; i > 10; --i) {
        if (i != ref.len && ref[i] != '/') continue;
        StrMap<u8>* set = sprites.find(lower(ref.sub(0, i)));
        if (!set) continue;
        if (i == ref.len) return true;
        return set->find(lower(ref.sub(i + 1))) != nullptr;
      }
      return false;
    }
    return has_asset(ref);
  }

  void check_refs(const Record& r, const Source& src) {
    for (const Field& f : r.fields) {
      if (f.value.type != FieldType::Str) continue;
      StrView v = f.value.s;
      bool is_ref = false;
      for (const char* p : kRefPrefixes)
        if (v.starts_with(p)) is_ref = true;
      if (!is_ref || v.find(' ') >= 0) continue;
      i32 theme = -1;
      for (u32 i = 0; i + 7 <= v.len; ++i)
        if (v.sub(i).starts_with("%THEME%")) theme = (i32)i;
      if (theme < 0) {
        if (!resolve(v)) dangling(v, src.rel);
        continue;
      }
      for (const char* t : kThemes) {  // a %THEME% reference must resolve for every theme
        String expanded(v.sub(0, (u32)theme));
        expanded.append(t);
        expanded.append(v.sub((u32)theme + 7));
        if (!resolve(expanded)) dangling(expanded, src.rel);
      }
    }
    for (const Record& c : r.children) check_refs(c, src);
  }

  void warn(const char* fmt, const String& a, const String& b = String()) {
    printf("  warning: ");
    printf(fmt, a.c_str(), b.c_str());
    printf("\n");
    ++warnings;
  }
};

}  // namespace

int verify_sources(const char* src_dir, const LoadFn& load) {
  Array<String> files;
  if (!dir_list_files(src_dir, files)) {
    BRAIN_LOG_ERROR("cannot list %s", src_dir);
    return 1;
  }
  Checker c;
  for (const String& rel : files) {
    StrView r = rel;
    bool data = r.ends_with(".json") && !r.ends_with(".fntProj.json") && !r.ends_with(".saSol.json");
    bool binary = r.ends_with(".png") || r.ends_with(".wav");
    if (!data && !binary) continue;
    Source& s = c.sources.push();
    s.rel = rel;
    s.asset = asset_path_of(rel);
    s.is_data = data;
    if (data) {
      String err;
      String full = String::format("%s/%s", src_dir, rel.c_str());
      if (!load(full.c_str(), s.rec, err)) {
        printf("  error: %s: %s\n", rel.c_str(), err.c_str());
        ++c.errors;
        continue;
      }
    }
    String key = lower(s.asset);
    if (u32* other = c.assets.find(key)) {
      printf("  error: %s and %s are both asset '%s'\n", c.sources[*other].rel.c_str(), rel.c_str(), s.asset.c_str());
      ++c.errors;
    } else {
      c.assets.set(key, c.sources.size() - 1);
    }
    if (data && s.rec.name == StrView("SpriteSet")) {
      StrMap<u8> ids;
      for (const Record& sp : s.rec.children)
        if (sp.name == StrView("Sprite")) ids.set(lower(sp.get_string("Id")), 1);
      c.sprites.set(key, move(ids));
    }
  }

  // References between assets.
  for (const Source& s : c.sources)
    if (s.is_data) c.check_refs(s.rec, s);
  // Translations: every language must have every English key.
  const Source* en = nullptr;
  for (const Source& s : c.sources)
    if (s.asset == StrView("localization/language_en")) en = &s;
  if (en) {
    for (const Source& s : c.sources) {
      if (!s.is_data || &s == en || !s.asset.view().starts_with("localization/language_")) continue;
      StrMap<u8> have;
      for (const Record& t : s.rec.children) have.set(t.get_string("id"), 1);
      u32 missing = 0;
      String first;
      for (const Record& t : en->rec.children)
        if (!have.find(t.get_string("id"))) {
          if (!missing) first = t.get_string("id");
          ++missing;
        }
      if (missing)
        c.warn("%s", String::format("%s: %u strings missing (first: %s)", s.asset.c_str(), missing, first.c_str()));
    }
  }

  // levels.xdf against the stage files (LevelsUpdater's job).
  const Source* levels = nullptr;
  for (const Source& s : c.sources)
    if (s.asset == StrView("stages/levels")) levels = &s;
  if (levels) {
    StrMap<u32> by_key;
    for (u32 i = 0; i < c.sources.size(); ++i)
      if (c.sources[i].is_data && c.sources[i].rec.name == StrView("Stage"))
        by_key.set(c.sources[i].rec.get_string("key"), i);
    for (const Record& level : levels->rec.children) {
      const Record* stages = level.child("Stages");
      if (!stages) continue;
      for (const Record& entry : stages->children) {
        String key = entry.get_string("key");
        u32* idx = by_key.find(key);
        if (!idx) {
          c.warn("stages/levels: stage %s (key %s) has no stage file", entry.get_string("id"), key);
          continue;
        }
        const Record& st = c.sources[*idx].rec;
        const Record* gold = st.child("goldMedalCriteria");
        if (!gold) continue;
        i64 target = st.get_time_ms("targetTime"), gold_time = gold->get_time_ms("timeNeeded");
        i32 score = gold->get_int("snailsNeeded") * BONUS_SNAILS_DELIVERED +
                    gold->get_int("goldCoinsNeeded") * BONUS_GOLD_COINS +
                    gold->get_int("silverCoinsNeeded") * BONUS_SILVER_COINS +
                    gold->get_int("bronzeCoinsNeeded") * BONUS_BRONZE_COINS + (i32)((target - gold_time) / 1000);
        struct { const char* name; bool same; } checks[] = {
            {"snailsToSave", entry.get_int("snailsToSave") == st.get_int("snailsToSave")},
            {"snailsToRelease", entry.get_int("snailsToRelease") == st.get_int("snailsToRelease")},
            {"targetTime", entry.get_time_ms("targetTime") == target},
            {"goal", entry.get_int("goal") == st.get_int("goal")},
            {"goldMedalTime", entry.get_time_ms("goldMedalTime") == gold_time},
            {"goldMedalScore", entry.get_int("goldMedalScore") == score},
        };
        for (auto& ch : checks)
          if (!ch.same)
            c.warn("stages/levels: %s.%s differs from the stage file", entry.get_string("id"), String(ch.name));
      }
    }
  }

  // Dangling references, once each, in the order they are first used.
  {
    StrMap<u8> printed;
    Checker& cc = c;
    struct Walker {
      Checker& c;
      StrMap<u8>& printed;
      void walk(const Record& r) {
        for (const Field& f : r.fields) {
          if (f.value.type != FieldType::Str) continue;
          check(f.value.s);
          StrView v = f.value.s;
          for (u32 i = 0; i + 7 <= v.len; ++i)
            if (v.sub(i).starts_with("%THEME%"))
              for (const char* t : kThemes) {
                String e(v.sub(0, i));
                e.append(t);
                e.append(v.sub(i + 7));
                check(e);
              }
        }
        for (const Record& ch : r.children) walk(ch);
      }
      void check(StrView v) {
        u32* n = c.warned.find(v);
        if (!n || printed.find(v)) return;
        printed.set(v, 1);
        String* first = c.warned_first.find(v);
        printf("  warning: missing asset '%.*s' (%u reference%s, first in %s)\n", (int)v.len, v.ptr, *n,
               *n == 1 ? "" : "s", first ? first->c_str() : "?");
        ++c.warnings;
      }
    } walker{cc, printed};
    for (const Source& s : c.sources)
      if (s.is_data) walker.walk(s.rec);
  }

  printf("verify: %u sources, %u errors, %u warnings\n", c.sources.size(), c.errors, c.warnings);
  return c.errors ? 1 : 0;
}

}  // namespace snailsc
