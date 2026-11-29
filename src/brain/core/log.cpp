#include "core/log.h"

#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>

namespace brain {

#ifdef __vita__
#include <psp2/io/stat.h>
#include <psp2/kernel/processmgr.h>
// stdout and stderr go nowhere on a Vita: every line is also appended to a file the user can read over USB.
static FILE* vita_log() {
  static FILE* f = nullptr;
  static bool tried = false;
  if (!tried) {
    tried = true;
    sceIoMkdir("ux0:data/snails", 0777);
    f = fopen("ux0:data/snails/log.txt", "w");
  }
  return f;
}
#endif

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
#ifdef __vita__
  if (FILE* f = vita_log()) {
    fprintf(f, "%7.2f [%s] ", (double)sceKernelGetProcessTimeWide() * 1e-6, names[(int)level]);
    va_start(args, fmt);
    vfprintf(f, fmt, args);
    va_end(args);
    fputc('\n', f);
    fflush(f);
  }
#endif
}

void assert_fail(const char* expr, const char* file, int line) {
  fprintf(stderr, "assertion failed: %s (%s:%d)\n", expr, file, line);
  abort();
}

}  // namespace brain
