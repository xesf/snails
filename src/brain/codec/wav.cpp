#include <math.h>
#include <string.h>

#include "codec/audio.h"

namespace brain {

namespace {
u32 le32(const u8* p) { return (u32)p[0] | ((u32)p[1] << 8) | ((u32)p[2] << 16) | ((u32)p[3] << 24); }
u16 le16(const u8* p) { return (u16)(p[0] | (p[1] << 8)); }
void push32(Array<u8>& b, u32 v) { for (int i = 0; i < 4; ++i) b.push((u8)(v >> (i * 8))); }
void push16(Array<u8>& b, u16 v) { b.push((u8)v); b.push((u8)(v >> 8)); }
void push_tag(Array<u8>& b, const char* t) { for (int i = 0; i < 4; ++i) b.push((u8)t[i]); }
bool fail(String* e, const char* m) { if (e) *e = m; return false; }
}  // namespace

bool wav_decode(const u8* d, u32 size, PcmAudio& out, String* error) {
  if (size < 12 || memcmp(d, "RIFF", 4) != 0 || memcmp(d + 8, "WAVE", 4) != 0) return fail(error, "not a WAV file");
  u16 format = 0, channels = 0, bits = 0;
  u32 rate = 0;
  const u8* data = nullptr;
  u32 data_size = 0;
  for (u32 pos = 12; pos + 8 <= size;) {
    u32 len = le32(d + pos + 4);
    const u8* body = d + pos + 8;
    if (len > size - pos - 8) len = size - pos - 8;  // tolerate a truncated last chunk
    if (memcmp(d + pos, "fmt ", 4) == 0 && len >= 16) {
      format = le16(body);
      channels = le16(body + 2);
      rate = le32(body + 4);
      bits = le16(body + 14);
      if (format == 0xFFFE && len >= 26) format = le16(body + 24);  // WAVE_FORMAT_EXTENSIBLE subformat
    } else if (memcmp(d + pos, "data", 4) == 0) {
      data = body;
      data_size = len;
    }
    pos += 8 + len + (len & 1);
  }
  if (!data || !channels || !rate) return fail(error, "missing fmt or data chunk");
  bool pcm = format == 1 && (bits == 8 || bits == 16 || bits == 24 || bits == 32);
  bool flt = format == 3 && bits == 32;
  if (!pcm && !flt) return fail(error, "unsupported WAV sample format");
  u32 bytes = bits / 8;
  u32 count = data_size / bytes;
  count -= count % channels;
  out.sample_rate = rate;
  out.channels = channels;
  out.samples.resize(count);
  for (u32 i = 0; i < count; ++i) {
    const u8* s = data + i * bytes;
    i32 v;
    if (flt) {
      f32 f;
      memcpy(&f, s, 4);
      f = f < -1.0f ? -1.0f : (f > 1.0f ? 1.0f : f);
      v = (i32)lrintf(f * 32767.0f);
    } else if (bits == 8) {
      v = ((i32)s[0] - 128) << 8;
    } else if (bits == 16) {
      v = (i16)le16(s);
    } else if (bits == 24) {
      v = (i32)(((u32)s[0] << 8) | ((u32)s[1] << 16) | ((u32)s[2] << 24)) >> 16;
    } else {
      v = (i32)le32(s) >> 16;
    }
    out.samples[i] = (i16)v;
  }
  return true;
}

void wav_encode(const PcmAudio& in, Array<u8>& out) {
  out.clear();
  u32 data_size = in.samples.size() * 2;
  push_tag(out, "RIFF");
  push32(out, 36 + data_size);
  push_tag(out, "WAVE");
  push_tag(out, "fmt ");
  push32(out, 16);
  push16(out, 1);
  push16(out, (u16)in.channels);
  push32(out, in.sample_rate);
  push32(out, in.sample_rate * in.channels * 2);
  push16(out, (u16)(in.channels * 2));
  push16(out, 16);
  push_tag(out, "data");
  push32(out, data_size);
  for (i16 s : in.samples) push16(out, (u16)s);
}

f64 pcm_snr_db(const PcmAudio& a, const PcmAudio& b) {
  f64 sig = 0, noise = 0;
  u32 n = min(a.samples.size(), b.samples.size());
  for (u32 i = 0; i < n; ++i) {
    f64 x = a.samples[i], e = (f64)a.samples[i] - b.samples[i];
    sig += x * x;
    noise += e * e;
  }
  if (noise == 0) return 200.0;
  if (sig == 0) return 0.0;
  return 10.0 * log10(sig / noise);
}

}  // namespace brain
