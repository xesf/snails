// QOA codec, written from the format specification (https://qoaformat.org).
//
// File:  "qoaf" (u32 BE) | samples per channel (u32 BE) | frames...
// Frame: u8 channels | u24 sample rate | u16 samples per channel in frame | u16 frame size (bytes)
//        | per channel LMS state: 4 x i16 history, 4 x i16 weights (all big-endian)
//        | slices: u64 BE each, interleaved by channel; 4-bit scale factor + 20 x 3-bit residuals
// Each sample: prediction = sum(history * weights) >> 13; sample = clamp(prediction + dequant[sf][q]);
//              then the LMS weights adapt by (dequantized residual >> 4).

#include "codec/audio.h"

namespace brain {

namespace {

constexpr u32 SLICE_LEN = 20;
constexpr u32 LMS_LEN = 4;

const i32 kQuantTab[17] = {7, 7, 7, 5, 5, 3, 3, 1, 0, 0, 2, 2, 4, 4, 6, 6, 6};  // index: clamp(r, -8, 8) + 8
const i32 kScalefactorTab[16] = {1, 7, 21, 45, 84, 138, 211, 304, 421, 562, 731, 928, 1157, 1419, 1715, 2048};
const i32 kReciprocalTab[16] = {65536, 9363, 3121, 1457, 781, 475, 311, 216, 156, 117, 90, 71, 57, 47, 39, 32};
const f64 kDequant[8] = {0.75, -0.75, 2.5, -2.5, 4.5, -4.5, 7, -7};

i32 g_dequant[16][8];
bool g_dequant_ready = false;

void init_tables() {
  if (g_dequant_ready) return;
  for (int s = 0; s < 16; ++s)
    for (int q = 0; q < 8; ++q) {
      f64 v = kScalefactorTab[s] * kDequant[q];
      g_dequant[s][q] = (i32)(v < 0 ? v - 0.5 : v + 0.5);  // round half away from zero
    }
  g_dequant_ready = true;
}

struct Lms {
  i32 history[LMS_LEN];
  i32 weights[LMS_LEN];

  i32 predict() const {
    i32 p = 0;
    for (u32 i = 0; i < LMS_LEN; ++i) p += weights[i] * history[i];
    return p >> 13;
  }
  void update(i32 sample, i32 residual) {
    i32 delta = residual >> 4;
    for (u32 i = 0; i < LMS_LEN; ++i) weights[i] += history[i] < 0 ? -delta : delta;
    for (u32 i = 0; i < LMS_LEN - 1; ++i) history[i] = history[i + 1];
    history[LMS_LEN - 1] = sample;
  }
};

i32 clamp_s16(i32 v) { return v < -32768 ? -32768 : (v > 32767 ? 32767 : v); }

// Division by the scale factor, rounding away from zero (spec's qoa_div).
i32 qdiv(i32 v, i32 sf) {
  i32 r = kReciprocalTab[sf];
  i32 n = (v * r + (1 << 15)) >> 16;
  n = n + ((v > 0) - (v < 0)) - ((n > 0) - (n < 0));
  return n;
}

void put_be(Array<u8>& out, u64 v, int bytes) {
  for (int i = bytes - 1; i >= 0; --i) out.push((u8)(v >> (i * 8)));
}
u64 get_be(const u8* p, int bytes) {
  u64 v = 0;
  for (int i = 0; i < bytes; ++i) v = (v << 8) | p[i];
  return v;
}

}  // namespace

void qoa_encode(const PcmAudio& in, Array<u8>& out) {
  init_tables();
  BRAIN_ASSERT(in.channels >= 1 && in.channels <= QOA_MAX_CHANNELS);
  const u32 ch = in.channels, total = in.frames();
  out.clear();
  put_be(out, 0x716f6166, 4);  // "qoaf"
  put_be(out, total, 4);

  Lms lms[QOA_MAX_CHANNELS];
  for (u32 c = 0; c < ch; ++c) {
    for (u32 i = 0; i < LMS_LEN; ++i) lms[c].history[i] = 0;
    lms[c].weights[0] = 0;
    lms[c].weights[1] = 0;
    lms[c].weights[2] = -(1 << 13);
    lms[c].weights[3] = 1 << 14;
  }
  i32 prev_sf[QOA_MAX_CHANNELS] = {0};

  for (u32 start = 0; start < total; start += QOA_FRAME_SAMPLES) {
    u32 fs = min(QOA_FRAME_SAMPLES, total - start);
    u32 slices = (fs + SLICE_LEN - 1) / SLICE_LEN;
    u32 frame_size = 8 + LMS_LEN * 4 * ch + 8 * slices * ch;
    put_be(out, ch, 1);
    put_be(out, in.sample_rate, 3);
    put_be(out, fs, 2);
    put_be(out, frame_size, 2);
    for (u32 c = 0; c < ch; ++c) {
      for (u32 i = 0; i < LMS_LEN; ++i) put_be(out, (u16)(i16)lms[c].history[i], 2);
      for (u32 i = 0; i < LMS_LEN; ++i) put_be(out, (u16)(i16)lms[c].weights[i], 2);
    }
    for (u32 s0 = 0; s0 < fs; s0 += SLICE_LEN) {
      u32 slen = min(SLICE_LEN, fs - s0);
      for (u32 c = 0; c < ch; ++c) {
        // Try every scale factor (starting with the previous slice's), keep the lowest error.
        u64 best_err = ~0ull, best_slice = 0;
        Lms best_lms = lms[c];
        i32 best_sf = 0;
        for (i32 k = 0; k < 16; ++k) {
          i32 sf = (k + prev_sf[c]) & 15;
          Lms l = lms[c];
          u64 slice = (u64)sf, err = 0;
          for (u32 i = 0; i < slen; ++i) {
            i32 sample = in.samples[(start + s0 + i) * ch + c];
            i32 pred = l.predict();
            i32 r = sample - pred;
            i32 q = kQuantTab[clamp(qdiv(r, sf), -8, 8) + 8];
            i32 deq = g_dequant[sf][q];
            i32 rec = clamp_s16(pred + deq);
            i64 e = (i64)sample - rec;
            err += (u64)(e * e);
            if (err > best_err) break;
            l.update(rec, deq);
            slice = (slice << 3) | (u64)q;
          }
          if (err < best_err) {
            best_err = err;
            best_slice = slice;
            best_lms = l;
            best_sf = sf;
          }
        }
        prev_sf[c] = best_sf;
        lms[c] = best_lms;
        best_slice <<= (SLICE_LEN - slen) * 3;  // short last slice: pad with zero residuals
        put_be(out, best_slice, 8);
      }
    }
  }
}

bool QoaReader::open(const u8* d, u32 size, String* error) {
  init_tables();
  data_ = d;
  size_ = size;
  failed_ = false;
  rewind();
  auto fail = [&](const char* m) { if (error) *error = m; failed_ = true; return false; };
  if (size < 16 || get_be(d, 4) != 0x716f6166) return fail("not a QOA file");
  total_ = (u32)get_be(d + 4, 4);
  if (total_ == 0) return fail("streaming QOA (unknown length) is not supported");
  channels_ = d[8];
  rate_ = (u32)get_be(d + 9, 3);
  if (channels_ == 0 || channels_ > QOA_MAX_CHANNELS || rate_ == 0) return fail("bad QOA frame header");
  return true;
}

u32 QoaReader::read_frame(i16* out) {
  if (failed_ || done_ >= total_) return 0;
  const u8* d = data_;
  if (pos_ + 8 > size_) { failed_ = true; return 0; }
  u32 ch = d[pos_], rate = (u32)get_be(d + pos_ + 1, 3), fs = (u32)get_be(d + pos_ + 4, 2);
  u32 frame_size = (u32)get_be(d + pos_ + 6, 2);
  u32 slices = (fs + SLICE_LEN - 1) / SLICE_LEN;
  if (ch != channels_ || rate != rate_ || fs == 0 || fs > QOA_FRAME_SAMPLES || fs > total_ - done_ ||
      frame_size != 8 + LMS_LEN * 4 * ch + 8 * slices * ch || pos_ + frame_size > size_) {
    failed_ = true;
    return 0;
  }
  const u8* p = d + pos_ + 8;
  Lms lms[QOA_MAX_CHANNELS];
  for (u32 c = 0; c < ch; ++c) {
    for (u32 i = 0; i < LMS_LEN; ++i) lms[c].history[i] = (i16)get_be(p + i * 2, 2);
    for (u32 i = 0; i < LMS_LEN; ++i) lms[c].weights[i] = (i16)get_be(p + 8 + i * 2, 2);
    p += 16;
  }
  for (u32 s0 = 0; s0 < fs; s0 += SLICE_LEN) {
    u32 slen = min(SLICE_LEN, fs - s0);
    for (u32 c = 0; c < ch; ++c) {
      u64 slice = get_be(p, 8);
      p += 8;
      i32 sf = (i32)(slice >> 60);
      for (u32 i = 0; i < slen; ++i) {
        i32 q = (i32)((slice >> 57) & 7);
        slice <<= 3;
        i32 deq = g_dequant[sf][q];
        i32 rec = clamp_s16(lms[c].predict() + deq);
        lms[c].update(rec, deq);
        out[(s0 + i) * ch + c] = (i16)rec;
      }
    }
  }
  pos_ += frame_size;
  done_ += fs;
  return fs;
}

bool qoa_decode(const u8* d, u32 size, PcmAudio& out, String* error) {
  QoaReader r;
  if (!r.open(d, size, error)) return false;
  out.channels = r.channels();
  out.sample_rate = r.sample_rate();
  out.samples.resize(r.total_frames() * r.channels());
  u32 done = 0;
  while (done < r.total_frames()) {
    u32 n = r.read_frame(out.samples.data() + done * r.channels());
    if (n == 0) break;
    done += n;
  }
  if (done != r.total_frames()) {
    if (error) *error = r.failed() ? "corrupt QOA frame" : "QOA sample count mismatch";
    return false;
  }
  return true;
}

}  // namespace brain
