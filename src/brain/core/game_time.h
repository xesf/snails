#pragma once
// Port of BrainEngine.BrainGameTime. Times are kept as .NET ticks (100 ns) so the two ways the
// original reads them stay distinct: TotalMilliseconds (a double) and Milliseconds (the integer
// millisecond component, 0..999), which several effects use.

#include "core/types.h"

namespace brain {

struct TimeSpan {
  i64 ticks = 0;
  static constexpr i64 TICKS_PER_MS = 10000;
  static constexpr i64 TICKS_PER_SECOND = 10000000;
  static TimeSpan from_ms(f64 ms) { return TimeSpan{(i64)(ms * TICKS_PER_MS)}; }
  f64 total_ms() const { return (f64)ticks / TICKS_PER_MS; }
  f64 total_seconds() const { return (f64)ticks / (TICKS_PER_MS * 1000); }
  i32 milliseconds() const { return (i32)((ticks / TICKS_PER_MS) % 1000); }  // TimeSpan.Milliseconds
  i32 seconds() const { return (i32)((ticks / TICKS_PER_SECOND) % 60); }      // TimeSpan.Seconds
  i32 minutes() const { return (i32)((ticks / (TICKS_PER_SECOND * 60)) % 60); }
  i32 hours() const { return (i32)((ticks / (TICKS_PER_SECOND * 3600)) % 24); }
};

class BrainGameTime {
 public:
  // Update(GameTime): elapsed game time is the real elapsed time times the integer multiplier.
  void update(TimeSpan elapsed, TimeSpan total) {
    elapsed_real_ = elapsed;
    total_real_ = total;
    elapsed_game_ = TimeSpan{elapsed.ticks * multiplier_};
    total_game_.ticks += elapsed_game_.ticks;
  }
  void set_multiplier(f32 m) {
    multiplier_ = (i32)m;
    elapsed_game_ = TimeSpan{elapsed_real_.ticks * multiplier_};
  }
  void reset() { multiplier_ = 1; }
  i32 multiplier() const { return multiplier_; }

  TimeSpan elapsed_game() const { return elapsed_game_; }
  TimeSpan total_game() const { return total_game_; }
  TimeSpan elapsed_real() const { return elapsed_real_; }
  TimeSpan total_real() const { return total_real_; }
  void set_elapsed_game(TimeSpan t) { elapsed_game_ = t; }

 private:
  TimeSpan elapsed_game_, total_game_, elapsed_real_, total_real_;
  i32 multiplier_ = 1;
};

}  // namespace brain
