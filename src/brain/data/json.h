#pragma once
// Strict JSON (RFC 8259) reader and writer. Objects keep key order so files diff cleanly.

#include "core/array.h"
#include "core/str.h"

namespace brain {

enum class JsonType : u8 { Null, Bool, Number, String, Array, Object };

class JsonValue {
 public:
  struct Member;

  JsonValue() = default;
  static JsonValue make_bool(bool b) { JsonValue v; v.type_ = JsonType::Bool; v.bool_ = b; return v; }
  static JsonValue make_int(i64 n) { JsonValue v; v.type_ = JsonType::Number; v.num_ = (f64)n; v.int_ = n; v.is_int_ = true; return v; }
  static JsonValue make_number(f64 n);
  static JsonValue make_string(StrView s) { JsonValue v; v.type_ = JsonType::String; v.str_ = s; return v; }
  static JsonValue make_array() { JsonValue v; v.type_ = JsonType::Array; return v; }
  static JsonValue make_object() { JsonValue v; v.type_ = JsonType::Object; return v; }

  JsonType type() const { return type_; }
  bool is_null() const { return type_ == JsonType::Null; }
  bool is_bool() const { return type_ == JsonType::Bool; }
  bool is_number() const { return type_ == JsonType::Number; }
  bool is_int() const { return type_ == JsonType::Number && is_int_; }
  bool is_string() const { return type_ == JsonType::String; }
  bool is_array() const { return type_ == JsonType::Array; }
  bool is_object() const { return type_ == JsonType::Object; }

  bool as_bool(bool def = false) const { return is_bool() ? bool_ : def; }
  f64 as_number(f64 def = 0) const { return is_number() ? num_ : def; }
  i64 as_int(i64 def = 0) const { return is_number() ? (is_int_ ? int_ : (i64)num_) : def; }
  StrView as_string() const { return is_string() ? str_.view() : StrView(); }

  // Arrays
  u32 size() const { return is_array() ? items_.size() : (is_object() ? members_.size() : 0); }
  const JsonValue& operator[](u32 i) const { return items_[i]; }
  JsonValue& operator[](u32 i) { return items_[i]; }
  JsonValue& push(JsonValue v) { return items_.push(move(v)); }

  // Objects
  const JsonValue* find(StrView key) const;
  JsonValue& set(StrView key, JsonValue v);  // replaces an existing key in place
  const Array<Member>& members() const { return members_; }

 private:
  JsonType type_ = JsonType::Null;
  bool bool_ = false;
  bool is_int_ = false;
  f64 num_ = 0;
  i64 int_ = 0;
  String str_;
  Array<JsonValue> items_;
  Array<Member> members_;
};

struct JsonValue::Member {
  String key;
  JsonValue value;
};

struct JsonParseResult {
  bool ok = false;
  String error;  // "line L, column C: message"
};

JsonParseResult json_parse(StrView text, JsonValue& out);

struct JsonWriteOptions {
  // Arrays whose items are all scalars are written on one line (tile grids, rects, vectors).
  bool inline_scalar_arrays = true;
  u32 indent = 2;
};

void json_write(const JsonValue& v, String& out, const JsonWriteOptions& opts = JsonWriteOptions());

}  // namespace brain
