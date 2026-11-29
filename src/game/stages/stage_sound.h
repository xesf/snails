#pragma once
// Port of SnailsEngine/Stages/StageSound.cs and StageSoundSource.cs: a theme's music, its looping
// ambience, and the "surroundings" played at random intervals while a stage runs.

#include "audio/audio_managers.h"
#include "core/array.h"
#include "core/game_time.h"
#include "core/str.h"
#include "data/record.h"

namespace snails {

using namespace brain;

struct StageSoundSource {
  static constexpr f32 DEFAULT_VOLUME = 0.2f;
  String res;
  f32 volume = DEFAULT_VOLUME;
  bool loop = false;
  void init_from_record(const Record* r);
};

class StageSound {
 public:
  static constexpr i32 DEFAULT_SURROUND_TIME = 3000, DEFAULT_SURROUND_TIME_RND = 15000;
  StageSoundSource music, ambience_setting;
  Array<StageSoundSource> ambience_surroundings;

  void initialize();
  void load_content();
  void update(const BrainGameTime& t);
  void play_music();
  void play_music_if_not_playing();
  void stop_music();
  void play_ambience();
  void pause_ambience();
  void resume_ambience();
  void init_from_record(const Record& r);

 private:
  i32 max_random_delay_ = 0, min_delay_ = 0;
  f64 elapsed_time_ = 0, next_surround_time_ = 0;
  i32 surround_played_ = 0, surround_played_max_bit_ = 0;
  bool music_is_playing_ = false;
  Music music_;
  Ref<Sample> ambience_sample_;
  Array<Ref<Sample>> surroundings_samples_;
};

}  // namespace snails
