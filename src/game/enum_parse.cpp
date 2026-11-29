#include "enum_parse.h"

#include <stdlib.h>

#include "core/log.h"

namespace snails {

using namespace brain;

static StrView trim(StrView s) {
  while (s.len && (s[0] == ' ' || s[0] == '\t')) s = s.sub(1);
  while (s.len && (s[s.len - 1] == ' ' || s[s.len - 1] == '\t')) s = s.sub(0, s.len - 1);
  return s;
}

static bool eq(StrView a, StrView b, bool ignore_case) {
  if (a.len != b.len) return false;
  for (u32 i = 0; i < a.len; ++i) {
    char x = a[i], y = b[i];
    if (ignore_case) {
      if (x >= 'A' && x <= 'Z') x = (char)(x + 32);
      if (y >= 'A' && y <= 'Z') y = (char)(y + 32);
    }
    if (x != y) return false;
  }
  return true;
}

i64 parse_enum(StrView text, const EnumName* names, u32 count, bool ignore_case, i64 def) {
  StrView t = trim(text);
  if (!t.len) return def;
  if ((t[0] >= '0' && t[0] <= '9') || t[0] == '-' || t[0] == '+') {
    String s(t);
    return (i64)strtoll(s.c_str(), nullptr, 10);
  }
  i64 value = 0;
  u32 start = 0;
  for (u32 i = 0; i <= t.len; ++i) {
    if (i < t.len && t[i] != ',') continue;
    StrView part = trim(t.sub(start, i - start));
    start = i + 1;
    bool found = false;
    for (u32 k = 0; k < count && !found; ++k)
      if (eq(part, names[k].name, ignore_case)) {
        value |= names[k].value;
        found = true;
      }
    if (!found) {
      BRAIN_LOG_ERROR("invalid enum value '%.*s'", (int)part.len, part.ptr);
      return def;
    }
  }
  return value;
}

const char* enum_name(i64 value, const EnumName* names, u32 count) {
  for (u32 k = 0; k < count; ++k)
    if (names[k].value == value) return names[k].name;
  return nullptr;
}

}  // namespace snails
