#pragma once
// System.Random from the .NET Framework (Knuth's subtractive generator), bit for bit, so a seeded
// run of the port draws the same numbers as the original (BrainGame.Rand). Mono uses the same code.

#include "core/types.h"

namespace brain {

class DotNetRandom {
 public:
  explicit DotNetRandom(i32 seed = 0) { reseed(seed); }

  void reseed(i32 seed) {
    constexpr i32 MSEED = 161803398;
    i32 subtraction = seed == INT32_MIN ? INT32_MAX : (seed < 0 ? -seed : seed);
    i32 mj = MSEED - subtraction;
    seed_array_[55] = mj;
    i32 mk = 1;
    for (i32 i = 1; i < 55; ++i) {
      i32 ii = (21 * i) % 55;
      seed_array_[ii] = mk;
      mk = mj - mk;
      if (mk < 0) mk += INT32_MAX;
      mj = seed_array_[ii];
    }
    for (i32 k = 1; k < 5; ++k)
      for (i32 i = 1; i < 56; ++i) {
        seed_array_[i] -= seed_array_[1 + (i + 30) % 55];
        if (seed_array_[i] < 0) seed_array_[i] += INT32_MAX;
      }
    inext_ = 0;
    inextp_ = 21;
  }

  i32 next() { return internal_sample(); }                 // Next(): 0 .. Int32.MaxValue - 1
  i32 next(i32 max) { return (i32)(sample() * max); }      // Next(maxValue)
  i32 next(i32 min, i32 max) {                             // Next(minValue, maxValue)
    i64 range = (i64)max - min;
    if (range <= INT32_MAX) return (i32)(sample() * (f64)range) + min;
    return (i32)((i64)(large_sample() * (f64)range) + min);
  }
  f64 next_double() { return sample(); }

 private:
  f64 sample() { return internal_sample() * (1.0 / INT32_MAX); }
  f64 large_sample() {
    i32 result = internal_sample();
    if (internal_sample() % 2 == 0) result = -result;
    f64 d = result;
    d += (INT32_MAX - 1);
    return d / (2.0 * INT32_MAX - 1);
  }
  i32 internal_sample() {
    i32 loc_inext = inext_ + 1, loc_inextp = inextp_ + 1;
    if (loc_inext >= 56) loc_inext = 1;
    if (loc_inextp >= 56) loc_inextp = 1;
    i32 ret = seed_array_[loc_inext] - seed_array_[loc_inextp];
    if (ret == INT32_MAX) ret--;
    if (ret < 0) ret += INT32_MAX;
    seed_array_[loc_inext] = ret;
    inext_ = loc_inext;
    inextp_ = loc_inextp;
    return ret;
  }

  i32 seed_array_[56];
  i32 inext_ = 0, inextp_ = 21;
};

}  // namespace brain
