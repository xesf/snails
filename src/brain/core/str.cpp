#include "core/str.h"

#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>

namespace brain {

StrView StrView::sub(u32 start, u32 n) const {
  if (start > len) start = len;
  if (n > len - start) n = len - start;
  return StrView(ptr + start, n);
}

static bool is_space(char c) { return c == ' ' || c == '\t' || c == '\r' || c == '\n'; }

StrView StrView::trim() const {
  u32 a = 0, b = len;
  while (a < b && is_space(ptr[a])) ++a;
  while (b > a && is_space(ptr[b - 1])) --b;
  return StrView(ptr + a, b - a);
}

i32 StrView::find(char c, u32 from) const {
  for (u32 i = from; i < len; ++i)
    if (ptr[i] == c) return (i32)i;
  return -1;
}

static char lower(char c) { return (c >= 'A' && c <= 'Z') ? (char)(c - 'A' + 'a') : c; }

bool StrView::equals_nocase(StrView o) const {
  if (len != o.len) return false;
  for (u32 i = 0; i < len; ++i)
    if (lower(ptr[i]) != lower(o.ptr[i])) return false;
  return true;
}

String::~String() { free(data_); }

String& String::operator=(String&& o) noexcept {
  if (this != &o) {
    free(data_);
    data_ = o.data_; len_ = o.len_; cap_ = o.cap_;
    o.data_ = nullptr; o.len_ = o.cap_ = 0;
  }
  return *this;
}

void String::reserve(u32 n) {
  if (n + 1 <= cap_) return;
  u32 nc = cap_ ? cap_ : 16;
  while (nc < n + 1) nc *= 2;
  char* nd = (char*)realloc(data_, nc);
  BRAIN_ASSERT(nd);
  data_ = nd;
  cap_ = nc;
}

void String::assign(const char* s, u32 n) {
  reserve(n);
  if (n) memmove(data_, s, n);
  len_ = n;
  data_[len_] = 0;
}

void String::append(const char* s, u32 n) {
  reserve(len_ + n);
  if (n) memcpy(data_ + len_, s, n);
  len_ += n;
  data_[len_] = 0;
}

static void vappendf(String& s, const char* fmt, va_list args) {
  char buf[512];
  va_list copy;
  va_copy(copy, args);
  int n = vsnprintf(buf, sizeof buf, fmt, copy);
  va_end(copy);
  if (n < 0) return;
  if ((size_t)n < sizeof buf) {
    s.append(buf, (u32)n);
    return;
  }
  char* big = (char*)malloc((size_t)n + 1);
  vsnprintf(big, (size_t)n + 1, fmt, args);
  s.append(big, (u32)n);
  free(big);
}

void String::appendf(const char* fmt, ...) {
  va_list args;
  va_start(args, fmt);
  vappendf(*this, fmt, args);
  va_end(args);
}

String String::format(const char* fmt, ...) {
  String s;
  va_list args;
  va_start(args, fmt);
  vappendf(s, fmt, args);
  va_end(args);
  return s;
}

u32 utf8_encode(u32 cp, char* out) {
  if (cp < 0x80) { out[0] = (char)cp; return 1; }
  if (cp < 0x800) {
    out[0] = (char)(0xC0 | (cp >> 6));
    out[1] = (char)(0x80 | (cp & 0x3F));
    return 2;
  }
  if (cp < 0x10000) {
    out[0] = (char)(0xE0 | (cp >> 12));
    out[1] = (char)(0x80 | ((cp >> 6) & 0x3F));
    out[2] = (char)(0x80 | (cp & 0x3F));
    return 3;
  }
  out[0] = (char)(0xF0 | (cp >> 18));
  out[1] = (char)(0x80 | ((cp >> 12) & 0x3F));
  out[2] = (char)(0x80 | ((cp >> 6) & 0x3F));
  out[3] = (char)(0x80 | (cp & 0x3F));
  return 4;
}

String text_to_utf8(const u8* b, u32 n) {
  bool le = n >= 2 && b[0] == 0xFF && b[1] == 0xFE;
  bool be = n >= 2 && b[0] == 0xFE && b[1] == 0xFF;
  if (!le && !be) {
    if (n >= 3 && b[0] == 0xEF && b[1] == 0xBB && b[2] == 0xBF) return String((const char*)b + 3, n - 3);
    return String((const char*)b, n);
  }
  String out;
  for (u32 i = 2; i + 1 < n; i += 2) {
    u32 u = le ? (u32)(b[i] | (b[i + 1] << 8)) : (u32)((b[i] << 8) | b[i + 1]);
    if (u >= 0xD800 && u < 0xDC00 && i + 3 < n) {
      u32 lo = le ? (u32)(b[i + 2] | (b[i + 3] << 8)) : (u32)((b[i + 2] << 8) | b[i + 3]);
      if (lo >= 0xDC00 && lo < 0xE000) {
        u = 0x10000 + ((u - 0xD800) << 10) + (lo - 0xDC00);
        i += 2;
      }
    }
    char tmp[4];
    out.append(tmp, utf8_encode(u, tmp));
  }
  return out;
}

void append_double(String& out, f64 v) {
  char buf[40];
  for (int prec = 1; prec <= 17; ++prec) {
    snprintf(buf, sizeof buf, "%.*g", prec, v);
    if (strtod(buf, nullptr) == v) break;
  }
  out.append(buf, (u32)strlen(buf));
}

String cs_format(StrView fmt, const FormatArg* args, u32 count) {
  String out;
  for (u32 i = 0; i < fmt.len; ++i) {
    char c = fmt[i];
    if (c == '{' && i + 1 < fmt.len && fmt[i + 1] == '{') { out.append("{"); ++i; continue; }
    if (c == '}' && i + 1 < fmt.len && fmt[i + 1] == '}') { out.append("}"); ++i; continue; }
    if (c != '{') { out.append(fmt.sub(i, 1)); continue; }
    u32 j = i + 1, idx = 0, width = 0;
    bool digits = false;
    while (j < fmt.len && fmt[j] >= '0' && fmt[j] <= '9') { idx = idx * 10 + (u32)(fmt[j] - '0'); ++j; digits = true; }
    if (j < fmt.len && fmt[j] == ':') {
      ++j;
      while (j < fmt.len && fmt[j] == '0') { ++width; ++j; }
    }
    if (!digits || j >= fmt.len || fmt[j] != '}' || idx >= count) {  // not a placeholder: keep the text
      out.append(fmt.sub(i, 1));
      continue;
    }
    const FormatArg& a = args[idx];
    if (a.is_int) {
      String num = String::format("%lld", (long long)(a.i < 0 ? -a.i : a.i));
      if (a.i < 0) out.append("-");
      for (u32 k = num.size(); k < width; ++k) out.append("0");
      out.append(num);
    } else {
      out.append(a.s);
    }
    i = j;
  }
  return out;
}

}  // namespace brain
