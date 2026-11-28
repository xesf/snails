#include "data/json.h"

#include <math.h>
#include <stdlib.h>

namespace brain {

JsonValue JsonValue::make_number(f64 n) {
  JsonValue v;
  v.type_ = JsonType::Number;
  v.num_ = n;
  if (n == floor(n) && fabs(n) < 9.0e15) {
    v.is_int_ = true;
    v.int_ = (i64)n;
  }
  return v;
}

const JsonValue* JsonValue::find(StrView key) const {
  for (const Member& m : members_)
    if (m.key == key) return &m.value;
  return nullptr;
}

JsonValue& JsonValue::set(StrView key, JsonValue v) {
  BRAIN_ASSERT(is_object());
  for (Member& m : members_)
    if (m.key == key) { m.value = move(v); return m.value; }
  Member& m = members_.push();
  m.key = key;
  m.value = move(v);
  return m.value;
}

// ---------------------------------------------------------------------------------------------
// Parser

namespace {

struct Parser {
  StrView s;
  u32 pos = 0;
  String error;

  char peek() const { return pos < s.len ? s[pos] : 0; }

  bool fail(const char* msg) {
    if (!error.empty()) return false;
    u32 line = 1, col = 1;
    for (u32 i = 0; i < pos && i < s.len; ++i) {
      if (s[i] == '\n') { ++line; col = 1; } else { ++col; }
    }
    error = String::format("line %u, column %u: %s", line, col, msg);
    return false;
  }

  void skip_ws() {
    while (pos < s.len && (s[pos] == ' ' || s[pos] == '\t' || s[pos] == '\n' || s[pos] == '\r')) ++pos;
  }

  bool literal(StrView lit) {
    if (!s.sub(pos).starts_with(lit)) return fail("invalid literal");
    pos += lit.len;
    return true;
  }

  static int hex(char c) {
    if (c >= '0' && c <= '9') return c - '0';
    if (c >= 'a' && c <= 'f') return c - 'a' + 10;
    if (c >= 'A' && c <= 'F') return c - 'A' + 10;
    return -1;
  }

  bool read_u4(u32& out) {
    if (pos + 4 > s.len) return fail("truncated \\u escape");
    out = 0;
    for (int i = 0; i < 4; ++i) {
      int h = hex(s[pos++]);
      if (h < 0) return fail("bad \\u escape");
      out = out * 16 + (u32)h;
    }
    return true;
  }

  bool parse_string(String& out) {
    ++pos;  // opening quote
    for (;;) {
      if (pos >= s.len) return fail("unterminated string");
      char c = s[pos++];
      if (c == '"') return true;
      if ((u8)c < 0x20) return fail("control character in string");
      if (c != '\\') { out.push(c); continue; }
      if (pos >= s.len) return fail("unterminated escape");
      char e = s[pos++];
      switch (e) {
        case '"': out.push('"'); break;
        case '\\': out.push('\\'); break;
        case '/': out.push('/'); break;
        case 'b': out.push('\b'); break;
        case 'f': out.push('\f'); break;
        case 'n': out.push('\n'); break;
        case 'r': out.push('\r'); break;
        case 't': out.push('\t'); break;
        case 'u': {
          u32 cp;
          if (!read_u4(cp)) return false;
          if (cp >= 0xD800 && cp < 0xDC00) {
            u32 lo;
            if (pos + 2 > s.len || s[pos] != '\\' || s[pos + 1] != 'u') return fail("lone surrogate");
            pos += 2;
            if (!read_u4(lo) || lo < 0xDC00 || lo >= 0xE000) return fail("bad surrogate pair");
            cp = 0x10000 + ((cp - 0xD800) << 10) + (lo - 0xDC00);
          }
          char tmp[4];
          out.append(tmp, utf8_encode(cp, tmp));
          break;
        }
        default: return fail("bad escape");
      }
    }
  }

  bool parse_number(JsonValue& out) {
    u32 start = pos;
    bool is_int = true;
    if (peek() == '-') ++pos;
    if (peek() == '0') {
      ++pos;
    } else if (peek() >= '1' && peek() <= '9') {
      while (peek() >= '0' && peek() <= '9') ++pos;
    } else {
      return fail("bad number");
    }
    if (peek() == '.') {
      is_int = false;
      ++pos;
      if (!(peek() >= '0' && peek() <= '9')) return fail("bad number fraction");
      while (peek() >= '0' && peek() <= '9') ++pos;
    }
    if (peek() == 'e' || peek() == 'E') {
      is_int = false;
      ++pos;
      if (peek() == '+' || peek() == '-') ++pos;
      if (!(peek() >= '0' && peek() <= '9')) return fail("bad number exponent");
      while (peek() >= '0' && peek() <= '9') ++pos;
    }
    String text(s.ptr + start, pos - start);
    if (is_int && pos - start < 18) out = JsonValue::make_int(strtoll(text.c_str(), nullptr, 10));
    else out = JsonValue::make_number(strtod(text.c_str(), nullptr));
    return true;
  }

  bool parse_value(JsonValue& out, int depth) {
    if (depth > 512) return fail("nesting too deep");
    skip_ws();
    char c = peek();
    switch (c) {
      case 'n': out = JsonValue(); return literal("null");
      case 't': out = JsonValue::make_bool(true); return literal("true");
      case 'f': out = JsonValue::make_bool(false); return literal("false");
      case '"': {
        String str;
        if (!parse_string(str)) return false;
        out = JsonValue::make_string(str);
        return true;
      }
      case '[': {
        ++pos;
        out = JsonValue::make_array();
        skip_ws();
        if (peek() == ']') { ++pos; return true; }
        for (;;) {
          JsonValue item;
          if (!parse_value(item, depth + 1)) return false;
          out.push(move(item));
          skip_ws();
          if (peek() == ',') { ++pos; continue; }
          if (peek() == ']') { ++pos; return true; }
          return fail("expected ',' or ']'");
        }
      }
      case '{': {
        ++pos;
        out = JsonValue::make_object();
        skip_ws();
        if (peek() == '}') { ++pos; return true; }
        for (;;) {
          skip_ws();
          if (peek() != '"') return fail("expected a key string");
          String key;
          if (!parse_string(key)) return false;
          if (out.find(key)) return fail("duplicate key");
          skip_ws();
          if (peek() != ':') return fail("expected ':'");
          ++pos;
          JsonValue val;
          if (!parse_value(val, depth + 1)) return false;
          out.set(key, move(val));
          skip_ws();
          if (peek() == ',') { ++pos; continue; }
          if (peek() == '}') { ++pos; return true; }
          return fail("expected ',' or '}'");
        }
      }
      default:
        if (c == '-' || (c >= '0' && c <= '9')) return parse_number(out);
        return fail("unexpected character");
    }
  }
};

}  // namespace

JsonParseResult json_parse(StrView text, JsonValue& out) {
  Parser p;
  p.s = text;
  if (text.starts_with("\xEF\xBB\xBF")) p.pos = 3;
  JsonParseResult r;
  out = JsonValue();
  if (p.parse_value(out, 0)) {
    p.skip_ws();
    if (p.pos == text.len) r.ok = true;
    else p.fail("trailing characters");
  }
  r.error = move(p.error);
  return r;
}

// ---------------------------------------------------------------------------------------------
// Writer

static void write_string(StrView s, String& out) {
  out.push('"');
  for (u32 i = 0; i < s.len; ++i) {
    char c = s[i];
    switch (c) {
      case '"': out.append("\\\"", 2); break;
      case '\\': out.append("\\\\", 2); break;
      case '\n': out.append("\\n", 2); break;
      case '\r': out.append("\\r", 2); break;
      case '\t': out.append("\\t", 2); break;
      default:
        if ((u8)c < 0x20) out.appendf("\\u%04x", (unsigned)(u8)c);
        else out.push(c);
    }
  }
  out.push('"');
}

static void newline(String& out, u32 depth, const JsonWriteOptions& o) {
  out.push('\n');
  for (u32 i = 0; i < depth * o.indent; ++i) out.push(' ');
}

static bool all_scalars(const JsonValue& v) {
  for (u32 i = 0; i < v.size(); ++i)
    if (v[i].is_array() || v[i].is_object()) return false;
  return true;
}

static void write_value(const JsonValue& v, String& out, u32 depth, const JsonWriteOptions& o) {
  switch (v.type()) {
    case JsonType::Null: out.append("null", 4); break;
    case JsonType::Bool: v.as_bool() ? out.append("true", 4) : out.append("false", 5); break;
    case JsonType::Number:
      if (v.is_int()) out.appendf("%lld", (long long)v.as_int());
      else append_double(out, v.as_number());
      break;
    case JsonType::String: write_string(v.as_string(), out); break;
    case JsonType::Array: {
      if (v.size() == 0) { out.append("[]", 2); break; }
      bool inl = o.inline_scalar_arrays && all_scalars(v);
      out.push('[');
      for (u32 i = 0; i < v.size(); ++i) {
        if (i) out.append(inl ? ", " : ",", inl ? 2 : 1);
        if (!inl) newline(out, depth + 1, o);
        write_value(v[i], out, depth + 1, o);
      }
      if (!inl) newline(out, depth, o);
      out.push(']');
      break;
    }
    case JsonType::Object: {
      if (v.members().empty()) { out.append("{}", 2); break; }
      out.push('{');
      for (u32 i = 0; i < v.members().size(); ++i) {
        const JsonValue::Member& m = v.members()[i];
        if (i) out.push(',');
        newline(out, depth + 1, o);
        write_string(m.key, out);
        out.append(": ", 2);
        write_value(m.value, out, depth + 1, o);
      }
      newline(out, depth, o);
      out.push('}');
      break;
    }
  }
}

void json_write(const JsonValue& v, String& out, const JsonWriteOptions& opts) {
  write_value(v, out, 0, opts);
  out.push('\n');
}

}  // namespace brain
