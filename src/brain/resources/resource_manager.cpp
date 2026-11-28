#include "resources/resource_manager.h"

#include "core/log.h"

namespace brain {

struct ResourceManager::Cache {
  String name;
  StrMap<TextureId> textures;
  StrMap<SpriteSet*> sprite_sets;
  StrMap<TextFont*> text_fonts;
  StrMap<SpriteFont*> sprite_fonts;
  StrMap<Record*> records;
  StrMap<Sound*> sounds;
  StrMap<Array<u8>*> music;
  // Owned objects, to free on unload (StrMap has no iteration).
  Array<TextureId> owned_textures;
  Array<SpriteSet*> owned_sets;
  Array<TextFont*> owned_text_fonts;
  Array<SpriteFont*> owned_sprite_fonts;
  Array<Record*> owned_records;
  Array<Sound*> owned_sounds;
  Array<Array<u8>*> owned_music;
};

namespace {
String key(StrView path) {  // asset names are case-insensitive with either separator
  String k;
  for (u32 i = 0; i < path.len; ++i) {
    char c = path[i];
    if (c == '\\') c = '/';
    if (c >= 'A' && c <= 'Z') c = (char)(c - 'A' + 'a');
    k.push(c);
  }
  return k;
}
}  // namespace

ResourceManager::~ResourceManager() {
  unload_all();
  for (Cache* c : caches_) delete c;
}

ResourceManager::Cache* ResourceManager::cache(StrView name) {
  for (Cache* c : caches_)
    if (c->name == name) return c;
  Cache* c = new Cache();
  c->name = name;
  caches_.push(c);
  return c;
}

void ResourceManager::create_cache(StrView name) { cache(name); }

void ResourceManager::unload(StrView name) {
  for (u32 i = 0; i < caches_.size(); ++i) {
    Cache* c = caches_[i];
    if (c->name != name) continue;
    for (TextureId t : c->owned_textures) device_.destroy_texture(t);
    for (SpriteSet* s : c->owned_sets) delete s;
    for (TextFont* f : c->owned_text_fonts) delete f;
    for (SpriteFont* f : c->owned_sprite_fonts) delete f;
    for (Record* r : c->owned_records) delete r;
    for (Sound* s : c->owned_sounds) delete s;
    for (Array<u8>* m : c->owned_music) delete m;
    String n = c->name;
    delete c;
    caches_[i] = new Cache();
    caches_[i]->name = n;
    return;
  }
}

void ResourceManager::unload_all() {
  for (u32 i = 0; i < caches_.size(); ++i) {
    String n = caches_[i]->name;
    unload(n);
  }
}

bool ResourceManager::read_record(StrView path, Record& out) {
  Array<u8> p;
  if (!library_.read(path, ASSET_REC1, p)) return false;
  String err;
  if (!rec1_decode(p.data(), p.size(), out, &err)) {
    BRAIN_LOG_ERROR("%.*s: %s", (int)path.len, path.ptr, err.c_str());
    return false;
  }
  return true;
}

TextureId ResourceManager::texture(StrView path, StrView cache_name) {
  Cache* c = cache(cache_name);
  String k = key(path);
  if (TextureId* t = c->textures.find(k)) return *t;
  Array<u8> p;
  TextureId id = 0;
  if (library_.read(path, ASSET_TEX1, p) && p.size() >= TEX1_HEADER_SIZE) {
    u32 w = p[0] | (p[1] << 8), h = p[2] | (p[3] << 8);
    if (p.size() == TEX1_HEADER_SIZE + w * h * 4) id = device_.create_texture(w, h, p.data() + TEX1_HEADER_SIZE);
  }
  if (!id) {
    BRAIN_LOG_ERROR("texture '%.*s' not found", (int)path.len, path.ptr);
    return 0;
  }
  c->textures.set(k, id);
  c->owned_textures.push(id);
  return id;
}

SpriteSet* ResourceManager::sprite_set(StrView path, StrView cache_name) {
  Cache* c = cache(cache_name);
  String k = key(path);
  if (SpriteSet** s = c->sprite_sets.find(k)) return *s;
  Record r;
  if (!read_record(path, r)) {
    BRAIN_LOG_ERROR("sprite set '%.*s' not found", (int)path.len, path.ptr);
    return nullptr;
  }
  SpriteSet* s = new SpriteSet();
  s->init_from_record(r);
  s->set_texture(texture(s->image_id, cache_name));  // LoadContent: the image goes in the same cache
  c->sprite_sets.set(k, s);
  c->owned_sets.push(s);
  return s;
}

const Sprite* ResourceManager::sprite(StrView set_path, StrView id, StrView cache_name) {
  SpriteSet* s = sprite_set(set_path, cache_name);
  if (!s) return nullptr;
  const Sprite* sp = s->find(id);
  if (!sp)
    BRAIN_LOG_ERROR("Sprite with id '%.*s' not found in SpriteSet '%s'", (int)id.len, id.ptr, s->name.c_str());
  return sp;
}

const Sprite* ResourceManager::sprite(StrView resource, StrView cache_name) {
  // BrainPath.GetDirectoryName / GetFileName
  i32 slash = -1;
  for (u32 i = 0; i < resource.len; ++i)
    if (resource[i] == '/' || resource[i] == '\\') slash = (i32)i;
  if (slash < 0) {
    BRAIN_LOG_ERROR("sprite resource '%.*s' has no sprite id", (int)resource.len, resource.ptr);
    return nullptr;
  }
  return sprite(resource.sub(0, (u32)slash), resource.sub((u32)slash + 1), cache_name);
}

bool ResourceManager::contains_sprite(StrView set_path, StrView id) {
  SpriteSet* s = sprite_set(set_path, CACHE_TEMPORARY);
  return s && s->contains(id);
}

TextFont* ResourceManager::text_font(StrView path, StrView cache_name) {
  Cache* c = cache(cache_name);
  String k = key(path);
  if (TextFont** f = c->text_fonts.find(k)) return *f;
  Record r;
  if (!read_record(path, r)) {
    BRAIN_LOG_ERROR("text font '%.*s' not found", (int)path.len, path.ptr);
    return nullptr;
  }
  TextFont* f = new TextFont();
  f->init_from_record(r);
  f->texture = texture(f->image_id, cache_name);
  c->text_fonts.set(k, f);
  c->owned_text_fonts.push(f);
  return f;
}

SpriteFont* ResourceManager::sprite_font(StrView path, StrView cache_name) {
  Cache* c = cache(cache_name);
  String k = key(path);
  if (SpriteFont** f = c->sprite_fonts.find(k)) return *f;
  Record r;
  if (!read_record(path, r)) {
    BRAIN_LOG_ERROR("sprite font '%.*s' not found", (int)path.len, path.ptr);
    return nullptr;
  }
  SpriteFont* f = new SpriteFont();
  f->load(r, texture(r.get_string("texture"), cache_name));
  c->sprite_fonts.set(k, f);
  c->owned_sprite_fonts.push(f);
  return f;
}

const Record* ResourceManager::record(StrView path, StrView cache_name) {
  Cache* c = cache(cache_name);
  String k = key(path);
  if (Record** r = c->records.find(k)) return *r;
  Record* r = new Record();
  if (!read_record(path, *r)) {
    BRAIN_LOG_ERROR("data file '%.*s' not found", (int)path.len, path.ptr);
    delete r;
    return nullptr;
  }
  c->records.set(k, r);
  c->owned_records.push(r);
  return r;
}

const Sound* ResourceManager::sound(StrView path, StrView cache_name) {
  Cache* c = cache(cache_name);
  String k = key(path);
  if (Sound** s = c->sounds.find(k)) return *s;
  Array<u8> p;
  Sound* s = new Sound();
  String err;
  if (!library_.read(path, ASSET_SND1, p) || !sound_from_payload(p.data(), p.size(), *s, &err)) {
    BRAIN_LOG_ERROR("sound '%.*s' not found %s", (int)path.len, path.ptr, err.c_str());
    delete s;
    return nullptr;
  }
  c->sounds.set(k, s);
  c->owned_sounds.push(s);
  return s;
}

Ref<Sample> ResourceManager::sample(StrView path, StrView cache_name, Object2D* emitter) {
  const Sound* s = sound(path, cache_name);
  return s ? make_ref<Sample>(s, emitter) : Ref<Sample>();
}

const Array<u8>* ResourceManager::music(StrView path, StrView cache_name) {
  Cache* c = cache(cache_name);
  String k = key(path);
  if (Array<u8>** m = c->music.find(k)) return *m;
  Array<u8>* m = new Array<u8>();
  if (!library_.read(path, ASSET_MUS1, *m)) {
    BRAIN_LOG_ERROR("music '%.*s' not found", (int)path.len, path.ptr);
    delete m;
    return nullptr;
  }
  c->music.set(k, m);
  c->owned_music.push(m);
  return m;
}

}  // namespace brain
