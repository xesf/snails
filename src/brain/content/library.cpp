#include "content/library.h"

#include <string.h>

#include "core/file.h"
#include "core/log.h"

namespace brain {

ContentLibrary::~ContentLibrary() {
  for (Pack* p : packs_) delete p;
}

bool ContentLibrary::load_pack(const char* dir, const char* name, String* error) {
  Pack* p = new Pack();
  p->name = name;
  String path = String::format("%s/%s.spk", dir, name);
  String err;
  BRAIN_LOG_INFO("pack %s: reading", name);
  if (!file_read(path.c_str(), p->bytes)) err = "cannot read";
  else {
    BRAIN_LOG_INFO("pack %s: %u bytes read, checking", name, p->bytes.size());
    if (!p->reader.open(p->bytes.data(), p->bytes.size(), &err)) {}
  }
  if (!err.empty()) {
    if (error) *error = String::format("%s: %s", path.c_str(), err.c_str());
    delete p;
    return false;
  }
  packs_.push(p);
  return true;
}

u32 ContentLibrary::load_all(const char* dir) {
  Array<String> files;
  if (!dir_list_files(dir, files)) return 0;
  // Name order, then core moved to the front so theme/music/custom packs (and mods) can override it.
  Array<String> names;
  for (const String& f : files) {
    if (!f.view().ends_with(".spk") || f.view().find('/') >= 0) continue;
    names.push(String(f.view().sub(0, f.size() - 4)));
    for (u32 k = names.size() - 1; k > 0 && strcmp(names[k - 1].c_str(), names[k].c_str()) > 0; --k)
      swap(names[k - 1], names[k]);
  }
  for (u32 k = 0; k < names.size(); ++k)
    if (names[k] == "core")
      for (u32 j = k; j > 0; --j) swap(names[j - 1], names[j]);
  u32 loaded = 0;
  for (const String& n : names) {
    String err;
    if (load_pack(dir, n.c_str(), &err)) ++loaded;
    else BRAIN_LOG_ERROR("%s", err.c_str());
  }
  return loaded;
}

const PackEntry* ContentLibrary::find(StrView path, const PackReader** pack) const {
  u32 id = asset_id(path);
  for (u32 i = packs_.size(); i > 0; --i)
    if (const PackEntry* e = packs_[i - 1]->reader.find(id)) {
      if (pack) *pack = &packs_[i - 1]->reader;
      return e;
    }
  return nullptr;
}

bool ContentLibrary::read(StrView path, u32 type, Array<u8>& out) const {
  const PackReader* reader = nullptr;
  const PackEntry* e = find(path, &reader);
  return e && e->type == type && reader->read(*e, out);
}

}  // namespace brain
