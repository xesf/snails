#include <string.h>

#include "content/formats.h"
#include "core/hashmap.h"

namespace brain {

namespace {

void put32(Array<u8>& b, u32 off, u32 v) { for (int i = 0; i < 4; ++i) b[off + i] = (u8)(v >> (i * 8)); }
void put16(Array<u8>& b, u32 off, u16 v) { b[off] = (u8)v; b[off + 1] = (u8)(v >> 8); }
void put64(Array<u8>& b, u32 off, u64 v) { put32(b, off, (u32)v); put32(b, off + 4, (u32)(v >> 32)); }
u32 get32(const u8* p) { return (u32)p[0] | ((u32)p[1] << 8) | ((u32)p[2] << 16) | ((u32)p[3] << 24); }
u16 get16(const u8* p) { return (u16)(p[0] | (p[1] << 8)); }
u64 get64(const u8* p) { return (u64)get32(p) | ((u64)get32(p + 4) << 32); }

struct StringTable {
  Array<u8> bytes;
  StrMap<u32> offsets;
  u32 add(StrView s) {
    if (u32* o = offsets.find(s)) return *o;
    u32 off = bytes.size();
    for (int i = 0; i < 4; ++i) bytes.push((u8)(s.len >> (i * 8)));
    for (u32 i = 0; i < s.len; ++i) bytes.push((u8)s[i]);
    bytes.push(0);
    offsets.set(s, off);
    return off;
  }
};

u64 encode_value(const FieldValue& v, StringTable& strings) {
  switch (v.type) {
    case FieldType::Str: return strings.add(v.s);
    case FieldType::Int:
    case FieldType::Long: return (u64)v.i;
    case FieldType::Float: { f64 d = (f64)v.f; u64 b; memcpy(&b, &d, 8); return b; }
    case FieldType::Double: { u64 b; memcpy(&b, &v.d, 8); return b; }
    case FieldType::Bool: return v.b ? 1 : 0;
    case FieldType::Char: return v.ch;
    case FieldType::TimeSpan: return (u64)v.ticks;
    case FieldType::Color:
      return (u64)v.color.r | ((u64)v.color.g << 8) | ((u64)v.color.b << 16) | ((u64)v.color.a << 24);
    case FieldType::Vector2:
    case FieldType::Size: {
      u32 x, y;
      memcpy(&x, &v.vec.x, 4);
      memcpy(&y, &v.vec.y, 4);
      return (u64)x | ((u64)y << 32);
    }
    default: return 0;
  }
}

}  // namespace

void rec1_encode(const Record& root, Array<u8>& out) {
  // Breadth-first order so every record's children are contiguous.
  Array<const Record*> order;
  order.push(&root);
  Array<u32> first_child;  // index of first child per record, in order[]
  u32 field_total = 0;
  for (u32 i = 0; i < order.size(); ++i) {
    const Record* r = order[i];
    first_child.push(order.size());
    field_total += r->fields.size();
    for (const Record& c : r->children) order.push(&c);
  }
  StringTable strings;
  const u32 header = 24, rec_size = 16, field_size = 16;
  u32 rec_off = header, field_off = rec_off + order.size() * rec_size;
  u32 str_off = field_off + field_total * field_size;
  out.clear();
  out.resize(str_off);

  u32 next_field = 0;
  for (u32 i = 0; i < order.size(); ++i) {
    const Record& r = *order[i];
    BRAIN_ASSERT(r.fields.size() <= 0xFFFF && r.children.size() <= 0xFFFF);
    u32 o = rec_off + i * rec_size;
    put32(out, o, strings.add(r.name));
    put16(out, o + 4, (u16)r.fields.size());
    put16(out, o + 6, (u16)r.children.size());
    put32(out, o + 8, next_field);
    put32(out, o + 12, first_child[i]);
    for (const Field& f : r.fields) {
      u32 fo = field_off + next_field * field_size;
      put32(out, fo, strings.add(f.name));
      out[fo + 4] = (u8)f.value.type;
      out[fo + 5] = out[fo + 6] = out[fo + 7] = 0;
      put64(out, fo + 8, encode_value(f.value, strings));
      ++next_field;
    }
  }
  put32(out, 0, REC1_MAGIC);
  put32(out, 4, REC1_VERSION);
  put32(out, 8, order.size());
  put32(out, 12, field_total);
  put32(out, 16, strings.bytes.size());
  put32(out, 20, 0);
  for (u8 b : strings.bytes) out.push(b);
}

namespace {

struct Decoder {
  const u8* data;
  u32 size;
  u32 record_count, field_count, strings_size;
  u32 rec_off, field_off, str_off;
  String* error;

  bool fail(const char* msg) {
    if (error) *error = msg;
    return false;
  }
  bool str(u32 off, String& out) {
    if (off > strings_size || strings_size - off < 5) return fail("REC1: string offset out of range");
    u32 len = get32(data + str_off + off);
    if (len > strings_size - off - 5) return fail("REC1: string length out of range");
    out = String((const char*)data + str_off + off + 4, len);
    return true;
  }
  bool record(u32 index, Record& out, int depth) {
    if (index >= record_count || depth > 256) return fail("REC1: bad record index");
    const u8* r = data + rec_off + index * 16;
    u32 nfields = get16(r + 4), nchildren = get16(r + 6);
    u32 ffirst = get32(r + 8), cfirst = get32(r + 12);
    if (!str(get32(r), out.name)) return false;
    if (ffirst > field_count || nfields > field_count - ffirst) return fail("REC1: bad field range");
    if (cfirst > record_count || nchildren > record_count - cfirst || (nchildren && cfirst <= index))
      return fail("REC1: bad child range");
    out.fields.reserve(nfields);
    for (u32 k = 0; k < nfields; ++k) {
      const u8* f = data + field_off + (ffirst + k) * 16;
      Field& fld = out.fields.push();
      if (!str(get32(f), fld.name)) return false;
      u64 v = get64(f + 8);
      FieldValue& val = fld.value;
      val.type = (FieldType)f[4];
      switch (val.type) {
        case FieldType::Null: break;
        case FieldType::Str: if (!str((u32)v, val.s)) return false; break;
        case FieldType::Int:
        case FieldType::Long: val.i = (i64)v; break;
        case FieldType::Float: { f64 d; memcpy(&d, &v, 8); val.f = (f32)d; break; }
        case FieldType::Double: memcpy(&val.d, &v, 8); break;
        case FieldType::Bool: val.b = v != 0; break;
        case FieldType::Char: val.ch = (u32)v; break;
        case FieldType::TimeSpan: val.ticks = (i64)v; break;
        case FieldType::Color: val.color = Color((u8)v, (u8)(v >> 8), (u8)(v >> 16), (u8)(v >> 24)); break;
        case FieldType::Vector2:
        case FieldType::Size: {
          u32 x = (u32)v, y = (u32)(v >> 32);
          memcpy(&val.vec.x, &x, 4);
          memcpy(&val.vec.y, &y, 4);
          break;
        }
        default: return fail("REC1: unknown field type");
      }
    }
    out.children.reserve(nchildren);
    for (u32 k = 0; k < nchildren; ++k)
      if (!record(cfirst + k, out.children.push(), depth + 1)) return false;
    return true;
  }
};

}  // namespace

bool rec1_decode(const u8* data, u32 size, Record& out, String* error) {
  out = Record();
  Decoder d{data, size, 0, 0, 0, 0, 0, 0, error};
  if (size < 24 || get32(data) != REC1_MAGIC) return d.fail("REC1: bad magic");
  if (get32(data + 4) != REC1_VERSION) return d.fail("REC1: unsupported version");
  d.record_count = get32(data + 8);
  d.field_count = get32(data + 12);
  d.strings_size = get32(data + 16);
  d.rec_off = 24;
  u64 field_off = 24 + (u64)d.record_count * 16;
  u64 str_off = field_off + (u64)d.field_count * 16;
  if (d.record_count == 0 || str_off + d.strings_size != size) return d.fail("REC1: section sizes do not match");
  d.field_off = (u32)field_off;
  d.str_off = (u32)str_off;
  return d.record(0, out, 0);
}

}  // namespace brain
