#include "player/achievements.h"

#include "game_services.h"
#include "localization/language_manager.h"
#include "resources/resource_manager.h"

namespace brain {

BrainAchievement::BrainAchievement(StrView d, StrView b, StrView f, StrView s)
    : difficulty_res_(d), ballon_res_(b), text_font_res_(f), play_sound_res_(s) {}

String BrainAchievement::difficulty_sprite() const {
  switch (difficulty) {
    case 1: return String("AwardBronze");
    case 2: return String("AwardSilver");
    case 3: return String("AwardGold");
    default: return String();
  }
}

void BrainAchievement::load_content(ResourceManager& rm) {
  bubble_out_ = rm.sample(play_sound_res_, CACHE_STATIC, this);
  font_ = rm.text_font(text_font_res_, CACHE_STATIC);
  sprite_difficulty_ = rm.sprite(String::format("%s/%s", difficulty_res_.c_str(), difficulty_sprite().c_str()), CACHE_STATIC);
  if (!ballon_res_.empty()) sprite_ballon_ = rm.sprite(ballon_res_, CACHE_STATIC);
}

void BrainAchievement::init_from_record(const Record& r) {
  event_type = r.get_int("EventType");
  difficulty = r.get_int("Difficulty");
  quantity = r.get_int("Quantity", 0);
  show_on_app_store = r.get_bool("ShowOnAppStore", false);
  String q = String::format("%d", quantity);
  for (const Record& d : r.children) {
    if (d.name != StrView("Description")) continue;
    LanguageCode lang = language_manager::default_system_language(d.get_string("language"));  // Enum.Parse, case-insensitive
    String text = d.get_string("text");
    String replaced;
    StrView v = text;
    for (u32 i = 0; i < v.len;) {  // Replace("%Quantity%", Quantity)
      if (v.sub(i).starts_with("%Quantity%")) {
        replaced.append(q);
        i += 10;
      } else {
        replaced.push(v[i++]);
      }
    }
    descriptions_[(u32)lang] = replaced;
    has_description_[(u32)lang] = true;
  }
}

String BrainAchievement::description() const {
  u32 l = (u32)services().current_language;
  return has_description_[l] ? descriptions_[l] : String();
}

void BrainAchievement::draw(SpriteBatch& sb) {
  sb.draw(services().rect_texture, rc_background_, nullptr, Color(60, 60, 60, 255));  // DrawRectangleFilled
  if (sprite_ballon_) sprite_ballon_->draw(sb, position());
  if (sprite_difficulty_) sprite_difficulty_->draw(sb, position() + Vector2(10, 0));
  if (font_) {
    font_->draw(sb, won_text_, position() + won_position_, Vector2(1, 1), Color(144, 238, 144, 255));  // LightGreen
    font_->draw(sb, description(), position() + desc_position_, Vector2(1, 1), Color::white());
  }
}

void BrainAchievement::show() {
  if (bubble_out_) bubble_out_->play();
  won_text_ = language_manager::get_string("MSG_ACHIEVEMENT_WON");
  f32 w = font_ ? font_->measure(won_text_) : 0, dw = font_ ? font_->measure(description()) : 0;
  rc_background_ = Rectangle((i32)position().x + 50, (i32)position().y + 5, (i32)max(w, dw) + 40, 60);
  f32 sw = sprite_difficulty_ ? (f32)sprite_difficulty_->width : 0;
  won_position_ = Vector2(sw + 20, 10);
  desc_position_ = Vector2(sw + 20, 30);
}

// --- Manager -------------------------------------------------------------------------------------

AchievementsManager::~AchievementsManager() {
  for (BrainAchievement* a : list_) delete a;
}

bool AchievementsManager::load(ResourceManager& rm, StrView asset) {
  const Record* r = rm.record(asset, CACHE_STATIC);
  if (!r) return false;
  init_from_record(*r, rm);
  return true;
}

void AchievementsManager::init_from_record(const Record& r, ResourceManager& rm) {
  pos_x_ = r.get_int("posX");
  pos_y_ = r.get_int("posY");
  String difficulty = r.get_string("difficultyRes"), ballon = r.get_string("ballonRes"),
         font = r.get_string("textFontRes"), sound = r.get_string("playSoundRes");
  Array<const Record*> recs;
  r.select("Achievements\\Achievement", recs);
  for (const Record* ar : recs) {
    BrainAchievement* a = new BrainAchievement(difficulty, ballon, font, sound);
    a->init_from_record(*ar);
    a->load_content(rm);
    a->set_position(Vector2((f32)pos_x_, (f32)pos_y_));
    if (achievement(a->event_type)) {  // Dictionary.Add would throw on a duplicate event type
      delete a;
      continue;
    }
    list_.push(a);
  }
}

void AchievementsManager::update(const BrainGameTime& t) {
  if (!has_achievements_in_queue()) return;
  if (queue_idx_ == -1) {
    queue_idx_ = 0;
    queue_[0]->show();
  }
  elapsed_display_ += t.elapsed_real().total_ms();
  if (elapsed_display_ > DISPLAY_TIME) {
    elapsed_display_ = 0;
    queue_[(u32)queue_idx_]->hide();
    if (queue_idx_ < (i32)queue_.size() - 1) {
      queue_idx_++;
      queue_[(u32)queue_idx_]->show();
    } else {
      queue_idx_ = -1;
    }
  }
  if (queue_idx_ == -1) {
    u32 w = 0;
    for (u32 i = 0; i < queue_.size(); ++i)
      if (queue_[i]->can_be_displayed) queue_[w++] = queue_[i];
    queue_.resize(w);
  }
}

void AchievementsManager::draw(SpriteBatch& sb) {
  if (has_achievements_in_queue() && queue_idx_ != -1) queue_[(u32)queue_idx_]->draw(sb);
}

void AchievementsManager::queue_achievement(i32 event_type) {
  BrainAchievement* a = achievement(event_type);
  if (!a) return;
  // SnailsiOS 69352f6: an achievement already in the queue is not queued again (it was shown twice).
  for (BrainAchievement* q : queue_)
    if (q == a) return;
  queue_.push(a);
  unregister(a->event_type);
}

BrainAchievement* AchievementsManager::achievement(i32 event_type) const {
  for (BrainAchievement* a : list_)
    if (a->event_type == event_type) return a;
  return nullptr;
}

AchievementsManager::Handlers* AchievementsManager::handlers(i32 event_type) {
  for (Handlers& h : events_)
    if (h.event_type == event_type) return &h;
  return nullptr;
}

void AchievementsManager::register_callback(i32 event_type, Callback handler) {
  Handlers* h = handlers(event_type);
  if (!h) {
    h = &events_.push();
    h->event_type = event_type;
  }
  h->callbacks.push(handler);
}

void AchievementsManager::unregister(i32 event_type) {
  for (u32 i = 0; i < events_.size(); ++i)
    if (events_[i].event_type == event_type) {
      for (u32 k = i; k + 1 < events_.size(); ++k) events_[k] = move(events_[k + 1]);
      events_.pop();
      return;
    }
}

void AchievementsManager::notify(i32 event_type) { verify(event_type); }

// A multicast delegate returns the last handler's result.
i32 AchievementsManager::verify(i32 event_type) {
  Handlers* h = handlers(event_type);
  if (!h || h->callbacks.empty()) return -1;
  Array<Callback> copy = h->callbacks;
  i32 result = -1;
  for (Callback& c : copy) result = c();
  return result;
}

}  // namespace brain
