#pragma once
#include "data/record.h"

namespace snailsc {

// Loads any source data file into a record (legacy XML, record JSON, stage.json, loc.json, .bdf).
typedef bool (*LoadFn)(const char* path, brain::Record& out, brain::String& error);

// Asset path as the game names it: the path without extensions
// ("stages/ThemeA/ThemeA_01.stage.json" -> "stages/ThemeA/ThemeA_01").
brain::String asset_path_of(brain::StrView rel);

// Integrity checks over a source tree; prints findings. Returns 1 if there are errors.
int verify_sources(const char* src_dir, const LoadFn& load);

}  // namespace snailsc
