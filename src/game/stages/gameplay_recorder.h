#pragma once
// Port of SnailsEngine/Stages/GameplayRecorder.cs: records the gameplay buttons and the cursor
// position of a stage, and plays them back. The files (.SGD, "Snails gameplay data") are the
// original's .NET BinaryWriter format, so the original's recorded solutions play in the port.
// Not ported: the blinking HUD indicator and the WinForms load and save dialogs; the stage plays
// the file named by GameplayRecorder::pending_playback instead (snails --replay).

#include "core/delegate.h"
#include "core/game_time.h"
#include "core/str.h"
#include "input/input.h"

namespace snails {

using namespace brain;

class GameplayInput;
class Stage;

class GameplayRecorder {
 public:
  static constexpr const char* DEFAULT_EXTENSION = "SGD";
  enum class State : u8 { Stopped, Recording, Playing, Paused };

  struct Record {  // SnailsGameplayRecord: the file header
    String version, filename, description, stage_key;
    i32 build_nr = 0;
    TimeSpan time_taken;
    i32 medal_won = -1;    // MedalType; -1 in files older than V1.2
    i32 total_score = -1;  // -1 in files older than V1.2
    Vector2 stage_startup_position;
  };

  // The file the next stage to start plays back, or records to when it ends (empty: none); this
  // replaces the original's load and save dialogs (GlobalCacheKeys.GAMEPLAY_RECORDER_*_SOLUTION).
  static String pending_playback, pending_recording;
  struct Result {  // how the last stage with the recorder enabled ended
    bool ended = false, completed = false;
    i32 medal_won = 0, total_score = 0;
    TimeSpan time_taken;
    i32 snails_safe = 0, snails_dead = 0, gold_coins = 0, silver_coins = 0, bronze_coins = 0;
    i32 snails_points = 0, time_points = 0, coin_points = 0, build_nr = 0;
  };
  static Result last_result;

  bool enabled = false;
  explicit GameplayRecorder(Stage* stage) : stage_(stage) {}
  State state() const { return state_; }
  bool is_recording() const { return state_ == State::Recording; }
  bool is_playing() const { return state_ == State::Playing; }
  bool playback_finished() const { return !recorder_.is_active(); }
  const Record& loaded_record() const { return loaded_; }

  void attach(GameplayInput* input);  // Input.OnAfterUpdate += Input_OnAfterUpdate
  void start_recording();
  void play();
  void stop();
  void pause();
  void resume() { state_ = state_before_pause_; }
  bool save(const char* filename, StrView description) const;
  bool load(const char* filename);  // checks the stage key; moves the camera to the recorded start
  static bool read(const char* filename, Record& record, InputRecorderStream* items);

 private:
  void input_after_update(GameplayInput& input, const BrainGameTime& t);
  Stage* stage_;
  InputRecorder recorder_;
  State state_ = State::Stopped, state_before_pause_ = State::Stopped;
  Record loaded_;
};

}  // namespace snails
