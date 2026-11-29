#include "data/record.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>

namespace brain {

// ---------------------------------------------------------------------------------------------
// Record

const Field* Record::field(StrView n) const {
  for (const Field& f : fields)
    if (f.name == n) return &f;
  return nullptr;
}

Field& Record::add(StrView n, FieldValue v) {
  Field& f = fields.push();
  f.name = n;
  f.value = move(v);
  return f;
}

Record& Record::add_child(StrView n) {
  Record& r = children.push();
  r.name = n;
  return r;
}

const Record* Record::child(StrView n) const {
  for (const Record& r : children)
    if (r.name == n) return &r;
  return nullptr;
}

static void select_rec(const Record& r, StrView path, Array<const Record*>& out) {
  u32 sep = 0;
  while (sep < path.len && path[sep] != '\\' && path[sep] != '/') ++sep;
  StrView head = path.sub(0, sep);
  StrView rest = sep < path.len ? path.sub(sep + 1) : StrView();
  for (const Record& c : r.children) {
    if (c.name != head) continue;
    if (rest.empty()) out.push(&c);
    else select_rec(c, rest, out);
  }
}

void Record::select(StrView path, Array<const Record*>& out) const {
  out.clear();
  select_rec(*this, path, out);
}

const Record* Record::select_first(StrView path) const {
  Array<const Record*> found;
  select(path, found);
  return found.empty() ? nullptr : found[0];
}

static const Record* select_record_rec(const Array<Record>& items, const StrView* segs, u32 n) {
  for (const Record& r : items) {
    if (n == 1 && r.name == segs[0]) return &r;
    if (n > 1 && !r.children.empty())
      if (const Record* found = select_record_rec(r.children, segs + 1, n - 1)) return found;
  }
  return nullptr;
}

const Record* Record::select_record(StrView path) const {
  StrView segs[16];
  u32 n = 0, start = 0;
  for (u32 i = 0; i <= path.len && n < 16; ++i)
    if (i == path.len || path[i] == '\\' || path[i] == '/') {
      segs[n++] = path.sub(start, i - start);
      start = i + 1;
    }
  return n ? select_record_rec(children, segs, n) : nullptr;
}

// GetFieldValue<T>(name, default): a missing field gives the default; a null value gives default(T).
#define RECORD_GETTER(Ret, method, conv, zero)                                     \
  Ret Record::method(StrView n, Ret def, bool* ok) const {                         \
    if (ok) *ok = true;                                                            \
    const Field* f = field(n);                                                     \
    if (!f) return def;                                                            \
    if (f->value.type == FieldType::Null) return zero;                            \
    Ret out;                                                                       \
    if (legacy::conv(f->value, out)) return out;                                   \
    if (ok) *ok = false;                                                           \
    return def;                                                                    \
  }

RECORD_GETTER(i32, get_int, to_int, 0)
RECORD_GETTER(i64, get_long, to_long, 0)
RECORD_GETTER(f32, get_float, to_float, 0.0f)
RECORD_GETTER(f64, get_double, to_double, 0.0)
RECORD_GETTER(bool, get_bool, to_bool, false)
RECORD_GETTER(u32, get_char, to_char, 0u)
RECORD_GETTER(i64, get_time_ticks, to_time_ticks, 0)
RECORD_GETTER(Color, get_color, to_color, Color())
RECORD_GETTER(Vector2, get_vector2, to_vector2, Vector2())
RECORD_GETTER(i32, get_flags, to_flags, 0)
#undef RECORD_GETTER

String Record::get_string(StrView n, StrView def, bool* ok) const {
  if (ok) *ok = true;
  const Field* f = field(n);
  if (!f) return String(def);
  if (f->value.type == FieldType::Null) return String();
  return legacy::to_string(f->value);
}

i64 Record::get_time_ms(StrView n, i64 def, bool* ok) const {
  i64 t = get_time_ticks(n, def * TICKS_PER_MS, ok);
  return t / TICKS_PER_MS;
}

// ---------------------------------------------------------------------------------------------
// Conversions

namespace legacy {

static bool is_digit(char c) { return c >= '0' && c <= '9'; }

bool parse_int(StrView s, i64& out) {
  s = s.trim();
  u32 i = 0;
  bool neg = false;
  if (i < s.len && (s[i] == '-' || s[i] == '+')) { neg = s[i] == '-'; ++i; }
  if (i >= s.len) return false;
  u64 v = 0;
  for (; i < s.len; ++i) {
    if (!is_digit(s[i])) return false;
    v = v * 10 + (u64)(s[i] - '0');
    if (v > 0x8000000000000000ull) return false;
  }
  if (!neg && v > 0x7FFFFFFFFFFFFFFFull) return false;
  out = neg ? (i64)(0 - v) : (i64)v;
  return true;
}

bool parse_float(StrView s, f64& out) {
  // ParseFloat replaces ',' and '.' with the culture decimal separator before Convert.ToDouble.
  s = s.trim();
  if (s.empty()) return false;
  String tmp;
  u32 seps = 0;
  for (u32 i = 0; i < s.len; ++i) {
    char c = s[i];
    if (c == ',' || c == '.') { c = '.'; ++seps; }
    tmp.push(c);
  }
  if (seps > 1) return false;
  char* end = nullptr;
  out = strtod(tmp.c_str(), &end);
  if (end != tmp.c_str() + tmp.size()) return false;
  // strtod also accepts hex, inf and nan; .NET does not.
  for (u32 i = 0; i < tmp.size(); ++i) {
    char c = tmp[i];
    if (!(is_digit(c) || c == '.' || c == '-' || c == '+' || c == 'e' || c == 'E')) return false;
  }
  return true;
}

bool parse_bool(StrView s, bool& out) {
  s = s.trim();
  if (s.equals_nocase("true")) { out = true; return true; }
  if (s.equals_nocase("false")) { out = false; return true; }
  return false;
}

static bool read_uint(StrView s, u32& i, i64& out, u32 max_digits = 9) {
  u32 start = i;
  out = 0;
  while (i < s.len && is_digit(s[i]) && i - start < max_digits) out = out * 10 + (s[i++] - '0');
  return i > start;
}

bool parse_timespan(StrView s, i64& ticks) {
  s = s.trim();
  u32 i = 0;
  bool neg = false;
  if (i < s.len && s[i] == '-') { neg = true; ++i; }
  i64 days = 0, h = 0, m = 0, sec = 0, frac = 0;
  i64 first;
  if (!read_uint(s, i, first)) return false;
  if (i == s.len) {  // "d"
    days = first;
  } else {
    if (s[i] == '.') {  // "d.hh:mm..."
      days = first;
      ++i;
      if (!read_uint(s, i, h)) return false;
    } else {
      h = first;
    }
    if (i >= s.len || s[i] != ':') return false;
    ++i;
    if (!read_uint(s, i, m)) return false;
    if (i < s.len && s[i] == ':') {
      ++i;
      if (!read_uint(s, i, sec)) return false;
      if (i < s.len && s[i] == '.') {
        ++i;
        u32 start = i;
        if (!read_uint(s, i, frac, 7)) return false;
        for (u32 d = i - start; d < 7; ++d) frac *= 10;
      }
    }
    if (i != s.len) return false;
    if (h > 23 || m > 59 || sec > 59) return false;
  }
  i64 t = ((((days * 24 + h) * 60 + m) * 60 + sec) * 10000000) + frac;
  ticks = neg ? -t : t;
  return true;
}

String format_timespan(i64 ticks) {
  String out;
  u64 t = ticks < 0 ? (u64)(-ticks) : (u64)ticks;
  if (ticks < 0) out.push('-');
  u64 frac = t % 10000000;
  u64 total_s = t / 10000000;
  u64 days = total_s / 86400;
  if (days) out.appendf("%llu.", (unsigned long long)days);
  out.appendf("%02llu:%02llu:%02llu", (unsigned long long)((total_s / 3600) % 24),
              (unsigned long long)((total_s / 60) % 60), (unsigned long long)(total_s % 60));
  if (frac) out.appendf(".%07llu", (unsigned long long)frac);
  return out;
}

static int hexval(char c) {
  if (is_digit(c)) return c - '0';
  if (c >= 'a' && c <= 'f') return c - 'a' + 10;
  if (c >= 'A' && c <= 'F') return c - 'A' + 10;
  return -1;
}

bool parse_color(StrView s, Color& out) {
  s = s.trim();
  if (s.len == 9 && s[0] == '#') {
    u8 ch[4];
    for (int k = 0; k < 4; ++k) {
      int a = hexval(s[1 + k * 2]), b = hexval(s[2 + k * 2]);
      if (a < 0 || b < 0) return false;
      ch[k] = (u8)(a * 16 + b);
    }
    out = Color(ch[0], ch[1], ch[2], ch[3]);
    return true;
  }
  // Parsers.ParseColor: strip braces, split on ' ', each "X:n".
  String body;
  for (u32 i = 0; i < s.len; ++i)
    if (s[i] != '{' && s[i] != '}') body.push(s[i]);
  i64 rgba[4];
  StrView b = body.view();
  u32 pos = 0;
  for (int k = 0; k < 4; ++k) {
    i32 sp = b.find(' ', pos);
    StrView part = b.sub(pos, sp < 0 ? 0xFFFFFFFFu : (u32)sp - pos);
    i32 colon = part.find(':');
    if (colon < 0 || !parse_int(part.sub((u32)colon + 1), rgba[k])) return false;
    if (sp < 0 && k < 3) return false;
    pos = sp < 0 ? b.len : (u32)sp + 1;
  }
  out = Color::from_ints((i32)rgba[0], (i32)rgba[1], (i32)rgba[2], (i32)rgba[3]);
  return true;
}

// .NET Convert.ToInt32(double): round half to even, fail outside the range.
static bool round_to_long(f64 d, i64 lo, i64 hi, i64& out) {
  if (!(d >= (f64)lo - 0.5 && d <= (f64)hi + 0.5)) return false;
  f64 r = nearbyint(d);  // default rounding mode is to-nearest-even
  if (r < (f64)lo || r > (f64)hi) return false;
  out = (i64)r;
  return true;
}

static void append_float32(String& out, f32 v) {
  char buf[32];
  for (int prec = 1; prec <= 9; ++prec) {
    snprintf(buf, sizeof buf, "%.*g", prec, (f64)v);
    if ((f32)strtod(buf, nullptr) == v) break;
  }
  out.append(buf, (u32)strlen(buf));
}

String to_string(const FieldValue& v) {
  String out;
  switch (v.type) {
    case FieldType::Str: return v.s;
    case FieldType::Int:
    case FieldType::Long: out.appendf("%lld", (long long)v.i); break;
    case FieldType::Float: append_float32(out, v.f); break;
    case FieldType::Double: append_double(out, v.d); break;
    case FieldType::Bool: out = v.b ? "True" : "False"; break;
    case FieldType::Char: { char tmp[4]; out.append(tmp, utf8_encode(v.ch, tmp)); break; }
    case FieldType::TimeSpan: out = format_timespan(v.ticks); break;
    case FieldType::Color:
      out.appendf("{R:%u G:%u B:%u A:%u}", v.color.r, v.color.g, v.color.b, v.color.a);
      break;
    case FieldType::Vector2:
    case FieldType::Size:
      out.append("{X:");
      append_float32(out, v.vec.x);
      out.append(" Y:");
      append_float32(out, v.vec.y);
      out.push('}');
      break;
    default: break;
  }
  return out;
}

bool to_long(const FieldValue& v, i64& out) {
  switch (v.type) {
    case FieldType::Int:
    case FieldType::Long: out = v.i; return true;
    case FieldType::Bool: out = v.b ? 1 : 0; return true;
    case FieldType::Str: return parse_int(v.s, out);
    case FieldType::Float: return round_to_long(v.f, INT64_MIN, INT64_MAX, out);
    case FieldType::Double: return round_to_long(v.d, INT64_MIN, INT64_MAX, out);
    default: return false;
  }
}

bool to_int(const FieldValue& v, i32& out) {
  i64 l;
  switch (v.type) {
    case FieldType::Float: if (!round_to_long(v.f, INT32_MIN, INT32_MAX, l)) return false; break;
    case FieldType::Double: if (!round_to_long(v.d, INT32_MIN, INT32_MAX, l)) return false; break;
    case FieldType::Long: return false;  // GetIntValue does not accept long
    default:
      if (!to_long(v, l) || l < INT32_MIN || l > INT32_MAX) return false;
  }
  out = (i32)l;
  return true;
}

bool to_double(const FieldValue& v, f64& out) {
  switch (v.type) {
    case FieldType::Double: out = v.d; return true;
    case FieldType::Float: out = (f64)v.f; return true;
    case FieldType::Str: return parse_float(v.s, out);
    case FieldType::Int: out = (f64)v.i; return true;
    case FieldType::Bool: out = v.b ? 1.0 : 0.0; return true;
    default: return false;
  }
}

bool to_float(const FieldValue& v, f32& out) {
  if (v.type == FieldType::Float) { out = v.f; return true; }
  f64 d;
  if (!to_double(v, d)) return false;
  out = (f32)d;
  return true;
}

bool to_bool(const FieldValue& v, bool& out) {
  switch (v.type) {
    case FieldType::Bool: out = v.b; return true;
    case FieldType::Int: out = v.i != 0; return true;
    case FieldType::Float: out = v.f != 0; return true;
    case FieldType::Str: if (!parse_bool(v.s, out)) out = false; return true;  // TryParse
    default: return false;
  }
}

bool to_char(const FieldValue& v, u32& out) {
  switch (v.type) {
    case FieldType::Char: out = v.ch; return true;
    case FieldType::Int: out = (u32)v.i; return true;
    case FieldType::Str: {
      // Convert.ToChar(string) needs exactly one UTF-16 unit; decode one UTF-8 code point.
      const u8* p = (const u8*)v.s.c_str();
      u32 n = v.s.size();
      if (n == 1 && p[0] < 0x80) { out = p[0]; return true; }
      if (n == 2 && (p[0] & 0xE0) == 0xC0) { out = ((p[0] & 0x1Fu) << 6) | (p[1] & 0x3Fu); return true; }
      if (n == 3 && (p[0] & 0xF0) == 0xE0) {
        out = ((p[0] & 0x0Fu) << 12) | ((p[1] & 0x3Fu) << 6) | (p[2] & 0x3Fu);
        return true;
      }
      return false;
    }
    default: return false;
  }
}

bool to_time_ticks(const FieldValue& v, i64& out) {
  if (v.type == FieldType::TimeSpan) { out = v.ticks; return true; }
  if (v.type == FieldType::Str) return parse_timespan(v.s, out);
  return false;
}

bool to_color(const FieldValue& v, Color& out) {
  if (v.type == FieldType::Color) { out = v.color; return true; }
  if (v.type == FieldType::Str) return parse_color(v.s, out);
  return false;
}

bool to_vector2(const FieldValue& v, Vector2& out) {
  if (v.type == FieldType::Vector2 || v.type == FieldType::Size) { out = v.vec; return true; }
  if (v.type != FieldType::Str) return false;
  // ParseVector2: split on ',', ParseFloat each part (missing parts are 0).
  StrView s = v.s.view();
  i32 comma = s.find(',');
  f64 x = 0, y = 0;
  if (!parse_float(comma < 0 ? s : s.sub(0, (u32)comma), x)) return false;
  if (comma >= 0) {
    StrView rest = s.sub((u32)comma + 1);
    i32 c2 = rest.find(',');
    if (!parse_float(c2 < 0 ? rest : rest.sub(0, (u32)c2), y)) return false;
  }
  out = Vector2((f32)x, (f32)y);
  return true;
}

bool to_flags(const FieldValue& v, i32& out) {
  // GetFlagsTypeValue: ToString().Split('|'), int.TryParse each part, summed.
  String s = to_string(v);
  StrView sv = s.view();
  i32 sum = 0;
  u32 pos = 0;
  for (;;) {
    i32 bar = sv.find('|', pos);
    StrView part = sv.sub(pos, bar < 0 ? 0xFFFFFFFFu : (u32)bar - pos);
    i64 n;
    if (!parse_int(part, n) || n < INT32_MIN || n > INT32_MAX) return false;
    sum += (i32)n;
    if (bar < 0) break;
    pos = (u32)bar + 1;
  }
  out = sum;
  return true;
}

}  // namespace legacy
}  // namespace brain
