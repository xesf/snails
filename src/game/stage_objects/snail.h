#pragma once
// Port of SnailsEngine/StageObjects/Snail.cs. In progress: this declares the members the stage uses;
// the movement (MovingObject) and the snail behaviour arrive with the MovingObject port.

#include "stages/stage_object.h"

namespace snails {

enum class WalkDirection : i8 { None = 0, Clockwise = 1, CounterClockwise = -1 };  // MovingObject.WalkDirection

class Snail : public StageObject {
 public:
  static constexpr const char* KING_ID = "SNAIL_KING";
  bool allow_stage_statistics = true;
  bool death_accounted = false, inactive_accounted = false;

  explicit Snail(StageObjectType type = StageObjectType::Snail) : StageObject(type) {}
  Snail* as_snail() override { return this; }
  bool is_snail_king() const { return type() == StageObjectType::SnailKing; }
  bool is_evil_snail() const { return type() == StageObjectType::EvilSnail; }
  void set_direction(WalkDirection d) { direction_ = d; }
  void on_enter_stage() {}

 private:
  WalkDirection direction_ = WalkDirection::None;
};

}  // namespace snails
