#pragma once
// Legacy XML -> typed record conversion. Legacy files store every value as a string and the C# code
// picks the type when reading (GetFieldValue<T>). legacy_schema.inc lists the types the code reads
// each field name as; a value is only typed when every such read gives the same result as before,
// so the import is lossless for the game by construction.

#include "data/record.h"

namespace snailsc {

enum LegacyType : brain::u32 {
  LT_STR = 1 << 0, LT_INT = 1 << 1, LT_LONG = 1 << 2, LT_FLOAT = 1 << 3, LT_DOUBLE = 1 << 4,
  LT_BOOL = 1 << 5, LT_CHAR = 1 << 6, LT_TIME = 1 << 7, LT_COLOR = 1 << 8, LT_VEC2 = 1 << 9,
  LT_FLAGS = 1 << 10,
};

// Types the original code reads this field name as (0 = not read by literal name).
brain::u32 legacy_field_types(brain::StrView field_name);

// True if every read the game does (per mask) gives the same answer for both values.
// Reads that fail on the original value are ignored: the game would have thrown there.
bool legacy_values_equivalent(const brain::FieldValue& original, const brain::FieldValue& converted,
                              brain::u32 mask);

struct TypingStats {
  brain::u32 typed = 0;
  brain::u32 kept_string = 0;    // known field, value kept as string (for example "2,5" read as text)
  brain::u32 unknown_field = 0;  // field never read by literal name: kept as string
};

// Converts the Str fields of rec (recursively) to typed values where that is lossless.
void legacy_type_record(brain::Record& rec, TypingStats& stats);

// Compares a typed record tree against the original all-string tree. Returns false and a
// description of the first difference.
bool legacy_records_equivalent(const brain::Record& original, const brain::Record& converted,
                               brain::String& where);

}  // namespace snailsc
