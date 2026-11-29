#include "stage_objects/tutorial_sign.h"

#include <stdlib.h>

#include "game_services.h"
#include "resources/resource_manager.h"
#include "stages/gameplay_input.h"
#include "stages/stage.h"
#include "stages/stage_cursor.h"

namespace snails {

void TutorialSign::copy(const StageObject& other) {
  StageObject::copy(other);
  topics_string = static_cast<const TutorialSign&>(other).topics_string;
}

void TutorialSign::load_content() {
  StageObject::load_content();
  sign_sprite_ = services().resources->sprite(resource_id, "Sign", CACHE_TEMPORARY);
}

void TutorialSign::initialize() {
  StageObject::initialize();
  sign_position_ = transform_sprite_frame_bb(0).to_bounding_square().center();
  scale_effect_ = make_ref<ScaleEffect>(Vector2(1.1f, 1.1f), 0.5f, Vector2(0.93f, 0.93f), true);
  if (sign_sprite_ && !sign_sprite_->bounding_circles.empty()) select_area_ = sign_sprite_->bounding_circles[0].transform(sign_position_);
  tutorial_topics.clear();
  StrView s = topics_string;
  u32 start = 0;
  for (u32 i = 0; s.len && i <= s.len; ++i)
    if (i == s.len || s[i] == ',') {
      String part(s.sub(start, i - start).trim());
      tutorial_topics.push((i32)strtol(part.c_str(), nullptr, 10));
      start = i + 1;
    }
}

void TutorialSign::update(const BrainGameTime& t) {
  StageObject::update(t);
  scale_effect_->update(t);
  Stage& st = *Stage::current();
  GameplayInput* in = st.input();
  if (in && !st.cursor().is_interacting_with_object() && in->action_pressed() && cursor_inside()) st.cursor().set_interacting_object(this);
}

void TutorialSign::draw(bool shadow) {
  StageObject::draw(shadow);
  if (sign_sprite_)
    sign_sprite_->draw(Stage::current()->sprite_batch(), sign_position_, 0, 0, SPRITE_NONE, Color::white(), scale_effect_->scale.x);
}

bool TutorialSign::cursor_inside() const { return select_area_.contains(Stage::current()->cursor().position()); }

CursorType TutorialSign::query_cursor() { return CursorType::Select; }

void TutorialSign::cursor_action_selected() {
  if (!tutorial_topics.empty()) Stage::current()->show_tutorial_topics(tutorial_topics, true);
}

void TutorialSign::init_from_record(const Record& r) {
  StageObject::init_from_record(r);
  topics_string = r.get_string("tutorialTopics");
}

}  // namespace snails
