#pragma once
// PCM audio, WAV files and the QOA codec ("Quite OK Audio", https://qoaformat.org):
// lossy, about 3.2 bits per sample, fixed-size frames that decode independently (good for streaming).

#include "core/array.h"
#include "core/str.h"

namespace brain {

struct PcmAudio {
  u32 sample_rate = 0;
  u32 channels = 0;
  Array<i16> samples;  // interleaved; frames = samples.size() / channels
  u32 frames() const { return channels ? samples.size() / channels : 0; }
};

// RIFF/WAVE: PCM 8/16/24/32-bit and IEEE float 32-bit, any channel count; converted to 16-bit.
bool wav_decode(const u8* data, u32 size, PcmAudio& out, String* error = nullptr);
void wav_encode(const PcmAudio& in, Array<u8>& out);  // PCM 16-bit

// QOA file: "qoaf" header plus frames of up to 5120 samples per channel.
constexpr u32 QOA_MAX_CHANNELS = 8;
constexpr u32 QOA_FRAME_SAMPLES = 5120;
void qoa_encode(const PcmAudio& in, Array<u8>& out);
bool qoa_decode(const u8* data, u32 size, PcmAudio& out, String* error = nullptr);

// Frame-by-frame QOA decoding for streaming (music). The data must stay alive while reading.
class QoaReader {
 public:
  bool open(const u8* data, u32 size, String* error = nullptr);
  // Decodes the next frame (up to QOA_FRAME_SAMPLES per channel, interleaved). Returns the number
  // of frames (samples per channel) written, 0 at the end or on corrupt data (see failed()).
  u32 read_frame(i16* out);
  void rewind() { pos_ = 8; done_ = 0; }
  bool failed() const { return failed_; }
  u32 channels() const { return channels_; }
  u32 sample_rate() const { return rate_; }
  u32 total_frames() const { return total_; }

 private:
  const u8* data_ = nullptr;
  u32 size_ = 0, pos_ = 8, done_ = 0, total_ = 0, channels_ = 0, rate_ = 0;
  bool failed_ = false;
};

// Signal-to-noise ratio of b against reference a, in dB (both the same shape).
f64 pcm_snr_db(const PcmAudio& a, const PcmAudio& b);

}  // namespace brain
