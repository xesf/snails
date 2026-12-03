#pragma once

// The printf format-check archetype: with MinGW, plain "printf" means Microsoft's rules, which reject %lld; the port
// builds with ANSI stdio there (__USE_MINGW_ANSI_STDIO), which is "gnu_printf".
#if defined(__MINGW32__)
#define SNAILS_PRINTF gnu_printf
#else
#define SNAILS_PRINTF printf
#endif
// Basic types and helpers shared by all engine code.

#include <stddef.h>
#include <stdint.h>
#include <new>  // placement new only

namespace brain {

typedef int8_t   i8;
typedef int16_t  i16;
typedef int32_t  i32;
typedef int64_t  i64;
typedef uint8_t  u8;
typedef uint16_t u16;
typedef uint32_t u32;
typedef uint64_t u64;
typedef float    f32;
typedef double   f64;

template <typename T, size_t N>
constexpr size_t countof(const T (&)[N]) { return N; }

template <typename T> inline T&& move(T& v) { return static_cast<T&&>(v); }
template <typename T> inline void swap(T& a, T& b) { T t = move(a); a = move(b); b = move(t); }
template <typename T> constexpr T min(T a, T b) { return a < b ? a : b; }
template <typename T> constexpr T max(T a, T b) { return a > b ? a : b; }
template <typename T> constexpr T clamp(T v, T lo, T hi) { return v < lo ? lo : (v > hi ? hi : v); }

void assert_fail(const char* expr, const char* file, int line);

}  // namespace brain

#define BRAIN_ASSERT(x) \
  do { if (!(x)) ::brain::assert_fail(#x, __FILE__, __LINE__); } while (0)
