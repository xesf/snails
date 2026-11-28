#pragma once
// Minimal test runner: TEST(name) { CHECK(...); }  Run with ./snails_tests [name-filter].

#include <stdio.h>
#include <string.h>

namespace test {

typedef void (*TestFn)();
struct TestCase {
  const char* name;
  TestFn fn;
  TestCase* next;
};
TestCase*& registry();
int& failures();

struct Registrar {
  TestCase tc;
  Registrar(const char* name, TestFn fn) : tc{name, fn, registry()} { registry() = &tc; }
};

}  // namespace test

#define TEST(name)                                         \
  static void test_##name();                               \
  static test::Registrar reg_##name(#name, test_##name);   \
  static void test_##name()

#define CHECK(cond)                                                          \
  do {                                                                       \
    if (!(cond)) {                                                           \
      fprintf(stderr, "  %s:%d: CHECK failed: %s\n", __FILE__, __LINE__, #cond); \
      ++test::failures();                                                    \
    }                                                                        \
  } while (0)

#define CHECK_STR(a, b) CHECK(strcmp((a), (b)) == 0)

// Path to the repository root, set by CMake.
#ifndef SNAILS_SOURCE_DIR
#define SNAILS_SOURCE_DIR "."
#endif
