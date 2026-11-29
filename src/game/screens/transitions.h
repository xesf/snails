#pragma once
// Port of SnailsEngine/Screens/Transitions: ScreenTransitions (the shared transitions) and LeafTransition.
// SnailsBlurTransition and SnailsGrayoutTransition (the pause backgrounds) come with the in-game screens.

#include "ui/screen.h"

namespace snails {

using namespace brain;

class LeafTransition : public Transition {
 public:
  enum class State : u8 { Closing, Opening, ClosedStopped };
  bool stop_sounds = true;

  explicit LeafTransition(State s) : state_(s) {}
  void load_content() override;
  void initialize() override;
  void update(const BrainGameTime& t) override;
  void on_start() override;
  void draw() override;
  void draw(SpriteBatch& sb) const;

 private:
  void update_closing(const BrainGameTime& t);
  void update_opening(const BrainGameTime& t);
  const Sprite* leaf_ = nullptr;
  Vector2 leaf1_pos_, leaf2_pos_, leaf3_pos_;
  f32 rot1_ = 0, rot2_ = 0, rot3_ = 0, speed_ = 0;
  Color leaf1_color_, leaf2_color_, leaf3_color_;
  State state_;
  bool leaf1_ended_ = false, leaf2_ended_ = false, leaf3_ended_ = false;
  bool end_on_next_loop_ = false;  // end on the update after the leaves stop
  Ref<Sample> open_sample_, close_sample_;
};

struct ScreenTransitions {
  static Ref<Transition> fade_in, fade_in_white, fade_out, fade_out_white;
  static Ref<LeafTransition> leafs_closing, leafs_closed, leafs_opening;
  static void initialize();
  static void destroy();
};

}  // namespace snails
