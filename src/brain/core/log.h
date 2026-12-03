#pragma once
#include "core/types.h"

namespace brain {

enum class LogLevel { Debug, Info, Warn, Error };

void log_set_level(LogLevel level);
void log_write(LogLevel level, const char* fmt, ...)
#if defined(__GNUC__)
    __attribute__((format(SNAILS_PRINTF, 2, 3)))
#endif
    ;

}  // namespace brain

#define BRAIN_LOG_DEBUG(...) ::brain::log_write(::brain::LogLevel::Debug, __VA_ARGS__)
#define BRAIN_LOG_INFO(...)  ::brain::log_write(::brain::LogLevel::Info, __VA_ARGS__)
#define BRAIN_LOG_WARN(...)  ::brain::log_write(::brain::LogLevel::Warn, __VA_ARGS__)
#define BRAIN_LOG_ERROR(...) ::brain::log_write(::brain::LogLevel::Error, __VA_ARGS__)
