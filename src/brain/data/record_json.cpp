#include "data/record_io.h"

namespace brain {

namespace {

bool looks_like_hex_color(StrView s) {
  Color c;
  return s.len == 9 && s[0] == '#' && legacy::parse_color(s, c);
}

bool is_number_type(FieldType t) {
  return t == FieldType::Int || t == FieldType::Long || t == FieldType::Float || t == FieldType::Double;
}

bool fail(String* error, const String& msg) {
  if (error && error->empty()) *error = msg;
  return false;
}

}  // namespace

bool record_to_json(const Record& r, JsonValue& out, String* error) {
  out = JsonValue::make_object();
  out.set(RECORD_JSON_NAME_KEY, JsonValue::make_string(r.name));
  for (const Field& f : r.fields) {
    const FieldValue& v = f.value;
    StrView name = f.name;
    if (name.starts_with("$"))
      return fail(error, String::format("%s.%s: field names cannot start with '$'", r.name.c_str(), f.name.c_str()));
    if (name.ends_with(RECORD_JSON_TIME_SUFFIX) && is_number_type(v.type))
      return fail(error, String::format("%s.%s: a number field ending in 'Ms' would read back as a time",
                                        r.name.c_str(), f.name.c_str()));
    if (v.type == FieldType::Str && looks_like_hex_color(v.s))
      return fail(error, String::format("%s.%s: string \"%s\" would read back as a color", r.name.c_str(),
                                        f.name.c_str(), v.s.c_str()));
    if (out.find(name))
      return fail(error, String::format("%s: duplicate field '%s'", r.name.c_str(), f.name.c_str()));

    switch (v.type) {
      case FieldType::Null: out.set(name, JsonValue()); break;
      case FieldType::Str: out.set(name, JsonValue::make_string(v.s)); break;
      case FieldType::Int:
      case FieldType::Long: out.set(name, JsonValue::make_int(v.i)); break;
      case FieldType::Float: out.set(name, JsonValue::make_number((f64)v.f)); break;
      case FieldType::Double: out.set(name, JsonValue::make_number(v.d)); break;
      case FieldType::Bool: out.set(name, JsonValue::make_bool(v.b)); break;
      case FieldType::Char: out.set(name, JsonValue::make_string(legacy::to_string(v))); break;
      case FieldType::Color:
        out.set(name, JsonValue::make_string(String::format("#%02X%02X%02X%02X", v.color.r, v.color.g,
                                                            v.color.b, v.color.a)));
        break;
      case FieldType::Vector2:
      case FieldType::Size: {
        JsonValue a = JsonValue::make_array();
        a.push(JsonValue::make_number((f64)v.vec.x));
        a.push(JsonValue::make_number((f64)v.vec.y));
        out.set(name, move(a));
        break;
      }
      case FieldType::TimeSpan: {
        String key = String::format("%s%s", f.name.c_str(), RECORD_JSON_TIME_SUFFIX);
        if (out.find(key)) return fail(error, String::format("%s: duplicate field '%s'", r.name.c_str(), key.c_str()));
        if (v.ticks % TICKS_PER_MS == 0) out.set(key, JsonValue::make_int(v.ticks / TICKS_PER_MS));
        else out.set(key, JsonValue::make_number((f64)v.ticks / (f64)TICKS_PER_MS));
        break;
      }
      default:
        return fail(error, String::format("%s.%s: unsupported field type", r.name.c_str(), f.name.c_str()));
    }
  }
  if (!r.children.empty()) {
    JsonValue kids = JsonValue::make_array();
    for (const Record& c : r.children) {
      JsonValue cj;
      if (!record_to_json(c, cj, error)) return false;
      kids.push(move(cj));
    }
    out.set(RECORD_JSON_CHILDREN_KEY, move(kids));
  }
  return true;
}

bool record_from_json(const JsonValue& v, Record& out, String* error) {
  out = Record();
  if (!v.is_object()) return fail(error, String("record must be a JSON object"));
  const JsonValue* name = v.find(RECORD_JSON_NAME_KEY);
  if (!name || !name->is_string()) return fail(error, String("record is missing \"$record\""));
  out.name = name->as_string();

  for (const JsonValue::Member& m : v.members()) {
    StrView key = m.key;
    const JsonValue& val = m.value;
    if (key == RECORD_JSON_NAME_KEY) continue;
    if (key == RECORD_JSON_CHILDREN_KEY) {
      if (!val.is_array()) return fail(error, String::format("%s: \"$children\" must be an array", out.name.c_str()));
      out.children.reserve(val.size());
      for (u32 i = 0; i < val.size(); ++i)
        if (!record_from_json(val[i], out.children.push(), error)) return false;
      continue;
    }
    if (key.starts_with("$")) return fail(error, String::format("%s: unknown key '%s'", out.name.c_str(), m.key.c_str()));

    switch (val.type()) {
      case JsonType::Null: out.add(key, FieldValue()); break;
      case JsonType::Bool: out.add(key, FieldValue::boolean(val.as_bool())); break;
      case JsonType::Number:
        if (key.ends_with(RECORD_JSON_TIME_SUFFIX) && key.len > 2) {
          f64 ms = val.as_number();
          i64 ticks = val.is_int() ? val.as_int() * TICKS_PER_MS : (i64)(ms * (f64)TICKS_PER_MS + (ms < 0 ? -0.5 : 0.5));
          out.add(key.sub(0, key.len - 2), FieldValue::time_ticks(ticks));
        } else if (val.is_int()) {
          i64 n = val.as_int();
          out.add(key, (n >= INT32_MIN && n <= INT32_MAX) ? FieldValue::int32((i32)n) : FieldValue::int64(n));
        } else {
          out.add(key, FieldValue::float64(val.as_number()));
        }
        break;
      case JsonType::String: {
        StrView s = val.as_string();
        Color c;
        if (looks_like_hex_color(s) && legacy::parse_color(s, c)) out.add(key, FieldValue::rgba(c));
        else out.add(key, FieldValue::str(s));
        break;
      }
      case JsonType::Array:
        if (val.size() != 2 || !val[0].is_number() || !val[1].is_number())
          return fail(error, String::format("%s.%s: arrays must be [x, y] vectors", out.name.c_str(), m.key.c_str()));
        out.add(key, FieldValue::vector2(Vector2((f32)val[0].as_number(), (f32)val[1].as_number())));
        break;
      case JsonType::Object:
        return fail(error, String::format("%s.%s: nested objects are not fields; use \"$children\"",
                                          out.name.c_str(), m.key.c_str()));
    }
  }
  return true;
}

}  // namespace brain
