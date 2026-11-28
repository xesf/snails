#include "audio/audio_managers.h"

#include <math.h>

#include "game_services.h"
#include "graphics/object2d.h"

namespace brain {

// --- Sample -------------------------------------------------------------------------------------

Sample::Sample(const Sound* sound, Object2D* emitter) : sound_(sound), emitter_(emitter) {
  if (emitter_) can_apply_3d_ = true;
}

static Mixer* mixer_of() { return services().samples ? &services().samples->mixer() : nullptr; }

bool Sample::is_playing() const {
  Mixer* m = mixer_of();
  return instance_ && m && m->state(instance_) == VoiceState::Playing;
}
bool Sample::is_stopped() const {
  Mixer* m = mixer_of();
  return instance_ && m && m->state(instance_) == VoiceState::Stopped;
}
bool Sample::is_paused() const {
  Mixer* m = mixer_of();
  return instance_ && m && m->state(instance_) == VoiceState::Paused;
}

void Sample::play() {
  if (!is_playing()) {
    fading_ = false;
    play_full(1.0f, 0, 0, false);
  }
}

void Sample::play_full(f32 volume, f32 pitch, f32 pan, bool loop) {
  if (services().samples) instance_ = services().samples->play(*this, volume, pitch, pan, loop);
}

void Sample::pause() { if (Mixer* m = mixer_of()) m->pause(instance_); }
void Sample::resume() { if (Mixer* m = mixer_of()) m->resume(instance_); }
void Sample::stop() { if (Mixer* m = mixer_of()) m->stop(instance_); }

Sample::State Sample::state() const {
  if (!instance_) return State::Invalid;
  Mixer* m = mixer_of();
  VoiceState s = m ? m->state(instance_) : VoiceState::Stopped;
  return s == VoiceState::Playing ? State::Playing : s == VoiceState::Paused ? State::Paused : State::Stopped;
}

f32 Sample::fade_volume() const {
  return math_helper::lerp(source_volume, target_volume, (f32)elapsed_.ticks / (f32)fade_duration_.ticks);
}

void Sample::fade(f32 source, f32 target, TimeSpan duration) {
  source_volume = source;
  target_volume = target;
  fade_duration_ = duration;
  elapsed_ = TimeSpan();
  fading_ = true;
}

void Sample::fade_update(const BrainGameTime& t) {
  if (!fading_ || !is_playing()) return;
  elapsed_.ticks += t.elapsed_game().ticks;
  if (elapsed_.ticks >= fade_duration_.ticks) {
    elapsed_ = fade_duration_;
    fading_ = false;
  }
  f32 v = fade_volume();
  if (services().samples) services().samples->set_volume(instance_, v);
  if (!fading_ && v == 0) {  // a fade out ended: stop
    stop();
    on_fade_out();
  }
}

// --- SampleManager --------------------------------------------------------------------------------

VoiceId SampleManager::play(Sample& sample, f32 volume, f32 pitch, f32 pan, bool loop) {
  f64 now = services().real_time_ms;
  LastStart* last = nullptr;
  for (LastStart& l : last_starts_)
    if (l.sound == sample.sound()) last = &l;
  if (!last) {
    last = &last_starts_.push();
    last->sound = sample.sound();
  } else if (now - last->start_ms < sample.play_same_effect_min_time) {
    return 0;
  }
  last->start_ms = now;
  for (Playing& p : playing_) {
    if (p.used) continue;
    if (services().game_time_multiplier > 1) pitch *= 0.7f;  // fast forward plays sounds lower
    VoiceId v = mixer_.play(sample.sound(), volume, pitch, pan, loop);
    if (!v) return 0;
    p.used = true;
    p.voice = v;
    p.sample = &sample;
    p.volume = volume;
    if (sample.can_apply_3d()) apply_3d(p);
    if (!enabled_samples) mixer_.pause(v);
    return v;
  }
  return 0;
}

// SoundEffectInstance.Apply3D: inverse-distance attenuation beyond one unit and a stereo pan from the
// emitter's direction (X3DAudio with the default curve; positions on the XZ plane, x to the right).
void SampleManager::apply_3d(Playing& p) {
  Object2D* e = p.sample->emitter();
  if (!e) return;
  Vector3 d = sample_3d_position(e->position()) - listener_;
  f32 dist = d.length();
  f32 gain = dist <= 1.0f ? 1.0f : 1.0f / dist;
  f32 pan = dist > 0 ? clamp(d.x / dist, -1.0f, 1.0f) : 0.0f;
  mixer_.set_volume(p.voice, p.volume * gain);
  mixer_.set_pan(p.voice, pan);
}

void SampleManager::set_volume(VoiceId v, f32 volume) {
  for (Playing& p : playing_)
    if (p.used && p.voice == v) {
      p.volume = volume;
      if (p.sample->can_apply_3d()) apply_3d(p);
      else mixer_.set_volume(v, volume);
      return;
    }
  mixer_.set_volume(v, volume);
}

void SampleManager::change_playing_pitch(f32 pitch) {
  for (Playing& p : playing_)
    if (p.used && mixer_.state(p.voice) == VoiceState::Playing) mixer_.set_pitch(p.voice, pitch);
}

void SampleManager::stop_all() {
  for (Playing& p : playing_)
    if (p.used) {
      mixer_.stop(p.voice);
      p = Playing();
    }
  last_starts_.clear();
}

void SampleManager::pause_resume(bool resume) {
  if (!enabled_samples) return;
  for (Playing& p : playing_) {
    if (!p.used) continue;
    VoiceState s = mixer_.state(p.voice);
    if (resume && s == VoiceState::Paused) mixer_.resume(p.voice);
    if (!resume && s == VoiceState::Playing) mixer_.pause(p.voice);
  }
}

void SampleManager::update(const BrainGameTime&) {
  if (!enabled_samples) return;
  for (Playing& p : playing_) {
    if (!p.used) continue;
    VoiceState s = mixer_.state(p.voice);
    if (s == VoiceState::Stopped) p = Playing();  // Dispose
    else if (p.sample->can_apply_3d()) apply_3d(p);
  }
}

// --- MusicManager ---------------------------------------------------------------------------------

void MusicManager::play_music(const Array<u8>* song, bool loop) {
  if (song == current_) return;
  if (current_ && state_ == State::Playing) {
    state_ = State::Stopped;
    mixer_.stop_music();
  }
  current_ = song;
  mixer_.set_music_volume(saved_volume_);
  paused_ = false;
  if (song) mixer_.play_music(song->data(), song->size(), loop);
  state_ = State::Playing;
  if (!enabled_music) {
    state_ = State::Paused;
    mixer_.pause_music(true);
  }
}

void MusicManager::pause_music() {
  if (current_ && !paused_) {
    if (enabled_music) mixer_.pause_music(true);
    paused_ = true;
    state_ = State::Paused;
  }
}

void MusicManager::resume_music() {
  if (current_ && paused_) {
    if (enabled_music) {
      mixer_.set_music_volume(saved_volume_);
      mixer_.pause_music(false);
    }
    paused_ = false;
    state_ = State::Playing;
  }
}

void MusicManager::stop_music() {
  if (current_ && state_ != State::Stopped) {
    state_ = State::Stopped;
    paused_ = false;
    mixer_.stop_music();
    mixer_.set_music_volume(saved_volume_);
  }
  current_ = nullptr;
}

f32 MusicManager::fade_volume() const {
  return math_helper::lerp(source_volume, target_volume, (f32)elapsed_.ticks / (f32)fade_duration_.ticks);
}

void MusicManager::fade_music(f32 target, TimeSpan duration) {
  source_volume = master_volume();
  target_volume = target;
  fade_duration_ = duration;
  elapsed_ = TimeSpan();
  fading_ = true;
}

void MusicManager::cancel_fade() {
  if (fading_) {
    fading_ = false;
    stop_music();
  }
}

void MusicManager::update(const BrainGameTime& t) {
  if (!services().game_active) return;
  if (current_ && state_ == State::Stopped) {
    current_ = nullptr;
    paused_ = false;
  }
  if (fading_ && !paused_ && state_ == State::Playing) {
    elapsed_.ticks += t.elapsed_game().ticks;
    if (elapsed_.ticks >= fade_duration_.ticks) {
      elapsed_ = fade_duration_;
      fading_ = false;
    }
    mixer_.set_music_volume(fade_volume());
    if (!fading_) {  // as in the original, every fade ends by stopping the music
      stop_music();
      on_fade_out();
    }
  }
}

// --- Music ----------------------------------------------------------------------------------------

void Music::play(bool loop) {
  state_ = MusicManager::State::Playing;
  if (services().music) services().music->play_music(song_, loop);
}
void Music::pause() {
  state_ = MusicManager::State::Paused;
  if (services().music) services().music->pause_music();
}
void Music::resume() {
  state_ = MusicManager::State::Playing;
  if (services().music) services().music->resume_music();
}
void Music::stop() {
  state_ = MusicManager::State::Stopped;
  if (services().music) services().music->stop_music();
}
void Music::fade(f32 target, TimeSpan d) {
  if (services().music) services().music->fade_music(target, d);
  state_ = target == 0 ? MusicManager::State::Stopped : MusicManager::State::Playing;
}
void Music::cancel_fade() {
  if (services().music) services().music->cancel_fade();
  state_ = services().music && services().music->master_volume() == 0 ? MusicManager::State::Stopped
                                                                     : MusicManager::State::Playing;
}

}  // namespace brain
