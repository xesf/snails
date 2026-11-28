#include "data/record_io.h"

namespace brain {

namespace {

enum BlockId : u32 {
  HEADER_START = 0xA001, RECORD_START = 0xA002, FIELD_START = 0xA003,
  HEADER_END = 0xF001, RECORD_END = 0xF002, FIELD_END = 0xF003,
};
const char* const FILE_STAMP = "BRAINEBINARYDATAFILE";

struct Reader {
  const u8* p;
  u32 n;
  u32 pos = 0;
  bool ok = true;

  bool need(u32 k) {
    if (!ok || pos + k > n) ok = false;
    return ok;
  }
  u8 u8v() { return need(1) ? p[pos++] : 0; }
  i32 i32v() {
    if (!need(4)) return 0;
    u32 v = (u32)p[pos] | ((u32)p[pos + 1] << 8) | ((u32)p[pos + 2] << 16) | ((u32)p[pos + 3] << 24);
    pos += 4;
    return (i32)v;
  }
  i64 i64v() {
    u64 lo = (u32)i32v(), hi = (u32)i32v();
    return (i64)(lo | (hi << 32));
  }
  f64 f64v() {
    u64 bits = (u64)i64v();
    f64 d;
    memcpy(&d, &bits, 8);
    return d;
  }
  // BinaryReader.ReadString: 7-bit encoded byte length, then UTF-8.
  String str() {
    u32 len = 0, shift = 0;
    for (;;) {
      u8 b = u8v();
      if (!ok || shift > 28) { ok = false; return String(); }
      len |= (u32)(b & 0x7F) << shift;
      shift += 7;
      if (!(b & 0x80)) break;
    }
    if (!need(len)) return String();
    String s((const char*)p + pos, len);
    pos += len;
    return s;
  }
  // BinaryReader.ReadChar: one UTF-8 encoded character.
  u32 utf8_char() {
    u8 b0 = u8v();
    if (b0 < 0x80) return b0;
    int extra = (b0 & 0xE0) == 0xC0 ? 1 : (b0 & 0xF0) == 0xE0 ? 2 : 3;
    u32 cp = b0 & (0x3F >> extra);
    for (int i = 0; i < extra; ++i) cp = (cp << 6) | (u8v() & 0x3Fu);
    return cp;
  }
};

bool read_field(Reader& r, Field& f) {
  if ((u32)r.i32v() != FIELD_START) return false;
  f.name = r.str();
  FieldType type = (FieldType)r.i32v();
  switch (type) {
    case FieldType::Str: f.value = FieldValue::str(r.str()); break;
    case FieldType::Int: f.value = FieldValue::int32(r.i32v()); break;
    case FieldType::Long: f.value = FieldValue::int64(r.i64v()); break;
    case FieldType::Float:
    case FieldType::Double: f.value = FieldValue::float64(r.f64v()); break;  // both stored as double
    case FieldType::Bool: f.value = FieldValue::boolean(r.u8v() != 0); break;
    case FieldType::Char: f.value = FieldValue::character(r.utf8_char()); break;
    case FieldType::Color: {
      u8 c[4] = {r.u8v(), r.u8v(), r.u8v(), r.u8v()};
      f.value = FieldValue::rgba(Color(c[0], c[1], c[2], c[3]));
      break;
    }
    default: f.value = FieldValue(); break;  // the writer stores no payload for other types
  }
  return r.ok && (u32)r.i32v() == FIELD_END;
}

bool read_record(Reader& r, Record& rec, int depth) {
  if (depth > 256 || (u32)r.i32v() != RECORD_START) return false;
  rec.name = r.str();
  i32 child_count = r.i32v();
  i32 field_count = r.i32v();
  if (!r.ok || child_count < 0 || field_count < 0 || (u32)(child_count + field_count) > r.n) return false;
  rec.fields.reserve((u32)field_count);
  for (i32 i = 0; i < field_count; ++i)
    if (!read_field(r, rec.fields.push())) return false;
  rec.children.reserve((u32)child_count);
  for (i32 i = 0; i < child_count; ++i)
    if (!read_record(r, rec.children.push(), depth + 1)) return false;
  return r.ok && (u32)r.i32v() == RECORD_END;
}

struct Writer {
  Array<u8>& out;
  void u8v(u8 v) { out.push(v); }
  void i32v(i32 v) { for (int i = 0; i < 4; ++i) out.push((u8)((u32)v >> (i * 8))); }
  void i64v(i64 v) { i32v((i32)(u32)(u64)v); i32v((i32)(u32)((u64)v >> 32)); }
  void f64v(f64 d) { u64 bits; memcpy(&bits, &d, 8); i64v((i64)bits); }
  void str(StrView s) {
    u32 len = s.len;
    do {
      u8 b = len & 0x7F;
      len >>= 7;
      u8v(len ? (u8)(b | 0x80) : b);
    } while (len);
    for (u32 i = 0; i < s.len; ++i) u8v((u8)s[i]);
  }
};

void write_record(Writer& w, const Record& rec) {
  w.i32v(RECORD_START);
  w.str(rec.name);
  w.i32v((i32)rec.children.size());
  w.i32v((i32)rec.fields.size());
  for (const Field& f : rec.fields) {
    w.i32v(FIELD_START);
    w.str(f.name);
    const FieldValue& v = f.value;
    w.i32v((i32)v.type);
    switch (v.type) {
      case FieldType::Str: w.str(v.s); break;
      case FieldType::Int: w.i32v((i32)v.i); break;
      case FieldType::Long: w.i64v(v.i); break;
      case FieldType::Float: w.f64v((f64)v.f); break;
      case FieldType::Double: w.f64v(v.d); break;
      case FieldType::Bool: w.u8v(v.b ? 1 : 0); break;
      case FieldType::Char: {  // BinaryWriter.Write(char): the UTF-8 bytes, no length prefix
        char tmp[4];
        u32 n = utf8_encode(v.ch, tmp);
        for (u32 i = 0; i < n; ++i) w.u8v((u8)tmp[i]);
        break;
      }
      case FieldType::Color: w.u8v(v.color.r); w.u8v(v.color.g); w.u8v(v.color.b); w.u8v(v.color.a); break;
      default: break;  // TimeSpan, Vector2, Size: the original writer stores no payload either
    }
    w.i32v(FIELD_END);
  }
  for (const Record& c : rec.children) write_record(w, c);
  w.i32v(RECORD_END);
}

}  // namespace

bool record_load_bdf(const u8* data, u32 size, Record& out, String* error) {
  Reader r{data, size};
  out = Record();
  bool ok = (u32)r.i32v() == HEADER_START;
  r.i32v();  // version, ignored by the original reader
  ok = ok && r.str() == StrView(FILE_STAMP);
  bool has_root = r.i32v() == 1;
  ok = ok && r.ok && (u32)r.i32v() == HEADER_END;
  if (ok && has_root) ok = read_record(r, out, 0);
  if (!ok && error) *error = String::format("invalid binary data file near byte %u", r.pos);
  return ok;
}

void record_save_bdf(const Record& root, Array<u8>& out) {
  out.clear();
  Writer w{out};
  w.i32v(HEADER_START);
  w.i32v(1);
  w.str(FILE_STAMP);
  w.i32v(1);
  w.i32v(HEADER_END);
  write_record(w, root);
}

}  // namespace brain
