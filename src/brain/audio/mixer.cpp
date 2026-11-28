#include "audio/mixer.h"

#include <math.h>
#include <string.h>

#include "content/formats.h"

namespace brain {

bool sound_from_payload(const u8* d, u32 size, Sound& out, String* error) {
  auto fail = [error](const char* m) { if (error) *error = m; return false; };
  if (size < AUDIO_HEADER_SIZE) return fail("audio payload too small");
  out.sample_rate = (u32)d[0] | ((u32)d[1] << 8) | ((u32)d[2] << 16) | ((u32)d[3] << 24);
  out.channels = d[4];
  u32 frames = (u32)d[8] | ((u32)d[9] << 8) | ((u32)d[10] << 16) | ((u32)d[11] << 24);
  if (out.sample_rate == 0 || out.channels < 1 || out.channels > 2) return fail("unsupported audio format");
  if (d[6] == (u8)AudioCodec::Pcm16) {
    if (size - AUDIO_HEADER_SIZE != frames * out.channels * 2) return fail("PCM size mismatch");
    out.samples.resize(frames * out.channels);
    memcpy(out.samples.data(), d + AUDIO_HEADER_SIZE, frames * out.channels * 2);  // little-endian hosts
    return true;
  }
  if (d[6] == (u8)AudioCodec::Qoa) {
    PcmAudio pcm;
    String err;
    if (!qoa_decode(d + AUDIO_HEADER_SIZE, size - AUDIO_HEADER_SIZE, pcm, &err)) return fail("corrupt QOA data");
    out.samples = move(pcm.samples);
    return true;
  }
  return fail("unknown audio codec");
}

Mixer::Mixer(u32 output_rate) : rate_(output_rate) { music_buf_.resize(QOA_FRAME_SAMPLES * 2); }

Mixer::Voice* Mixer::find(VoiceId v) {
  u32 i = (v & 0xFF) - 1;
  if (v == 0 || i >= MAX_VOICES || voices_[i].generation != (v >> 8)) return nullptr;
  return &voices_[i];
}
const Mixer::Voice* Mixer::find(VoiceId v) const { return const_cast<Mixer*>(this)->find(v); }

VoiceId Mixer::play(const Sound* s, f32 volume, f32 pitch, f32 pan, bool loop) {
  if (!s || s->frames() == 0) return 0;
  Lock l(lock_);
  for (u32 i = 0; i < MAX_VOICES; ++i) {
    Voice& v = voices_[i];
    if (v.state != VoiceState::Stopped) continue;
    v.sound = s;
    v.position = 0;
    v.volume = volume;
    v.pitch = pitch;
    v.pan = pan;
    v.loop = loop;
    v.state = VoiceState::Playing;
    v.generation = (v.generation + 1) & 0xFFFFFF;
    return (v.generation << 8) | (i + 1);
  }
  return 0;  // all voices busy (SampleManager keeps its own pool below this limit)
}

#define VOICE_OP(name, body)          \
  void Mixer::name {                  \
    Lock l(lock_);                    \
    if (Voice* p = find(v)) { body; } \
  }
VOICE_OP(stop(VoiceId v), p->state = VoiceState::Stopped)
VOICE_OP(pause(VoiceId v), if (p->state == VoiceState::Playing) p->state = VoiceState::Paused)
VOICE_OP(resume(VoiceId v), if (p->state == VoiceState::Paused) p->state = VoiceState::Playing)
VOICE_OP(set_volume(VoiceId v, f32 volume), p->volume = volume)
VOICE_OP(set_pitch(VoiceId v, f32 pitch), p->pitch = pitch)
VOICE_OP(set_pan(VoiceId v, f32 pan), p->pan = pan)
#undef VOICE_OP

VoiceState Mixer::state(VoiceId v) const {
  Lock l(lock_);
  const Voice* p = find(v);
  return p ? p->state : VoiceState::Stopped;
}

void Mixer::stop_all() {
  Lock l(lock_);
  for (Voice& v : voices_) v.state = VoiceState::Stopped;
}

bool Mixer::play_music(const u8* d, u32 size, bool loop) {
  Lock l(lock_);
  music_on_ = false;
  if (size < AUDIO_HEADER_SIZE || d[6] != (u8)AudioCodec::Qoa) return false;
  if (!music_.open(d + AUDIO_HEADER_SIZE, size - AUDIO_HEADER_SIZE) || music_.channels() > 2) return false;
  music_loop_ = loop;
  music_paused_ = false;
  music_buf_frames_ = 0;
  music_pos_ = 0;
  music_on_ = true;
  return true;
}

void Mixer::stop_music() {
  Lock l(lock_);
  music_on_ = false;
}

void Mixer::pause_music(bool paused) {
  Lock l(lock_);
  music_paused_ = paused;
}

bool Mixer::music_playing() const {
  Lock l(lock_);
  return music_on_ && !music_paused_;
}

bool Mixer::refill_music() {
  music_buf_frames_ = music_.read_frame(music_buf_.data());
  if (music_buf_frames_ == 0 && music_loop_ && !music_.failed()) {
    music_.rewind();
    music_buf_frames_ = music_.read_frame(music_buf_.data());
  }
  return music_buf_frames_ > 0;
}

// Gains for a pan in -1..1: full volume at centre on both sides, the far side fading to silence.
static void pan_gains(f32 pan, f32& l, f32& r) {
  l = pan > 0 ? 1.0f - pan : 1.0f;
  r = pan < 0 ? 1.0f + pan : 1.0f;
}

void Mixer::mix(f32* out, u32 frames) {
  memset(out, 0, frames * 2 * sizeof(f32));
  Lock l(lock_);
  f32 master = master_.load();
  for (Voice& v : voices_) {
    if (v.state != VoiceState::Playing) continue;
    const Sound& s = *v.sound;
    u32 n = s.frames(), ch = s.channels;
    f64 step = (f64)s.sample_rate / (f64)rate_ * exp2((f64)v.pitch);
    f32 gl, gr;
    pan_gains(v.pan, gl, gr);
    f32 vol = v.volume * master;
    for (u32 i = 0; i < frames; ++i) {
      if (v.position >= (f64)n) {
        if (!v.loop) { v.state = VoiceState::Stopped; break; }
        v.position = fmod(v.position, (f64)n);
      }
      u32 i0 = (u32)v.position;
      u32 i1 = i0 + 1 < n ? i0 + 1 : (v.loop ? 0 : i0);
      f32 t = (f32)(v.position - (f64)i0);
      f32 a = s.samples[i0 * ch] + (s.samples[i1 * ch] - s.samples[i0 * ch]) * t;
      f32 b = ch == 2 ? s.samples[i0 * ch + 1] + (s.samples[i1 * ch + 1] - s.samples[i0 * ch + 1]) * t : a;
      out[i * 2] += a * (1.0f / 32768.0f) * vol * gl;
      out[i * 2 + 1] += b * (1.0f / 32768.0f) * vol * gr;
      v.position += step;
    }
  }
  if (music_on_ && !music_paused_) {
    f32 vol = music_volume_.load();
    u32 ch = music_.channels();
    f64 step = (f64)music_.sample_rate() / (f64)rate_;
    for (u32 i = 0; i < frames; ++i) {
      while (music_pos_ >= (f64)music_buf_frames_) {
        music_pos_ -= (f64)music_buf_frames_;
        if (!refill_music()) { music_on_ = false; break; }
      }
      if (!music_on_) break;
      // Linear interpolation inside the current frame (the last sample of a frame repeats).
      u32 i0 = (u32)music_pos_;
      u32 i1 = i0 + 1 < music_buf_frames_ ? i0 + 1 : i0;
      f32 t = (f32)(music_pos_ - (f64)i0);
      const i16* p = music_buf_.data();
      f32 a = p[i0 * ch] + (p[i1 * ch] - p[i0 * ch]) * t;
      f32 b = ch == 2 ? p[i0 * ch + 1] + (p[i1 * ch + 1] - p[i0 * ch + 1]) * t : a;
      out[i * 2] += a * (1.0f / 32768.0f) * vol;
      out[i * 2 + 1] += b * (1.0f / 32768.0f) * vol;
      music_pos_ += step;
    }
  }
  for (u32 i = 0; i < frames * 2; ++i) out[i] = out[i] < -1.0f ? -1.0f : (out[i] > 1.0f ? 1.0f : out[i]);
}

}  // namespace brain
