#include "core/log.h"

#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>

namespace brain {

static LogLevel g_level = LogLevel::Info;

void log_set_level(LogLevel level) { g_level = level; }

void log_write(LogLevel level, const char* fmt, ...) {
  if (level < g_level) return;
  static const char* names[] = {"debug", "info", "warn", "error"};
  FILE* out = level >= LogLevel::Warn ? stderr : stdout;
  fprintf(out, "[%s] ", names[(int)level]);
  va_list args;
  va_start(args, fmt);
  vfprintf(out, fmt, args);
  va_end(args);
  fputc('\n', out);
}

void assert_fail(const char* expr, const char* file, int line) {
  fprintf(stderr, "assertion failed: %s (%s:%d)\n", expr, file, line);
  abort();
}

}  // namespace brain
