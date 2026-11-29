#include "stage_objects/stage_prop.h"

#include <stdlib.h>
#include <string.h>

#include "configuration/game_settings.h"
#include "core/log.h"
#include "game_services.h"
#include "resources/resource_manager.h"
#include "stages/levels.h"

namespace snails {

Array<StageProp::Item> StageProp::items_;

const StageProp::Item* StageProp::item(StrView id) {
  for (const Item& i : items_)
    if (i.id == id) return &i;
  return nullptr;
}

Ref<StageProp> StageProp::create(StrView pid) {
  Ref<StageProp> p = make_ref<StageProp>();
  p->id = ID;
  p->prop_id = pid;
  p->properties_ = item(pid);
  if (p->properties_) p->draw_in_foreground = p->properties_->foreground;
  p->load_content();
  return p;
}

void StageProp::copy(const StageObject& other) {
  StageObject::copy(other);
  prop_id = static_cast<const StageProp&>(other).prop_id;
}

void StageProp::load_content() {
  if (const Item* it = prop_id.empty() ? nullptr : item(prop_id)) {
    StrView res = it->sprite_resource;
    u32 slash = res.len;
    while (slash > 0 && res[slash - 1] != '/') --slash;
    resource_id = String(res.sub(0, slash ? slash - 1 : 0));  // BrainPath.GetDirectoryName
    sprite_id = String(res.sub(slash));                         // BrainPath.GetFileName
    if (!it->sound_res.empty()) sound_ = services().resources->sample(it->sound_res, CACHE_TEMPORARY);
  } else if (!prop_id.empty()) {
    BRAIN_LOG_ERROR("StageProp with id [%s] not found in StageProps list.", prop_id.c_str());
  }
  StageObject::load_content();
}

void StageProp::initialize() {
  StageObject::initialize();
  properties_ = item(prop_id);
  if (!properties_) return;
  draw_in_foreground = properties_->foreground;
  elapsed_hide_time_ = 0;
  if (properties_->show_delay > 0) {
    hide();
    setup_show_timer();
  }
  if (properties_->randomize_first_frame && sprite()) current_frame = services().rand.next((i32)sprite()->frame_count());
}

void StageProp::on_last_frame() {
  if (properties_ && properties_->auto_hide_on_animation_end) {
    hide();
    if (properties_->redisplay) setup_show_timer();
  }
}

void StageProp::update(const BrainGameTime& t) {
  StageObject::update(t);
  if (!is_visible() && properties_ && properties_->redisplay) {
    elapsed_hide_time_ -= t.elapsed_game().total_ms();
    if (elapsed_hide_time_ < 0) show();
  }
}

// The original's Show() only played the sound: it never set the object visible again, so props with a
// show delay stay hidden (kept as it was).
void StageProp::show() {
  if (sound_) sound_->play();
}

void StageProp::setup_show_timer() {
  elapsed_hide_time_ = properties_->show_delay;
  if (properties_->randomize_show_delay) elapsed_hide_time_ = services().rand.next(properties_->show_delay);
}

void StageProp::init_from_record(const Record& r) {
  StageObject::init_from_record(r);
  prop_id = r.get_string("propId");
  Array<const Record*> recs;
  r.select("Props\\Prop", recs);
  if (recs.empty()) return;
  items_.clear();
  for (const Record* pr : recs) {
    Item it;
    it.id = pr->get_string("id");
    it.sprite_resource = String::format("%s/%s", pr->get_string("res").c_str(), pr->get_string("sprite").c_str());
    it.foreground = pr->get_bool("foreground", false);
    it.theme = parse_theme_type(pr->get_string("theme"), ThemeType::ThemeA);
    it.auto_hide_on_animation_end = pr->get_bool("autoHideOnAnimationEnd", false);
    it.redisplay = pr->get_bool("redisplay", false);
    it.display_delay_str = pr->get_string("displayDelay");
    it.sound_res = pr->get_string("soundRes");
    if (!it.display_delay_str.empty()) {
      const char* d = it.display_delay_str.c_str();
      if (const char* rnd = strstr(d, "rand:")) {
        it.show_delay = atoi(strchr(rnd, ':') + 1);
        it.randomize_show_delay = true;
      } else {
        it.show_delay = atoi(d);
      }
    }
    it.randomize_first_frame = pr->get_bool("randomizeFristFrame", false);
    items_.push(it);
  }
}

}  // namespace snails
