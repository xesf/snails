#pragma once
// Port of SnailsEngine/Stages/SnailsBackgroundLayer.cs. The original drew each layer with its own
// BasicEffect; here that is the layer's world matrix and diffuse colour, applied by Stage when it draws.

#include "graphics/camera.h"

namespace snails {

using namespace brain;

enum class LayerType : u8 { Background, Foreground };
enum class LayerSizeMode : u8 { FillBoard, Sprite };

class SnailsBackgroundLayer : public RefCounted, public BackgroundLayer {
 public:
  String layer_id;  // Id
  f32 distance = 0;
  f32 speed = 0;
  LayerType layer_type = LayerType::Background;
  Matrix world = Matrix::identity();  // BackgroundEffect.World
  Color blend = Color::white();       // BackgroundEffect.DiffuseColor

  SnailsBackgroundLayer();
  Ref<SnailsBackgroundLayer> clone() const;
  void load_content(ResourceManager& rm) override;
  void initialize() {}  // the BasicEffect setup; see `world`
  void update(const BrainGameTime* t, bool allow_move);  // null time: the thumbnail renderer
  void draw(SpriteBatch& sb) override;
  void init_from_record(const Record& r) override;

 private:
  Vector2 base_position_, move_offset_;
  LayerSizeMode size_mode_ = LayerSizeMode::FillBoard;
  i32 frame_nr_ = 0;
  f32 scale_ = 0;
};

}  // namespace snails
