#include <math.h>
#include <string.h>

#include "audio/mixer.h"
#include "content/formats.h"
#include "test.h"

using namespace brain;

static Sound ramp(u32 rate, u32 frames) {
  Sound s;
  s.sample_rate = rate;
  s.channels = 1;
  s.samples.resize(frames);
  for (u32 i = 0; i < frames; ++i) s.samples[i] = (i16)(i * 100);
  return s;
}

TEST(mixer_plays_and_stops_one_shot) {
  Mixer m(1000);
  Sound s = ramp(1000, 10);
  VoiceId v = m.play(&s, 1.0f);
  CHECK(v != 0 && m.state(v) == VoiceState::Playing);
  f32 out[32 * 2];
  m.mix(out, 32);
  CHECK(fabsf(out[0]) < 1e-6f);                               // sample 0
  CHECK(fabsf(out[2 * 3] - 300.0f / 32768.0f) < 1e-6f);       // left, sample 3
  CHECK(fabsf(out[2 * 3 + 1] - 300.0f / 32768.0f) < 1e-6f);   // mono goes to both sides
  CHECK(out[2 * 12] == 0.0f);                                 // ended after 10 frames
  CHECK(m.state(v) == VoiceState::Stopped);
}

TEST(mixer_pitch_pan_volume_loop) {
  Mixer m(1000);
  Sound s = ramp(1000, 8);
  VoiceId v = m.play(&s, 0.5f, 1.0f, 1.0f, true);  // half volume, one octave up, hard right, looping
  f32 out[8 * 2];
  m.mix(out, 8);
  CHECK(out[0] == 0.0f && out[2] == 0.0f);                       // left silent at pan +1
  CHECK(fabsf(out[2 * 1 + 1] - 200.0f / 32768.0f * 0.5f) < 1e-6f);  // step 2: frame 1 plays sample 2
  CHECK(m.state(v) == VoiceState::Playing);                      // looping keeps it alive
  m.pause(v);
  m.mix(out, 8);
  CHECK(out[1] == 0.0f && m.state(v) == VoiceState::Paused);
  m.stop(v);
  CHECK(m.state(v) == VoiceState::Stopped);
  CHECK(m.state(v + 256) == VoiceState::Stopped);  // stale or unknown ids are harmless
}

TEST(mixer_streams_music) {
  PcmAudio pcm;
  pcm.sample_rate = 8000;
  pcm.channels = 2;
  pcm.samples.resize(6000 * 2);  // more than one QOA frame
  for (u32 i = 0; i < 6000; ++i) {
    pcm.samples[i * 2] = (i16)(8000 * sin(i * 0.05));
    pcm.samples[i * 2 + 1] = (i16)(8000 * cos(i * 0.05));
  }
  Array<u8> qoa, payload;
  qoa_encode(pcm, qoa);
  u8 hdr[AUDIO_HEADER_SIZE] = {0x40, 0x1F, 0, 0, 2, 1, (u8)AudioCodec::Qoa, 0, 0x70, 0x17, 0, 0};
  for (u8 b : hdr) payload.push(b);
  for (u8 b : qoa) payload.push(b);
  Mixer m(8000);
  CHECK(m.play_music(payload.data(), payload.size(), false));
  Array<f32> out;
  out.resize(7000 * 2);
  m.mix(out.data(), 7000);
  f64 err = 0;
  for (u32 i = 100; i < 5900; ++i) err += fabs(out[i * 2] - pcm.samples[i * 2] / 32768.0);
  CHECK(err / 5800 < 0.01);                                   // follows the source across frames
  CHECK(out[6500 * 2] == 0.0f && !m.music_playing());        // stopped at the end
}
