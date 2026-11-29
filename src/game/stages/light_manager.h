#pragma once
// Port of SnailsEngine/Stages/Lighting: LightSource and LightManager.
// The manager draws the light tints over the stage, then a light map: a render target cleared to the
// stage's lightColor with holes opened by each light's mask (BlendMode::LightMask). Most lit stages use
// a fully transparent lightColor, so only the tints show; the map is skipped when its alpha is 0,
// which draws the same as the original's empty render target.
// SpotlightLightSource is not ported: LightSource.Create only builds Baselight sources.

#include "core/array.h"
#include "core/ref.h"
#include "core/game_time.h"
#include "core/str.h"
#include "data/record.h"
#include "gfx/sprite_batch.h"
#include "resources/sprite.h"

namespace snails {

using namespace brain;

class LightSource : public RefCounted {
 public:
  enum class State : u8 { On, Off };
  static constexpr f32 FULL_POWER = 1.0f;
  String id;
  Vector2 scale{1, 1};
  f32 rotation = 0;
  Color color = Color::white();
  Vector2 position;
  f32 power = FULL_POWER;  // the alpha of the light in the light map

  Ref<LightSource> clone() const;
  void init_from_record(const Record& r);
  void load_content();
  Color color_with_power() const;
  State state() const { return state_; }
  bool is_on() const { return state_ == State::On; }
  bool is_off() const { return state_ == State::Off; }
  void switch_on() { state_ = State::On; }
  void switch_off() { state_ = State::Off; }
  void set_state(State s) { state_ = s; }
  void draw(SpriteBatch& sb) const;
  void draw_tint(SpriteBatch& sb) const;

 private:
  String mask_sprite_res_, tint_sprite_res_;
  const Sprite *mask_sprite_ = nullptr, *tint_sprite_ = nullptr;
  State state_ = State::On;
};

class LightManager {
 public:
  bool light_enabled = false;
  Color light_color = Color(0, 0, 0, 255);
  ~LightManager() { unload(); }
  void reset();  // new LightManager() when a stage record loads
  void unload();
  void add_light_source(LightSource* l) { sources_.push(l); }
  void remove_light_source(LightSource* l);
  void update(const BrainGameTime& t);
  void draw(const Matrix& stage_transform);

 private:
  void create_map(const Matrix& stage_transform);
  Array<LightSource*> sources_;  // owned by their emitters
  TextureId light_map_ = 0;
  u32 map_w_ = 0, map_h_ = 0;
};

}  // namespace snails
