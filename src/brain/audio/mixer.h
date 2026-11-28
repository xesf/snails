#pragma once
// Software mixer replacing XNA's SoundEffect/SoundEffectInstance and Song/MediaPlayer
// (docs/PLAN.md 3.1). Platform independent: the platform's audio callback calls mix().
//
// - Voices play 16-bit PCM sounds (SND1) with volume, pitch and pan, looping or one-shot.
//   Pitch follows XNA: -1..1 is one octave down..up, applied as resampling.
// - One music stream decodes QOA (MUS1) a frame at a time on the audio thread.
// - Output is interleaved stereo float at the device rate; sources are resampled linearly.
// All public methods are safe to call from the game thread while the audio thread mixes.

#include <atomic>

#include "codec/audio.h"

namespace brain {

struct Sound {
  u32 sample_rate = 0;
  u32 channels = 0;  // 1 or 2
  Array<i16> samples;
  u32 frames() const { return channels ? samples.size() / channels : 0; }
};

// Parses an SND1/MUS1 payload header; for SND1 (PCM) also copies the samples into `out`.
bool sound_from_payload(const u8* data, u32 size, Sound& out, String* error = nullptr);

typedef u32 VoiceId;  // 0 = invalid

enum class VoiceState : u8 { Stopped, Playing, Paused };

class Mixer {
 public:
  static constexpr u32 MAX_VOICES = 32;

  explicit Mixer(u32 output_rate);

  // SoundEffectInstance. `sound` must outlive the voice.
  VoiceId play(const Sound* sound, f32 volume = 1, f32 pitch = 0, f32 pan = 0, bool loop = false);
  void stop(VoiceId v);
  void pause(VoiceId v);
  void resume(VoiceId v);
  void set_volume(VoiceId v, f32 volume);
  void set_pitch(VoiceId v, f32 pitch);
  void set_pan(VoiceId v, f32 pan);
  VoiceState state(VoiceId v) const;
  void stop_all();

  // SoundEffect.MasterVolume
  void set_master_volume(f32 v) { master_.store(v); }

  // MediaPlayer. `mus1` (a MUS1 payload) must outlive playback.
  bool play_music(const u8* mus1, u32 size, bool loop);
  void stop_music();
  void pause_music(bool paused);
  void set_music_volume(f32 v) { music_volume_.store(v); }
  bool music_playing() const;

  // Audio thread: writes `frames` interleaved stereo float samples.
  void mix(f32* out, u32 frames);

 private:
  struct Voice {
    const Sound* sound = nullptr;
    f64 position = 0;  // in source frames
    f32 volume = 1, pitch = 0, pan = 0;
    bool loop = false;
    VoiceState state = VoiceState::Stopped;
    u32 generation = 0;
  };
  struct Lock {
    std::atomic_flag& f;
    explicit Lock(std::atomic_flag& flag) : f(flag) { while (f.test_and_set(std::memory_order_acquire)) {} }
    ~Lock() { f.clear(std::memory_order_release); }
  };
  Voice* find(VoiceId v);
  const Voice* find(VoiceId v) const;
  bool refill_music();

  u32 rate_;
  mutable std::atomic_flag lock_ = ATOMIC_FLAG_INIT;
  Voice voices_[MAX_VOICES];
  std::atomic<f32> master_{1.0f};
  std::atomic<f32> music_volume_{1.0f};

  QoaReader music_;
  bool music_on_ = false, music_paused_ = false, music_loop_ = false;
  Array<i16> music_buf_;  // current decoded frame
  u32 music_buf_frames_ = 0;
  f64 music_pos_ = 0;     // position inside music_buf_ in source frames
};

}  // namespace brain
