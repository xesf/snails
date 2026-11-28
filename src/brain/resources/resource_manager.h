#pragma once
// Port of BrainEngine.Resources.ResourceManager on top of the content packs.
//
// Caches work like the original's ContentManagers: "static" (kept for the whole game), "temporary"
// (unloaded between screens) and user-defined ones (CreateUserDefinedResourceManager). Each cache owns
// what it loaded; Unload(cache) frees it. A missing asset is logged and returns null (the original
// threw), so a bad reference shows up in the log instead of ending the game.

#include "audio/audio_managers.h"
#include "content/library.h"
#include "gfx/sprite_font.h"
#include "resources/sprite.h"
#include "resources/text_font.h"

namespace brain {

constexpr const char* CACHE_STATIC = "static";
constexpr const char* CACHE_TEMPORARY = "temporary";

class ResourceManager {
 public:
  ResourceManager(GfxDevice& device, const ContentLibrary& library) : device_(device), library_(library) {}
  ~ResourceManager();
  ResourceManager(const ResourceManager&) = delete;
  ResourceManager& operator=(const ResourceManager&) = delete;

  void create_cache(StrView name);  // CreateUserDefinedResourceManager
  void unload(StrView cache);       // Unload(id), UnloadTemporary, UnloadStatic
  void unload_all();

  TextureId texture(StrView path, StrView cache = CACHE_STATIC);
  SpriteSet* sprite_set(StrView path, StrView cache = CACHE_STATIC);
  // "spriteset/name/SpriteId": GetSprite / GetSpriteStatic / GetSpriteTemporary.
  const Sprite* sprite(StrView resource, StrView cache = CACHE_STATIC);
  const Sprite* sprite(StrView set_path, StrView sprite_id, StrView cache);
  bool contains_sprite(StrView set_path, StrView sprite_id);
  TextFont* text_font(StrView path, StrView cache = CACHE_STATIC);
  SpriteFont* sprite_font(StrView path, StrView cache = CACHE_STATIC);
  const Record* record(StrView path, StrView cache = CACHE_STATIC);  // Load<DataFileRecord>
  const Sound* sound(StrView path, StrView cache = CACHE_STATIC);    // GetSample (the PCM data)
  // GetSample* / GetSampleTemporary(name, emitter): a new Sample over the cached sound data.
  Ref<Sample> sample(StrView path, StrView cache = CACHE_STATIC, Object2D* emitter = nullptr);
  // Music stays compressed (MUS1 payload, streamed by the mixer).
  const Array<u8>* music(StrView path, StrView cache = CACHE_STATIC);

  GfxDevice& device() { return device_; }
  const ContentLibrary& library() const { return library_; }

 private:
  struct Cache;
  Cache* cache(StrView name);
  bool read_record(StrView path, Record& out);

  GfxDevice& device_;
  const ContentLibrary& library_;
  Array<Cache*> caches_;
};

}  // namespace brain
