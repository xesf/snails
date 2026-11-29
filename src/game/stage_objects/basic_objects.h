#pragma once
// Port of SnailsEngine/StageObjects: Prop, Slime, Apple, Vitamin, SnailCounter, StageEntrance and StageExit.

#include "resources/text_font.h"
#include "stage_objects/moving_object.h"

namespace snails {

class Snail;

class Prop : public MovingObject {
 public:
  Prop() : MovingObject(StageObjectType::Prop) {}
  static Ref<Prop> create_prop(StrView sprite_set, StrView sprite_name, Vector2 position);
  static Ref<Prop> create_rocket(Vector2 p) { return create_prop("spriteset/snail-props", "Rocket", p); }
  static Ref<Prop> create_helmet(Vector2 p) { return create_prop("spriteset/snail-props", "Helmet", p); }
  static Ref<Prop> create_crown(Vector2 p) { return create_prop("spriteset/snail-props", "Crown", p); }
  static Ref<Prop> create_kings_cape(Vector2 p) { return create_prop("spriteset/snail-props", "KingsCape", p); }
  static Ref<Prop> create_shell(Vector2 p) { return create_prop("spriteset/snail-props", "Shell", p); }
};

class Slime : public StageObject {
 public:
  static constexpr const char* ID = "SLIME";
  Slime() : StageObject(StageObjectType::Slime) {}
  void load_content() override;
  void on_last_frame() override;
  void on_added_to_stage() override;

 private:
  Ref<Sample> slime_sound_;
};

class Apple : public MovingObject {
 public:
  static constexpr const char* ID = "APPLE";
  Apple();
  void copy(const StageObject& other) override;
  bool can_be_eaten() const { return bites_ > 0 && is_attached_to_path(); }
  void load_content() override;
  void initialize() override;
  void on_last_frame() override;
  void on_collide(QuadtreeContainable& obj, i32 list_idx) override;
  void snail_bite();
  void snail_stopped_eating() { snail_ = nullptr; }
  void update(const BrainGameTime& t) override;

 private:
  enum class AppleState : u8 { Good, Rotting };
  i32 bites_ = 0;
  bool single_snail_eat_ = true;
  const Sprite* sprite_oxidized_anim_ = nullptr;
  Snail* snail_ = nullptr;
  AppleState state_ = AppleState::Good;
  Ref<Sample> bite_sample_;
};

class Vitamin : public MovingObject {
 public:
  static constexpr const char* ID = "VITAMIN";
  static constexpr i32 DEFAULT_VITAMINIZED_MILIS = 10000;
  Vitamin() : MovingObject(StageObjectType::Vitamin) {}
  void load_content() override;
  void on_collide(QuadtreeContainable& obj, i32 list_idx) override;
  void update(const BrainGameTime& t) override;
  void snail_removed();
  void on_snail_entered_liquid() { play_rocket_sound(); }
  void on_snail_exited_liquid() { play_rocket_sound(); }

 private:
  void play_rocket_sound();
  void stop_rocket_sound();
  i32 elapsed_ = 0;
  Snail* snail_ = nullptr;
  Ref<Sample> rocket_sound_, underwater_rocket_sound_;
};

class StageEntrance;

class SnailCounter : public StageObject {
 public:
  SnailCounter() : StageObject(StageObjectType::SnailCounter) {}
  void load_content() override;
  void copy(const StageObject& other) override;
  void initialize() override;
  void draw(bool shadow) override;
  void set_counter(i32 v) { counter_ = v; }
  void connect_to_entrance(const StageEntrance& entrance);

 private:
  i32 counter_ = 0;
  const TextFont* font_ = nullptr;
  Rectangle text_rect_;
};

class StageEntrance : public StageObject {
 public:
  enum class StageEntranceState : u8 { InitialDelay, Idle, Shaking, Releasing };
  enum class EntranceReleaseDirection : u8 { Clockwise, CounterClockwise, Both };
  static constexpr i32 DEFAULT_RELEASE_INTERVAL = 1000;

  StageEntranceState state = StageEntranceState::InitialDelay;
  i32 total_snails_to_release = 0, snails_to_release_before_king = 0, snails_to_release = 0;
  i32 interval_to_release = DEFAULT_RELEASE_INTERVAL, initial_release_delay = 0;
  EntranceReleaseDirection release_direction = EntranceReleaseDirection::Clockwise;
  SnailCounter* snail_counter = nullptr;
  bool releases_snail_king = false, snail_king_released = false;
  String snails_to_release_id;

  StageEntrance();
  bool releases_evil_snails() const { return snails_to_release_id == StrView("EVIL_SNAIL"); }
  i32 snails_to_release_for_stats() const override { return releases_evil_snails() ? 0 : total_snails_to_release; }
  void copy(const StageObject& other) override;
  void initialize() override;
  void load_content() override;
  void on_last_frame() override;
  void update(const BrainGameTime& t) override;
  void draw(bool shadow) override;
  void add_linked_object(StageObject* obj) override;
  void init_from_record(const Record& r) override;

 private:
  Ref<Sample> eye_blink_sample_, entrance_sample_;
  f64 elapsed_release_ = 0, elapsed_initial_ = 0;
  WalkDirection walk_direction_ = WalkDirection::Clockwise;
  const Sprite *king_sign_ = nullptr, *evil_sign_ = nullptr, *releasing_ = nullptr, *releasing_left_ = nullptr,
               *releasing_right_ = nullptr, *idle_ = nullptr;
  Vector2 king_sign_pos_, evil_sign_pos_;
};

class StageExit : public StageObject {
 public:
  static constexpr const char* SPRITE_PUB_NAME = "ExitAnimation";
  SnailCounter* snail_counter = nullptr;

  StageExit() : StageObject(StageObjectType::StageExit) {}
  Vector2 door_position() const {
    return Vector2(aa_bounding_box.lower_left.x + aa_bounding_box.width() / 2, aa_bounding_box.bottom());
  }
  void copy(const StageObject& other) override;
  void load_content() override;
  void on_collide(QuadtreeContainable& obj, i32 list_idx) override;
  void update(const BrainGameTime& t) override;
  void draw(bool shadow) override;
  void add_linked_object(StageObject* obj) override;

 private:
  i32 snails_arrived_ = 0;
  Ref<SpriteAnimation> exit_animation_;
};

}  // namespace snails
