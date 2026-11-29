#include "stages/gameplay_recorder.h"

#include <string.h>

#include "core/file.h"
#include "core/log.h"
#include "stages/gameplay_input.h"
#include "stages/stage.h"

namespace snails {

String GameplayRecorder::pending_playback, GameplayRecorder::pending_recording;
GameplayRecorder::Result GameplayRecorder::last_result;

namespace {

const char* STAMP = "SNAILS_GAMEPLAY";
const char* STAMP2 = "SNAILS_GAMEPLV2";  // files with a version
const char* VERSION_1_1 = "V1.1";       // added the version and the stage build number
const char* VERSION_1_2 = "V1.2";       // added the date, startup position, medal and score

// GameplayInput.GamePlayButtons.Pause is not recorded; Pause and TimeWarp from the player still
// work while playing.
constexpr u64 ACTIONS_TO_IGNORE = gameplay_buttons::Pause;
constexpr u64 ACCEPTED_WHILE_PLAYING = gameplay_buttons::Pause | gameplay_buttons::TimeWarp;

// .NET BinaryReader / BinaryWriter, little-endian.
struct Reader {
  const Array<u8>& d;
  u32 pos = 0;
  bool ok = true;
  bool take(void* out, u32 n) {
    if (!ok || pos + n > d.size()) return ok = false;
    memcpy(out, d.data() + pos, n);
    pos += n;
    return true;
  }
  i32 i32_() { i32 v = 0; take(&v, 4); return v; }
  u64 u64_() { u64 v = 0; take(&v, 8); return v; }
  f64 f64_() { f64 v = 0; take(&v, 8); return v; }
  String str() {  // 7-bit encoded length, then UTF-8
    u32 len = 0, shift = 0;
    for (;;) {
      u8 b = 0;
      if (!take(&b, 1) || shift > 28) { ok = false; return String(); }
      len |= (u32)(b & 0x7F) << shift;
      shift += 7;
      if (!(b & 0x80)) break;
    }
    if (!ok || pos + len > d.size()) { ok = false; return String(); }
    String s(StrView((const char*)d.data() + pos, len));
    pos += len;
    return s;
  }
  TimeSpan time_span() {  // ReadTimeSpan: hours, minutes, seconds, milliseconds
    i32 h = i32_(), m = i32_(), s = i32_(), ms = i32_();
    return TimeSpan{(((i64)h * 3600 + m * 60 + s) * 1000 + ms) * TimeSpan::TICKS_PER_MS};
  }
  Vector2 vector2() {
    f32 x = (f32)f64_();
    f32 y = (f32)f64_();
    return Vector2(x, y);
  }
};

struct Writer {
  Array<u8> d;
  void put(const void* p, u32 n) {
    for (u32 i = 0; i < n; ++i) d.push(((const u8*)p)[i]);
  }
  void i32_(i32 v) { put(&v, 4); }
  void u64_(u64 v) { put(&v, 8); }
  void f64_(f64 v) { put(&v, 8); }
  void str(StrView s) {
    u32 len = s.len;
    do {
      u8 b = (u8)(len & 0x7F);
      len >>= 7;
      if (len) b |= 0x80;
      d.push(b);
    } while (len);
    put(s.ptr, s.len);
  }
  void time_span(TimeSpan t) {
    i64 total_ms = t.ticks / TimeSpan::TICKS_PER_MS;
    i32_((i32)((total_ms / 3600000) % 24));  // TimeSpan.Hours
    i32_((i32)((total_ms / 60000) % 60));
    i32_((i32)((total_ms / 1000) % 60));
    i32_((i32)(total_ms % 1000));
  }
};

}  // namespace

bool GameplayRecorder::read(const char* filename, Record& rec, InputRecorderStream* items) {
  Array<u8> data;
  if (!file_read(filename, data)) {
    BRAIN_LOG_ERROR("could not read gameplay file %s", filename);
    return false;
  }
  Reader r{data};
  rec = Record();
  rec.filename = String(filename);
  String stamp = r.str();
  if (stamp != StrView(STAMP) && stamp != StrView(STAMP2)) {
    BRAIN_LOG_ERROR("gameplay file %s is invalid", filename);
    return false;
  }
  bool read_header = false;
  if (stamp == StrView(STAMP2)) {
    String version = r.str();
    if (version == StrView(VERSION_1_1)) {
      rec.version = version;
      rec.stage_key = r.str();
      rec.build_nr = r.i32_();
      rec.description = r.str();
      rec.time_taken = r.time_span();
      read_header = true;
    } else if (version == StrView(VERSION_1_2)) {
      rec.version = version;
      rec.stage_key = r.str();
      rec.build_nr = r.i32_();
      rec.description = r.str();
      for (int i = 0; i < 7; ++i) r.i32_();  // the file date
      rec.stage_startup_position = r.vector2();
      rec.time_taken = r.time_span();
      rec.medal_won = r.i32_();
      rec.total_score = r.i32_();
      read_header = true;
    }
    // As in the original: an unknown version falls through to the old format.
  }
  if (!read_header) {  // old format: key, description, time taken
    rec.stage_key = r.str();
    rec.description = r.str();
    rec.time_taken = r.time_span();
  }
  if (items) {
    i32 count = r.i32_();
    for (i32 i = 0; i < count && r.ok; ++i) {
      u64 action = r.u64_();
      f64 ms = r.f64_();
      Vector2 pos = r.vector2();
      items->append(ms, action, pos);
    }
  }
  if (!r.ok) {
    BRAIN_LOG_ERROR("gameplay file %s is truncated", filename);
    return false;
  }
  return true;
}

void GameplayRecorder::attach(GameplayInput* input) {
  if (input) input->on_after_update = Delegate<void(GameplayInput&, const BrainGameTime&)>::bind<GameplayRecorder, &GameplayRecorder::input_after_update>(this);
}

void GameplayRecorder::input_after_update(GameplayInput& input, const BrainGameTime& t) {
  if (!enabled) return;
  recorder_.update(t, input.game_buttons & ~ACTIONS_TO_IGNORE, input.motion_position);
  if (state_ != State::Playing) return;
  if (const InputRecorderStream::Item* item = recorder_.current_item()) {
    u64 accepted = input.game_buttons & ACCEPTED_WHILE_PLAYING;
    input.game_buttons = item->action | accepted;
    input.motion_position = item->position;
  }
}

void GameplayRecorder::start_recording() {
  recorder_.start_recording();
  state_ = State::Recording;
}

void GameplayRecorder::play() {
  recorder_.play_back();
  state_ = State::Playing;
}

void GameplayRecorder::stop() {
  recorder_.stop();
  state_ = State::Stopped;
}

void GameplayRecorder::pause() {
  state_before_pause_ = state_;
  state_ = State::Paused;
}

bool GameplayRecorder::save(const char* filename, StrView description) const {
  Writer w;
  w.str(STAMP2);
  w.str(VERSION_1_2);
  w.str(stage_->level_stage.stage_key);
  w.i32_(stage_->build_nr);
  w.str(description);
  for (int i = 0; i < 7; ++i) w.i32_(0);  // the file date: no wall clock in the runtime
  Vector2 poi = stage_->startup_camera_poi();
  w.f64_(poi.x);
  w.f64_(poi.y);
  w.time_span(stage_->stats.time_taken);
  w.i32_((i32)stage_->stats.medal_won);
  w.i32_(stage_->stats.total_score);
  const InputRecorderStream& s = recorder_.stream();
  w.i32_((i32)s.count());
  for (u32 i = 0; i < s.count(); ++i) {
    w.u64_(s[i].action);
    w.f64_(s[i].ms);
    w.f64_(s[i].position.x);
    w.f64_(s[i].position.y);
  }
  return file_write_atomic(filename, w.d.data(), w.d.size());
}

bool GameplayRecorder::load(const char* filename) {
  recorder_.stream().clear();
  if (!read(filename, loaded_, &recorder_.stream())) return false;
  if (loaded_.stage_key != stage_->level_stage.stage_key) {
    BRAIN_LOG_ERROR("gameplay file %s is not from the current stage", filename);
    recorder_.stream().clear();
    return false;
  }
  if (loaded_.stage_startup_position != Vector2()) stage_->camera().move_to(loaded_.stage_startup_position);
  return true;
}

}  // namespace snails
