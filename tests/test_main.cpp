#include "test.h"

namespace test {
TestCase*& registry() { static TestCase* head = nullptr; return head; }
int& failures() { static int n = 0; return n; }
}  // namespace test

int main(int argc, char** argv) {
  const char* filter = argc > 1 ? argv[1] : nullptr;
  // Registration prepends; reverse so tests run in file order.
  test::TestCase* list = nullptr;
  for (test::TestCase* t = test::registry(); t;) {
    test::TestCase* next = t->next;
    t->next = list;
    list = t;
    t = next;
  }
  int ran = 0, failed_tests = 0;
  for (test::TestCase* t = list; t; t = t->next) {
    if (filter && !strstr(t->name, filter)) continue;
    int before = test::failures();
    t->fn();
    ++ran;
    bool ok = test::failures() == before;
    if (!ok) ++failed_tests;
    printf("%s %s\n", ok ? "  ok  " : "  FAIL", t->name);
  }
  printf("%d tests, %d failed\n", ran, failed_tests);
  return failed_tests ? 1 : 0;
}
