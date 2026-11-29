#include "tutorials/tutorial.h"

#include <stdlib.h>
#include <string.h>

#include "consts.h"
#include "core/log.h"
#include "game_services.h"
#include "localization/language_manager.h"
#include "resources/resource_manager.h"
#include "settings.h"

namespace snails {

static ResourceManager& rm() { return *services().resources; }

// --- items -------------------------------------------------------------------------------------------

TutorialText::TutorialText(StrView text, Color color) : text_(text), color_(color) { display_time = (f32)text.len * 40; }

void TutorialText::load_content() { font_ = parent_topic->font; }

void TutorialText::draw(SpriteBatch& sb, Vector2 top_left, Color color) const {
  if (!font_) return;
  if (color != Color::white()) {
    Vector4 a = color.to_vector4(), b = color_.to_vector4();
    color = Color::from_vector4(Vector4(a.x * b.x, a.y * b.y, a.z * b.z, a.w * b.w));
  } else {
    color = color_;
  }
  font_->draw(sb, text_, top_left + position, parent_topic->scale_, color);
}

f32 TutorialText::width() const { return font_ ? font_->measure(text_, parent_topic->scale_) : 0; }

void TutorialImage::load_content() {
  sprite_ = rm().sprite(resource_, CACHE_TEMPORARY);
  display_time = 1000;
}

void TutorialImage::draw(SpriteBatch& sb, Vector2 top_left, Color color) const {
  if (sprite_) sprite_->draw_scaled(sb, top_left + position, 0, 0, parent_topic->scale_.x, parent_topic->scale_.y, color);
}

// --- parser (TutorialTopicParser) --------------------------------------------------------------------

namespace {

Color current_color = colors::TutorialTextColor;  // static in the original: it carries over between lines

StrView trim_start(StrView t) {
  while (t.len && (t[0] == ' ' || t[0] == '\t')) t = t.sub(1);
  return t;
}

StrView parse_token(StrView token, StrView t) {  // ParseToken
  t = trim_start(t);
  if (t.len < token.len || StrView(t.ptr, token.len) != token) {
    BRAIN_LOG_ERROR("Error parsing tutorial text. Token [%.*s] not found.", (int)token.len, token.ptr);
    return StrView();
  }
  return t.sub(token.len);
}

StrView get_token(StrView t, String& token) {  // GetToken
  token = String();
  t = trim_start(t);
  for (u32 i = 0; i < t.len; ++i)
    if (t[i] == '=' || t[i] == ',' || t[i] == ']') {
      token = String(t.sub(0, i));
      return t.sub(i);
    }
  return StrView();
}

void parse_code_line(StrView t, TutorialLine& line);

void parse_tag(StrView t, TutorialLine& line) {
  t = parse_token("[", t);
  String token;
  t = get_token(t, token);
  if (token == StrView("img")) {
    t = parse_token("=", t);
    String res;
    t = get_token(t, res);
    line.items.push(new TutorialImage(res));
    t = parse_token("]", t);
  } else if (token == StrView("color")) {
    t = parse_token("=", t);
    String r, g, b;
    t = get_token(t, r);
    if (r != StrView("DEFAULT")) {
      t = parse_token(",", t);
      t = get_token(t, g);
      t = parse_token(",", t);
      t = get_token(t, b);
      current_color = Color{(u8)atoi(r.c_str()), (u8)atoi(g.c_str()), (u8)atoi(b.c_str()), 255};
    } else {
      current_color = colors::TutorialTextColor;
    }
    t = parse_token("]", t);
  }
  if (token == StrView("enph")) {  // not an else-if in the original: harmless after img or color
    current_color = colors::TutorialEnphasizeTextColor;
    t = parse_token("]", t);
  } else if (token == StrView("unenph")) {
    current_color = colors::TutorialTextColor;
    t = parse_token("]", t);
  }
  parse_code_line(t, line);
}

void parse_code_line(StrView t, TutorialLine& line) {
  for (u32 i = 0; i < t.len; ++i)
    if (t[i] == '[') {
      if (i > 0) line.items.push(new TutorialText(t.sub(0, i), current_color));
      parse_tag(t.sub(i), line);
      return;
    }
  if (t.len) line.items.push(new TutorialText(t, current_color));
}

}  // namespace

void TutorialLine::clear_items() {
  for (TutorialItem* i : items) delete i;
  items.clear();
}

void TutorialLine::parse_st_code() {
  clear_items();
  parse_code_line(st_code, *this);
}

// --- TutorialTopic -----------------------------------------------------------------------------------

TutorialTopic::~TutorialTopic() {
  for (LanguageLines& l : st_code_lines_)
    for (TutorialLine* line : l.lines) delete line;
}

Array<TutorialLine*>* TutorialTopic::lines_ptr() {
  for (LanguageLines& l : st_code_lines_)
    if (l.language == services().current_language) return &l.lines;
  return st_code_lines_.empty() ? nullptr : &st_code_lines_[0].lines;  // the original threw for a missing language
}

void TutorialTopic::load_content() {
  lines_.clear();
  if (Array<TutorialLine*>* ls = lines_ptr())
    for (TutorialLine* line : *ls) {
      line->parse_st_code();
      lines_.push(line);
    }
  display_time_ = MINIMUM_DISPLAY_TIME;
  font = rm().text_font(font_name_, CACHE_STATIC);
  set_sprite(rm().sprite(ballon_sprite_, resource_manager_ids::TUTORIAL_RESOURCES));
  for (TutorialLine* line : lines_)
    for (TutorialItem* item : line->items) {
      item->parent_topic = this;
      item->load_content();
    }
  continue_string_ = language_manager::get_string("MSG_CLOSE_TUTORIAL");
  picture_sprite_ = picture_resource_.empty() ? nullptr : rm().sprite(picture_resource_, resource_manager_ids::TUTORIAL_RESOURCES);
}

void TutorialTopic::update_positions() {
  const Sprite* s = sprite();
  if (!s) return;
  const BoundingSquare& bb = s->bounding_box();
  topic_rect_ = Rectangle((i32)(position().x + bb.left()), (i32)(position().y + bb.top()), (i32)bb.width(), (i32)bb.height());
  f32 topic_height = compute_topic_height();
  f32 text_height = s->bounding_boxes.size() > (u32)TEXT_PLACEMENT_BB_IDX ? s->bounding_boxes[TEXT_PLACEMENT_BB_IDX].height() : bb.height();
  Vector2 p(0, text_height / 2 - topic_height / 2);
  for (TutorialLine* line : lines_) {
    for (TutorialItem* item : line->items) {
      item->load_content();
      item->position = Vector2((f32)(i32)p.x, (f32)(i32)p.y);
      p.x += item->width();
      display_time_ += item->display_time;
    }
    f32 offset = topic_rect_.width / 2.0f - p.x / 2;
    for (TutorialItem* item : line->items) item->position.x += offset;
    p = Vector2(0, p.y + LINE_SPACING);
  }
}

void TutorialTopic::draw_topic_ballon(SpriteBatch& sb, Color color) const {
  if (sprite()) sprite()->draw_scaled(sb, position(), 0, rotation(), scale_.x, scale_.y, color);
}

void TutorialTopic::draw_topic(SpriteBatch& sb, Color color) const {
  draw_topic_ballon(sb, color);
  if (!sprite()) return;
  Vector2 p((f32)(i32)position().x, (f32)(i32)position().y);
  for (TutorialLine* line : lines_)
    for (TutorialItem* item : line->items) item->draw(sb, p + sprite()->bounding_box().upper_left, color);
  if (picture_sprite_) picture_sprite_->draw_scaled(sb, position() + Vector2(0, 20), 0, 0, scale_.x, scale_.y, color);
}

void TutorialTopic::init_from_record(const Record& r) {
  id_ = r.get_int("id");
  show_delay_ = r.get_double("showDelay");
  stage_id = r.get_string("stageId");
  ballon_sprite_ = r.get_string("ballonSprite", "spriteset/Tutorial/BalloonMedium");
  font_name_ = r.get_string("font", font_resources::TUTORIAL);
  always_unlocked_in_help = r.get_bool("alwaysUnlockedInHelp", false);
  platforms = r.get_string("platforms");
  picture_resource_ = r.get_string("picture");
  Array<const Record*> langs;
  r.select("language", langs);
  for (const Record* lr : langs) {
    String code = lr->get_string("id");
    LanguageLines ll{LanguageCode::en, {}};
    for (i32 c = 0; c < 6; ++c)
      if (code == StrView(language_manager::code_name((LanguageCode)c))) ll.language = (LanguageCode)c;
    Array<const Record*> line_recs;
    lr->select("line", line_recs);
    for (const Record* lrec : line_recs) {
      TutorialLine* line = new TutorialLine();
      line->st_code = lrec->get_string("stCode");
      line->position = lrec->get_vector2("position");
      ll.lines.push(line);
    }
    st_code_lines_.push(move(ll));
  }
}

// --- Tutorial ----------------------------------------------------------------------------------------

Tutorial* Tutorial::instance_ = nullptr;

Tutorial::~Tutorial() {
  for (TutorialTopic* t : topics_) delete t;
}

Tutorial* Tutorial::instance() {
  if (instance_) return instance_;
  const Record* r = services().resources ? services().resources->record("tutorials/tutorial", CACHE_STATIC) : nullptr;
  if (!r) {
    BRAIN_LOG_ERROR("tutorials/tutorial not found");
    return nullptr;
  }
  instance_ = new Tutorial();
  const BrainSettings* st = services().brain_settings;
  instance_->init_from_record(*r, st ? st->platform.view() : StrView());
  return instance_;
}

void Tutorial::destroy() {
  delete instance_;
  instance_ = nullptr;
}

static bool platform_listed(StrView list, StrView platform) {  // "Windows, Linux, MacOSX" (a flags enum)
  if (!list.len || list == StrView("All") || !platform.len) return true;
  u32 start = 0;
  for (u32 i = 0; i <= list.len; ++i)
    if (i == list.len || list[i] == ',') {
      if (list.sub(start, i - start).trim() == platform) return true;
      start = i + 1;
    }
  return false;
}

void Tutorial::init_from_record(const Record& r, StrView platform) {
  Array<const Record*> recs;
  r.select("TutorialTopic", recs);
  for (const Record* tr : recs) {
    TutorialTopic* t = new TutorialTopic();
    t->init_from_record(*tr);
    if (!platform_listed(t->platforms, platform)) {
      delete t;
      continue;
    }
    topics_.push(t);
  }
}

TutorialTopic* Tutorial::topic(i32 id) const {
  for (TutorialTopic* t : topics_)
    if (t->topic_id() == id) return t;
  BRAIN_LOG_ERROR("Topic with id [%d] not found.", id);
  return nullptr;
}

void Tutorial::topics(const Array<i32>& ids, Array<TutorialTopic*>& out) const {
  for (i32 id : ids)
    if (TutorialTopic* t = topic(id)) out.push(t);
}

}  // namespace snails
