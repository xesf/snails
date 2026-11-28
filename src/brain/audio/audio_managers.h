#pragma once
// Ports of BrainEngine.Resources.Sample / Music and BrainEngine.Audio.SampleManager / MusicManager,
// on top of the Mixer (which replaces SoundEffectInstance and MediaPlayer).

#include "audio/mixer.h"
#include "collision/collision.h"
#include "core/delegate.h"
#include "core/game_time.h"
#include "effects/transform_effects.h"

namespace brain {

class Object2D;

class Sample : public RefCounted, public Playable {
 public:
  enum class State : i8 { Invalid = -1, Playing = 0, Paused = 1, Stopped = 2 };
  Event<> on_fade_out;
  f32 source_volume = 0, target_volume = 0;
  f64 play_same_effect_min_time = 20;  // ms

  explicit Sample(const Sound* sound = nullptr, Object2D* emitter = nullptr);
  const Sound* sound() const { return sound_; }
  Object2D* emitter() const { return emitter_; }
  bool can_apply_3d() const { return can_apply_3d_; }
  void set_can_apply_3d(bool v) { can_apply_3d_ = v; }
  bool is_fading() const { return fading_; }
  bool is_playing() const;
  bool is_stopped() const;
  bool is_paused() const;

  void play() override;  // Playable: only if not already playing
  void play(bool loop) { if (!is_playing()) play_full(1.0f, 0, 0, loop); }
  void play_volume(f32 volume, bool loop = false) { if (!is_playing()) play_full(volume, 0, 0, loop); }
  void pause();
  void resume();
  void stop();
  State state() const;
  f32 fade_volume() const;
  void fade(f32 source, f32 target, TimeSpan duration);
  void fade_in(TimeSpan d) { if (!fading_) fade(0, 1, d); }
  void fade_out(TimeSpan d) { if (!fading_) fade(1, 0, d); }
  void fade_cancel() { fading_ = false; }
  void fade_update(const BrainGameTime& t);

  VoiceId instance() const { return instance_; }

 private:
  void play_full(f32 volume, f32 pitch, f32 pan, bool loop);
  const Sound* sound_;
  Object2D* emitter_;
  bool can_apply_3d_ = false;
  bool fading_ = false;
  TimeSpan elapsed_, fade_duration_;
  VoiceId instance_ = 0;
};

class SampleManager {
 public:
  static constexpr i32 MAX_SAMPLES = 32;
  static constexpr f32 FRACTION_3D = 250;

  explicit SampleManager(Mixer& mixer) : mixer_(mixer) {}
  bool enabled_samples = true;
  BoundingSquare audible_bounding_square;
  bool use_audible_bounding_square = false;

  Mixer& mixer() { return mixer_; }
  f32 master_volume() const { return master_volume_; }
  void set_master_volume(f32 v) { master_volume_ = v; mixer_.set_master_volume(v); }
  void set_audio_listener_position(Vector2 cam) { listener_ = sample_3d_position(cam); }
  static Vector3 sample_3d_position(Vector2 p) { return Vector3(p.x / FRACTION_3D, 0, p.y / FRACTION_3D); }

  // Returns the voice, or 0 when the same sound played less than its minimum interval ago or all
  // slots are busy.
  VoiceId play(Sample& sample, f32 volume = 1, f32 pitch = 0, f32 pan = 0, bool loop = false);
  void set_volume(VoiceId v, f32 volume);  // SoundEffectInstance.Volume (3D attenuation stays separate)
  void change_playing_pitch(f32 pitch);
  void stop_all();
  void resume_all() { pause_resume(true); }
  void pause_all() { pause_resume(false); }
  void disable_samples() { pause_all(); enabled_samples = false; }
  void enable_samples() { enabled_samples = true; resume_all(); }
  void update(const BrainGameTime& t);

 private:
  struct Playing {
    bool used = false;
    VoiceId voice = 0;
    Ref<Sample> sample;
    f32 volume = 1;
  };
  struct LastStart {
    const Sound* sound;
    f64 start_ms;
  };
  void pause_resume(bool resume);
  void apply_3d(Playing& p);
  Mixer& mixer_;
  Playing playing_[MAX_SAMPLES];
  Array<LastStart> last_starts_;
  Vector3 listener_;
  f32 master_volume_ = 1;
};

class MusicManager {
 public:
  enum class State : u8 { Stopped = 0, Playing = 1, Paused = 2 };
  static constexpr f32 DEFAULT_VOLUME = 0.5f;
  Event<> on_fade_out;
  bool enabled_music = true;
  f32 source_volume = 0, target_volume = 0;

  explicit MusicManager(Mixer& mixer) : mixer_(mixer) { set_master_volume(DEFAULT_VOLUME); }
  // A song is the MUS1 payload, which must stay alive while it plays (the ResourceManager keeps it).
  const Array<u8>* current_song() const { return current_; }
  f32 master_volume() const { return saved_volume_; }
  void set_master_volume(f32 v) { mixer_.set_music_volume(v); saved_volume_ = v; }
  bool is_music_active() const { return current_ && state_ != State::Stopped; }
  bool is_music_paused() const { return current_ && paused_; }

  void play_music(const Array<u8>* song, bool loop = false);
  void pause_music();
  void resume_music();
  void stop_music();
  f32 fade_volume() const;
  void fade_music(f32 target, i32 ms) { fade_music(target, TimeSpan::from_ms(ms)); }
  void fade_music(f32 target, TimeSpan duration);
  void cancel_fade();
  void update(const BrainGameTime& t);
  void disable_music() { enabled_music = false; pause_music(); }
  void enable_music() { enabled_music = true; resume_music(); }

 private:
  Mixer& mixer_;
  bool paused_ = false, fading_ = false;
  const Array<u8>* current_ = nullptr;
  f32 saved_volume_ = DEFAULT_VOLUME;
  State state_ = State::Stopped;
  TimeSpan elapsed_, fade_duration_;
};

class Music {
 public:
  explicit Music(const Array<u8>* song = nullptr) : song_(song) {}
  const Array<u8>* song() const { return song_; }
  bool is_playing() const { return state_ == MusicManager::State::Playing; }
  bool is_paused() const { return state_ == MusicManager::State::Paused; }
  bool is_stopped() const { return state_ == MusicManager::State::Stopped; }
  void play(bool loop = false);
  void pause();
  void resume();
  void stop();
  void fade(f32 target, TimeSpan duration);
  void cancel_fade();

 private:
  const Array<u8>* song_;
  MusicManager::State state_ = MusicManager::State::Stopped;
};

}  // namespace brain
