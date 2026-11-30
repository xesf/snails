#include "core/file.h"

#include <stdio.h>
#ifdef __vita__
#include <psp2/io/fcntl.h>
#endif

#if defined(_WIN32)
#error "file.cpp: Windows support arrives with the Windows platform layer (phase 8)"
#else
#include <dirent.h>
#include <errno.h>
#include <sys/stat.h>
#endif

namespace brain {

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
  FILE* f = fopen(path, "rb");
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
  FILE* f = fopen(tmp.c_str(), "wb");
  if (!f) return false;
  bool ok = size == 0 || fwrite(data, 1, size, f) == size;
  ok = (fclose(f) == 0) && ok;
  if (ok) ok = rename(tmp.c_str(), path) == 0;
  if (!ok) remove(tmp.c_str());
  return ok;
}

bool dir_create_all(const char* path) {
  String p(path);
  for (u32 i = 1; i <= p.size(); ++i) {
    if (i == p.size() || p[i] == '/') {
      String part(p.c_str(), i);
      if (mkdir(part.c_str(), 0755) != 0 && errno != EEXIST) return false;
    }
  }
  return true;
}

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

bool dir_list_files(const char* dir, Array<String>& out) { return list_rec(String(dir), String(), out); }

}  // namespace brain

namespace brain {

bool file_rename(const char* from, const char* to) { return rename(from, to) == 0; }

bool file_exists(const char* path) {
  FILE* f = fopen(path, "rb");
  if (!f) return false;
  fclose(f);
  return true;
}

}  // namespace brain
