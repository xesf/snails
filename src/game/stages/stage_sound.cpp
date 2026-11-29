#include "stages/stage_sound.h"

#include "consts.h"
#include "game_services.h"
#include "resources/resource_manager.h"

namespace snails {

void StageSoundSource::init_from_record(const Record* r) {
  if (!r) return;
  res = r->get_string("res");
  volume = r->get_float("volume", DEFAULT_VOLUME);
  loop = r->get_bool("loop", false);
}

void StageSound::initialize() {
  music_is_playing_ = false;
  surround_played_ = 0;
  elapsed_time_ = 0;
  next_surround_time_ = min_delay_ + services().rand.next(max_random_delay_);
}

void StageSound::load_content() {
  ResourceManager& rm = *services().resources;
  StrView cache = resource_manager_ids::STAGE_THEME_RESOURCES;
  music_ = Music(music.res.empty() ? nullptr : rm.music(music.res, cache));
  ambience_sample_ = ambience_setting.res.empty() ? Ref<Sample>() : rm.sample(ambience_setting.res, cache);
  surroundings_samples_.clear();
  for (const StageSoundSource& s : ambience_surroundings)
    if (!s.res.empty()) surroundings_samples_.push(rm.sample(s.res, cache));
}

void StageSound::update(const BrainGameTime& t) {
  if (ambience_surroundings.empty()) return;
  elapsed_time_ += t.elapsed_real().total_ms();  // real time, "or else it becomes anoying"
  if (elapsed_time_ < next_surround_time_) return;
  i32 idx = services().rand.next((i32)ambience_surroundings.size());
  if (surround_played_ & (1 << idx)) return;  // already played in this round: try another next tick
  surround_played_ |= 1 << idx;
  if (surround_played_ == surround_played_max_bit_) surround_played_ = 0;  // all played: a new round
  const StageSoundSource& snd = ambience_surroundings[(u32)idx];
  if ((u32)idx < surroundings_samples_.size() && surroundings_samples_[(u32)idx])
    surroundings_samples_[(u32)idx]->play_volume(snd.volume, snd.loop);
  elapsed_time_ = 0;
  next_surround_time_ = min_delay_ + services().rand.next(max_random_delay_);
}

void StageSound::play_music() {
  // The original called CancelFade before its null check; a theme without music would have thrown.
  if (!music_.song()) return;
  music_.cancel_fade();
  music_.play(true);
}

void StageSound::play_music_if_not_playing() {
  if (music_.song() && !music_is_playing_) {
    music_.play(true);
    music_is_playing_ = true;
  }
}

void StageSound::stop_music() {
  music_is_playing_ = false;
  if (music_.song()) music_.fade(0, TimeSpan::from_ms(audio_tags::MUSIC_FADE_MSECONDS));
}

void StageSound::play_ambience() {
  if (ambience_sample_) ambience_sample_->play_volume(ambience_setting.volume, true);
}

void StageSound::pause_ambience() {
  if (ambience_sample_) ambience_sample_->pause();
}

void StageSound::resume_ambience() {
  if (ambience_sample_) ambience_sample_->resume();
}

void StageSound::init_from_record(const Record& r) {
  music.init_from_record(r.select_record("Music"));
  ambience_setting.init_from_record(r.select_record("Ambience\\Setting"));
  const Record* sr = r.select_record("Ambience\\Surroundings");
  if (!sr) return;
  min_delay_ = sr->get_int("minDelay", DEFAULT_SURROUND_TIME);
  max_random_delay_ = sr->get_int("maxRandomDelay", DEFAULT_SURROUND_TIME_RND);
  Array<const Record*> list;
  sr->select("Surround", list);
  surround_played_max_bit_ = (1 << list.size()) - 1;
  ambience_surroundings.clear();
  for (const Record* s : list) {
    StageSoundSource src;
    src.init_from_record(s);
    ambience_surroundings.push(src);
  }
}

}  // namespace snails
