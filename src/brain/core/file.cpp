#include "core/file.h"

#include <stdio.h>
#ifdef __vita__
#include <psp2/io/fcntl.h>
#endif

#if defined(_WIN32)
// Paths are UTF-8 everywhere in the port; Windows needs them as UTF-16 for any file name outside the ANSI code page.
#define WIN32_LEAN_AND_MEAN
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#else
#include <dirent.h>
#include <errno.h>
#include <sys/stat.h>
#endif

namespace brain {

#ifdef _WIN32
namespace {
struct Wide {
  wchar_t* s = nullptr;
  explicit Wide(const char* utf8) {
    int n = MultiByteToWideChar(CP_UTF8, 0, utf8, -1, nullptr, 0);
    s = new wchar_t[n > 0 ? (u32)n : 1];
    s[0] = 0;
    if (n > 0) MultiByteToWideChar(CP_UTF8, 0, utf8, -1, s, n);
  }
  ~Wide() { delete[] s; }
  Wide(const Wide&) = delete;
  Wide& operator=(const Wide&) = delete;
};
FILE* open_file(const char* path, const wchar_t* mode) {
  Wide w(path);
  return _wfopen(w.s, mode);
}
}  // namespace
#else
static FILE* open_file(const char* path, const char* mode) { return fopen(path, mode); }
#endif

#ifdef _WIN32
#define L_(s) L##s
static bool file_remove(const char* path) {
  Wide w(path);
  return DeleteFileW(w.s) != 0;
}
static bool make_dir(const char* path) {
  Wide w(path);
  return CreateDirectoryW(w.s, nullptr) != 0 || GetLastError() == ERROR_ALREADY_EXISTS;
}
#else
#define L_(s) s
static bool file_remove(const char* path) { return remove(path) == 0; }
static bool make_dir(const char* path) { return mkdir(path, 0755) == 0 || errno == EEXIST; }
#endif

#ifdef __vita__
// stdio reads in small blocks, which is very slow on the Vita (21 s for 44 MB of packs): read the file in 1 MB
// requests straight from the kernel.
bool file_read(const char* path, Array<u8>& out) {
  SceUID fd = sceIoOpen(path, SCE_O_RDONLY, 0);
  if (fd < 0) return false;
  SceOff n = sceIoLseek(fd, 0, SCE_SEEK_END);
  sceIoLseek(fd, 0, SCE_SEEK_SET);
  if (n < 0) { sceIoClose(fd); return false; }
  out.resize((u32)n);
  u32 done = 0;
  while (done < (u32)n) {
    u32 want = (u32)n - done < (1u << 20) ? (u32)n - done : (1u << 20);
    int got = sceIoRead(fd, out.data() + done, want);
    if (got <= 0) break;
    done += (u32)got;
  }
  sceIoClose(fd);
  return done == (u32)n;
}
#else
bool file_read(const char* path, Array<u8>& out) {
  FILE* f = open_file(path, L_("rb"));
  if (!f) return false;
  fseek(f, 0, SEEK_END);
  long n = ftell(f);
  fseek(f, 0, SEEK_SET);
  if (n < 0) { fclose(f); return false; }
  out.resize((u32)n);
  bool ok = n == 0 || fread(out.data(), 1, (size_t)n, f) == (size_t)n;
  fclose(f);
  return ok;
}
#endif

bool file_write_atomic(const char* path, const void* data, u32 size) {
  String tmp = String::format("%s.tmp", path);
  FILE* f = open_file(tmp.c_str(), L_("wb"));
  if (!f) return false;
  bool ok = size == 0 || fwrite(data, 1, size, f) == size;
  ok = (fclose(f) == 0) && ok;
  if (ok) ok = file_rename(tmp.c_str(), path);
  if (!ok) file_remove(tmp.c_str());
  return ok;
}

bool dir_create_all(const char* path) {
  String p(path);
  for (u32 i = 1; i <= p.size(); ++i) {
    if (i == p.size() || p[i] == '/') {
      String part(p.c_str(), i);
      if (!make_dir(part.c_str())) return false;
    }
  }
  return true;
}

#ifdef _WIN32
static bool list_rec(const String& root, const String& rel, Array<String>& out) {
  String full = rel.empty() ? root : String::format("%s/%s", root.c_str(), rel.c_str());
  Wide pattern(String::format("%s/*", full.c_str()).c_str());
  WIN32_FIND_DATAW fd;
  HANDLE h = FindFirstFileW(pattern.s, &fd);
  if (h == INVALID_HANDLE_VALUE) return false;
  do {
    if (!wcscmp(fd.cFileName, L".") || !wcscmp(fd.cFileName, L"..")) continue;
    char name[1024];
    if (WideCharToMultiByte(CP_UTF8, 0, fd.cFileName, -1, name, sizeof name, nullptr, nullptr) <= 0) continue;
    String child = rel.empty() ? String(name) : String::format("%s/%s", rel.c_str(), name);
    if (fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) list_rec(root, child, out);
    else out.push(move(child));
  } while (FindNextFileW(h, &fd));
  FindClose(h);
  return true;
}
#else
static bool list_rec(const String& root, const String& rel, Array<String>& out) {
  String full = rel.empty() ? root : String::format("%s/%s", root.c_str(), rel.c_str());
  DIR* d = opendir(full.c_str());
  if (!d) return false;
  while (dirent* e = readdir(d)) {
    StrView name(e->d_name);
    if (name == "." || name == "..") continue;
    String child = rel.empty() ? String(name) : String::format("%s/%s", rel.c_str(), e->d_name);
    String child_full = String::format("%s/%s", root.c_str(), child.c_str());
    struct stat st;
    if (stat(child_full.c_str(), &st) != 0) continue;
    if (S_ISDIR(st.st_mode)) list_rec(root, child, out);
    else if (S_ISREG(st.st_mode)) out.push(move(child));
  }
  closedir(d);
  return true;
}
#endif

bool dir_list_files(const char* dir, Array<String>& out) { return list_rec(String(dir), String(), out); }

}  // namespace brain

namespace brain {

#ifdef _WIN32
bool file_rename(const char* from, const char* to) {
  Wide f(from), t(to);
  return MoveFileExW(f.s, t.s, MOVEFILE_REPLACE_EXISTING) != 0;  // rename() would fail if `to` exists
}
#else
bool file_rename(const char* from, const char* to) { return rename(from, to) == 0; }
#endif

bool file_exists(const char* path) {
  FILE* f = open_file(path, L_("rb"));
  if (!f) return false;
  fclose(f);
  return true;
}

}  // namespace brain
