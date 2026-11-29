#pragma once
// Enum.Parse for the game's data: a name, a comma-separated list of [Flags] names, or a number.

#include "core/str.h"

namespace snails {

struct EnumName {
  const char* name;
  brain::i64 value;
};

// Returns `def` (and logs) when a part matches nothing.
brain::i64 parse_enum(brain::StrView text, const EnumName* names, brain::u32 count, bool ignore_case, brain::i64 def);
const char* enum_name(brain::i64 value, const EnumName* names, brain::u32 count);  // first match, or nullptr

template <typename E, brain::u32 N>
E parse_enum(brain::StrView text, const EnumName (&names)[N], bool ignore_case, E def) {
  return (E)parse_enum(text, names, N, ignore_case, (brain::i64)def);
}

}  // namespace snails
