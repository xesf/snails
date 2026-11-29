#pragma once
// Desktop file helpers (tools, editor, tests). The game reads through the platform layer.

#include "core/array.h"
#include "core/str.h"

namespace brain {

bool file_read(const char* path, Array<u8>& out);
// Writes to "<path>.tmp" then renames, so a crash never leaves a half-written file.
bool file_write_atomic(const char* path, const void* data, u32 size);
// rename(); replaces `to` if it exists.
bool file_rename(const char* from, const char* to);
bool file_exists(const char* path);
// Creates every missing directory in path (path itself is a directory).
bool dir_create_all(const char* path);
// Lists regular files under dir recursively, as paths relative to dir with '/' separators.
bool dir_list_files(const char* dir, Array<String>& out);

}  // namespace brain
