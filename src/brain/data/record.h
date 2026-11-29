#pragma once
// Record tree: the port of BrainEngine's DataFileRecord / DataFileField.
//
// The original stores values loosely (XML gives strings, binary gives typed values) and converts
// at read time in GetFieldValue<T>. The get_* methods here reproduce those conversions exactly,
// including the quirks (decimal comma, bool.TryParse, TimeSpan.Parse, "{R:.. G:.. B:.. A:..}"),
// so ported FromDataFileRecord code behaves the same whatever the source format.

#include "core/array.h"
#include "core/math.h"
#include "core/str.h"

namespace brain {

// Numbering matches TwoBrainsGames.BrainEngine.Data.DataFiles.FieldType (used by .bdf files).
enum class FieldType : u8 {
  NotSupported = 0, Null = 1, Str = 2, Int = 3, Float = 4, Bool = 5, Double = 6, Char = 7,
  Long = 8, TimeSpan = 9, Color = 10, Vector2 = 11, Size = 12,
};

constexpr i64 TICKS_PER_MS = 10000;  // .NET TimeSpan ticks are 100 ns

struct FieldValue {
  FieldType type = FieldType::Null;
  union {
    i64 i;       // Int, Long
    f32 f;       // Float
    f64 d;       // Double
    bool b;      // Bool
    u32 ch;      // Char (code point)
    i64 ticks;   // TimeSpan
    Color color;
    Vector2 vec; // Vector2, Size
  };
  String s;      // Str

  FieldValue() : i(0) {}
  static FieldValue str(StrView v) { FieldValue f; f.type = FieldType::Str; f.s = v; return f; }
  static FieldValue int32(i32 v) { FieldValue f; f.type = FieldType::Int; f.i = v; return f; }
  static FieldValue int64(i64 v) { FieldValue f; f.type = FieldType::Long; f.i = v; return f; }
  static FieldValue float32(f32 v) { FieldValue f; f.type = FieldType::Float; f.f = v; return f; }
  static FieldValue float64(f64 v) { FieldValue f; f.type = FieldType::Double; f.d = v; return f; }
  static FieldValue boolean(bool v) { FieldValue f; f.type = FieldType::Bool; f.b = v; return f; }
  static FieldValue character(u32 cp) { FieldValue f; f.type = FieldType::Char; f.ch = cp; return f; }
  static FieldValue time_ticks(i64 t) { FieldValue f; f.type = FieldType::TimeSpan; f.ticks = t; return f; }
  static FieldValue rgba(Color c) { FieldValue f; f.type = FieldType::Color; f.color = c; return f; }
  static FieldValue vector2(Vector2 v) { FieldValue f; f.type = FieldType::Vector2; f.vec = v; return f; }
};

struct Field {
  String name;
  FieldValue value;
};

class Record {
 public:
  String name;
  Array<Field> fields;
  Array<Record> children;

  Record() = default;
  explicit Record(StrView n) : name(n) {}

  const Field* field(StrView field_name) const;
  bool has(StrView field_name) const { return field(field_name) != nullptr; }
  Field& add(StrView field_name, FieldValue v);
  Record& add_child(StrView child_name);
  const Record* child(StrView child_name) const;  // first child with that name
  // DataFileRecord.SelectRecords: children matching a path of names separated by '\\' or '/'
  // ("Frames\\Frame" = every Frame child of every Frames child), in document order.
  void select(StrView path, Array<const Record*>& out) const;
  const Record* select_first(StrView path) const;
  // DataFileRecord.SelectRecord (singular), quirk included: every path segment but the last is ignored,
  // so "Game\\X" finds the first X two levels down under any child, in file order.
  const Record* select_record(StrView path) const;

  // GetFieldValue<T>(name, default). ok (optional) is false when the field exists but cannot be
  // converted; the C# code threw in that case.
  String get_string(StrView n, StrView def = StrView(), bool* ok = nullptr) const;
  i32 get_int(StrView n, i32 def = 0, bool* ok = nullptr) const;
  i64 get_long(StrView n, i64 def = 0, bool* ok = nullptr) const;
  f32 get_float(StrView n, f32 def = 0, bool* ok = nullptr) const;
  f64 get_double(StrView n, f64 def = 0, bool* ok = nullptr) const;
  bool get_bool(StrView n, bool def = false, bool* ok = nullptr) const;
  u32 get_char(StrView n, u32 def = 0, bool* ok = nullptr) const;
  i64 get_time_ticks(StrView n, i64 def = 0, bool* ok = nullptr) const;
  i64 get_time_ms(StrView n, i64 def = 0, bool* ok = nullptr) const;
  Color get_color(StrView n, Color def = Color(), bool* ok = nullptr) const;
  Vector2 get_vector2(StrView n, Vector2 def = Vector2(), bool* ok = nullptr) const;
  i32 get_flags(StrView n, i32 def = 0, bool* ok = nullptr) const;
};

// Value conversions with C# semantics. Each returns false where .NET would throw.
namespace legacy {
String to_string(const FieldValue& v);  // object.ToString() with invariant culture
bool to_int(const FieldValue& v, i32& out);
bool to_long(const FieldValue& v, i64& out);
bool to_float(const FieldValue& v, f32& out);
bool to_double(const FieldValue& v, f64& out);
bool to_bool(const FieldValue& v, bool& out);
bool to_char(const FieldValue& v, u32& out);
bool to_time_ticks(const FieldValue& v, i64& out);
bool to_color(const FieldValue& v, Color& out);
bool to_vector2(const FieldValue& v, Vector2& out);
bool to_flags(const FieldValue& v, i32& out);

// String parsers used above, exposed for the importer.
bool parse_int(StrView s, i64& out);         // Convert.ToInt64(string): whitespace and sign allowed
bool parse_float(StrView s, f64& out);       // DataFileRecord.ParseFloat: ',' and '.' are decimal points
bool parse_bool(StrView s, bool& out);       // bool.TryParse
bool parse_timespan(StrView s, i64& ticks);  // TimeSpan.Parse ("[-][d.]hh:mm[:ss[.fffffff]]" or "d")
bool parse_color(StrView s, Color& out);     // "{R:0 G:0 B:0 A:255}" and "#RRGGBBAA"
String format_timespan(i64 ticks);           // TimeSpan.ToString() ("c" format)
}  // namespace legacy

}  // namespace brain
