#include "legacy_import.h"

#include <stdlib.h>
#include <string.h>

using namespace brain;

namespace snailsc {

namespace {

struct SchemaEntry {
  const char* name;
  u32 mask;
};

const SchemaEntry kSchema[] = {
#include "legacy_schema.inc"
};

bool eq_f32(f32 a, f32 b) { return a == b || (a != a && b != b); }
bool eq_f64(f64 a, f64 b) { return a == b || (a != a && b != b); }

}  // namespace

u32 legacy_field_types(StrView name) {
  // The table is sorted by the generator (byte order), so binary search.
  size_t lo = 0, hi = countof(kSchema);
  while (lo < hi) {
    size_t mid = (lo + hi) / 2;
    int c = strncmp(kSchema[mid].name, name.ptr, name.len);
    if (c == 0 && kSchema[mid].name[name.len] != 0) c = 1;
    if (c == 0) return kSchema[mid].mask;
    if (c < 0) lo = mid + 1;
    else hi = mid;
  }
  return 0;
}

bool legacy_values_equivalent(const FieldValue& a, const FieldValue& b, u32 mask) {
  using namespace legacy;
  if (b.type == FieldType::Str && a.type == FieldType::Str) return a.s == b.s.view();
  if (mask == 0) mask = LT_STR;
  if (mask & LT_STR) {
    if (to_string(a) != to_string(b).view()) return false;
  }
#define CHECK(bit, T, conv, eq)                  \
  if (mask & (bit)) {                            \
    T x{}, y{};                                  \
    if (conv(a, x)) {                            \
      if (!conv(b, y) || !(eq)) return false;    \
    }                                            \
  }
  CHECK(LT_INT, i32, to_int, x == y)
  CHECK(LT_LONG, i64, to_long, x == y)
  CHECK(LT_FLOAT, f32, to_float, eq_f32(x, y))
  CHECK(LT_DOUBLE, f64, to_double, eq_f64(x, y))
  CHECK(LT_BOOL, bool, to_bool, x == y)
  CHECK(LT_CHAR, u32, to_char, x == y)
  CHECK(LT_TIME, i64, to_time_ticks, x == y)
  CHECK(LT_COLOR, Color, to_color, x == y)
  CHECK(LT_VEC2, Vector2, to_vector2, eq_f32(x.x, y.x) && eq_f32(x.y, y.y))
  CHECK(LT_FLAGS, i32, to_flags, x == y)
#undef CHECK
  return true;
}

static bool try_candidate(const FieldValue& orig, FieldValue cand, u32 mask, FieldValue& out) {
  if (!legacy_values_equivalent(orig, cand, mask)) return false;
  out = move(cand);
  return true;
}

static bool type_value(const FieldValue& orig, u32 mask, FieldValue& out) {
  using namespace legacy;
  StrView s = orig.s.view();
  if (mask & LT_BOOL) {
    bool b;
    if (parse_bool(s, b) && try_candidate(orig, FieldValue::boolean(b), mask, out)) return true;
  }
  if (mask & (LT_INT | LT_LONG | LT_FLAGS | LT_FLOAT | LT_DOUBLE)) {
    i64 n;
    if (parse_int(s, n)) {
      FieldValue c = (n >= INT32_MIN && n <= INT32_MAX) ? FieldValue::int32((i32)n) : FieldValue::int64(n);
      if (try_candidate(orig, move(c), mask, out)) return true;
    }
  }
  if (mask & (LT_FLOAT | LT_DOUBLE)) {
    f64 d;
    if (parse_float(s, d) && try_candidate(orig, FieldValue::float64(d), mask, out)) return true;
  }
  if (mask & LT_TIME) {
    i64 t;
    if (parse_timespan(s, t) && try_candidate(orig, FieldValue::time_ticks(t), mask, out)) return true;
  }
  if (mask & LT_COLOR) {
    Color c;
    if (parse_color(s, c) && try_candidate(orig, FieldValue::rgba(c), mask, out)) return true;
  }
  if ((mask & LT_VEC2) && s.find(',') >= 0) {
    Vector2 v;
    if (to_vector2(orig, v) && try_candidate(orig, FieldValue::vector2(v), mask, out)) return true;
  }
  return false;
}

void legacy_type_record(Record& rec, TypingStats& stats) {
  for (Field& f : rec.fields) {
    if (f.value.type != FieldType::Str) continue;
    u32 mask = legacy_field_types(f.name);
    if (mask == 0) { ++stats.unknown_field; continue; }
    if (mask == LT_STR) { ++stats.kept_string; continue; }
    FieldValue typed;
    if (type_value(f.value, mask, typed)) {
      f.value = move(typed);
      ++stats.typed;
    } else {
      ++stats.kept_string;
    }
  }
  for (Record& c : rec.children) legacy_type_record(c, stats);
}

bool legacy_records_equivalent(const Record& a, const Record& b, String& where) {
  if (a.name != b.name.view()) {
    where = String::format("record name '%s' vs '%s'", a.name.c_str(), b.name.c_str());
    return false;
  }
  if (a.fields.size() != b.fields.size()) {
    where = String::format("%s: %u fields vs %u", a.name.c_str(), a.fields.size(), b.fields.size());
    return false;
  }
  for (u32 i = 0; i < a.fields.size(); ++i) {
    const Field& fa = a.fields[i];
    const Field& fb = b.fields[i];
    if (fa.name != fb.name.view() ||
        !legacy_values_equivalent(fa.value, fb.value, legacy_field_types(fa.name))) {
      where = String::format("%s.%s: '%s' vs '%s'", a.name.c_str(), fa.name.c_str(),
                             legacy::to_string(fa.value).c_str(), legacy::to_string(fb.value).c_str());
      return false;
    }
  }
  if (a.children.size() != b.children.size()) {
    where = String::format("%s: %u children vs %u", a.name.c_str(), a.children.size(), b.children.size());
    return false;
  }
  for (u32 i = 0; i < a.children.size(); ++i)
    if (!legacy_records_equivalent(a.children[i], b.children[i], where)) return false;
  return true;
}

}  // namespace snailsc
