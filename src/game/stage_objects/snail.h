#pragma once
// Port of SnailsEngine/StageObjects/Snail.cs. In progress: this declares the members the stage uses;
// the movement (MovingObject) and the snail behaviour arrive with the MovingObject port.

#include "stage_objects/moving_object.h"

namespace snails {

class Snail : public MovingObject {
 public:
  static constexpr const char* KING_ID = "SNAIL_KING";
  bool allow_stage_statistics = true;
  bool death_accounted = false, inactive_accounted = false;

  explicit Snail(StageObjectType type = StageObjectType::Snail) : MovingObject(type) {}
  Snail* as_snail() override { return this; }
  bool is_snail_king() const { return type() == StageObjectType::SnailKing; }
  bool is_evil_snail() const { return type() == StageObjectType::EvilSnail; }
  void on_enter_stage() {}
};

}  // namespace snails
