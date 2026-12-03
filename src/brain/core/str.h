#pragma once
// UTF-8 strings: StrView (non-owning) and String (owning, always NUL-terminated).

#include <string.h>
#include "core/types.h"

namespace brain {

// Clang's lifetime analysis (-Wdangling-gsl, on by default) then warns when a StrView outlives the
// String it views, such as `StrView v = record.get_string("x");`.
#if defined(__clang__)
#define BRAIN_GSL_POINTER [[gsl::Pointer(char)]]
#define BRAIN_GSL_OWNER [[gsl::Owner(char)]]
#else
#define BRAIN_GSL_POINTER
#define BRAIN_GSL_OWNER
#endif

struct BRAIN_GSL_POINTER StrView {
  const char* ptr = "";
  u32 len = 0;

  StrView() = default;
  StrView(const char* s) : ptr(s ? s : ""), len(s ? (u32)strlen(s) : 0) {}
  StrView(const char* s, u32 n) : ptr(s), len(n) {}

  char operator[](u32 i) const { return ptr[i]; }
  bool empty() const { return len == 0; }
  bool operator==(StrView o) const { return len == o.len && memcmp(ptr, o.ptr, len) == 0; }
  bool operator!=(StrView o) const { return !(*this == o); }
  StrView sub(u32 start, u32 n = 0xFFFFFFFFu) const;
  StrView trim() const;
  bool starts_with(StrView p) const { return len >= p.len && memcmp(ptr, p.ptr, p.len) == 0; }
  bool ends_with(StrView p) const { return len >= p.len && memcmp(ptr + len - p.len, p.ptr, p.len) == 0; }
  i32 find(char c, u32 from = 0) const;
  bool equals_nocase(StrView o) const;
};

class BRAIN_GSL_OWNER String {
 public:
  String() = default;
  String(StrView v) { assign(v.ptr, v.len); }
  String(const char* s) { assign(s, s ? (u32)strlen(s) : 0); }
  String(const char* s, u32 n) { assign(s, n); }
  String(const String& o) { assign(o.data_, o.len_); }
  String(String&& o) noexcept : data_(o.data_), len_(o.len_), cap_(o.cap_) {
    o.data_ = nullptr; o.len_ = o.cap_ = 0;
  }
  ~String();

  String& operator=(const String& o) { if (this != &o) assign(o.data_, o.len_); return *this; }
  String& operator=(String&& o) noexcept;
  String& operator=(StrView v) { assign(v.ptr, v.len); return *this; }
  String& operator=(const char* s) { return *this = StrView(s); }

  const char* c_str() const { return data_ ? data_ : ""; }
  u32 size() const { return len_; }
  bool empty() const { return len_ == 0; }
  operator StrView() const { return StrView(c_str(), len_); }
  StrView view() const { return StrView(c_str(), len_); }
  char operator[](u32 i) const { return data_[i]; }
  bool operator==(StrView o) const { return view() == o; }
  bool operator!=(StrView o) const { return view() != o; }

  void append(const char* s, u32 n);
  void append(StrView v) { append(v.ptr, v.len); }
  void push(char c) { append(&c, 1); }
  void appendf(const char* fmt, ...)
#if defined(__GNUC__)
      __attribute__((format(SNAILS_PRINTF, 2, 3)))
#endif
      ;
  void clear() { len_ = 0; if (data_) data_[0] = 0; }

  static String format(const char* fmt, ...)
#if defined(__GNUC__)
      __attribute__((format(SNAILS_PRINTF, 1, 2)))
#endif
      ;

 private:
  void assign(const char* s, u32 n);
  void reserve(u32 n);

  char* data_ = nullptr;
  u32 len_ = 0;
  u32 cap_ = 0;
};

// Encodes a code point as UTF-8 into out (needs 4 bytes). Returns bytes written.
u32 utf8_encode(u32 cp, char* out);

// Converts a file's bytes to UTF-8, handling UTF-8 and UTF-16 LE/BE byte order marks.
String text_to_utf8(const u8* bytes, u32 size);

// C#-compatible number formatting: shortest text that parses back to the same double.
void append_double(String& out, f64 v);

// .NET string.Format for the forms the game uses: {n}, {n:00} (zero-padded integers) and {{ }}.
struct FormatArg {
  bool is_int;
  i64 i = 0;
  StrView s;
  FormatArg(i32 v) : is_int(true), i(v) {}
  FormatArg(i64 v) : is_int(true), i(v) {}
  FormatArg(u32 v) : is_int(true), i(v) {}
  FormatArg(StrView v) : is_int(false), s(v) {}
  FormatArg(const char* v) : is_int(false), s(v) {}
  FormatArg(const String& v) : is_int(false), s(v.view()) {}
};
String cs_format(StrView fmt, const FormatArg* args, u32 count);
inline String cs_format(StrView fmt) { return cs_format(fmt, nullptr, 0); }
template <typename... A>
String cs_format(StrView fmt, const A&... a) {
  const FormatArg args[] = {FormatArg(a)...};
  return cs_format(fmt, args, (u32)sizeof...(A));
}

}  // namespace brain
