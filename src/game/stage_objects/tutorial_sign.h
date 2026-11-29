#pragma once
// Port of SnailsEngine/StageObjects/TutorialSign.cs: a sign on the stage that opens the how-to-play window
// with its topics when clicked.

#include "stages/hud/stage_hud.h"
#include "stages/stage_object.h"

namespace snails {

class TutorialSign : public StageObject, public CursorInteractable {
 public:
  TutorialSign() : StageObject(StageObjectType::TutorialSign) {}
  Array<i32> tutorial_topics;
  String topics_string;  // comma separated topic ids

  void copy(const StageObject& other) override;
  void load_content() override;
  void initialize() override;
  void update(const BrainGameTime& t) override;
  void draw(bool shadow) override;
  void init_from_record(const Record& r) override;

  CursorType query_cursor() override;
  bool query_interacting() override { return cursor_inside(); }
  void cursor_action_pressed(Vector2) override {}
  void cursor_action_released() override {}
  void cursor_action_selected() override;
  bool can_accept_cursor_interaction() override { return true; }

 private:
  bool cursor_inside() const;
  const Sprite* sign_sprite_ = nullptr;
  Vector2 sign_position_;
  BoundingCircle select_area_;
  Ref<ScaleEffect> scale_effect_;
};

}  // namespace snails
