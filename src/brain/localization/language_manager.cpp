#include "localization/language_manager.h"

#include "resources/resource_manager.h"

namespace brain {
namespace language_manager {

namespace {
StrMap<String>* g_strings = nullptr;

StrMap<String>& strings() {
  if (!g_strings) {
    g_strings = new StrMap<String>();
    ResourceManager* rm = services().resources;
    String path = String::format("localization/language_%s", code_name(services().current_language));
    const Record* root = rm ? rm->record(path, CACHE_STATIC) : nullptr;
    if (root)
      for (const Record& t : root->children) {
        if (t.name != StrView("text")) continue;
        String key = t.get_string("id");
        if (!g_strings->find(key)) g_strings->set(key, t.get_string("value"));  // Dictionary.Add: first wins
      }
  }
  return *g_strings;
}

i32 index_of(StrView s, StrView needle, u32 from = 0) {
  for (u32 i = from; i + needle.len <= s.len; ++i)
    if (s.sub(i, needle.len) == needle) return (i32)i;
  return -1;
}
}  // namespace

const char* code_name(LanguageCode c) {
  static const char* names[] = {"en", "pt", "fr", "it", "es", "de"};
  return names[(u32)c];
}

void language_changed() {
  delete g_strings;
  g_strings = nullptr;
}

String parse_id(StrView text) {
  if (text.empty()) return String(text);
  const EngineSettings& st = services().settings;
  const char* mode = "";  // null in the original: then it looks for "#" alone
  if (st.use_mouse) mode = "INPUT_MOUSE";
  if (st.use_touch) mode = "INPUT_TOUCH";
  if (st.use_gamepad) mode = "INPUT_GAMEPAD";
  String key = String::format("%s#", mode);
  i32 idx = index_of(text, key);
  if (idx < 0) return String(text);
  StrView rest = text.sub((u32)idx + key.size());
  i32 end = rest.find('#');
  return end < 0 ? String(rest) : String(rest.sub(0, (u32)end));
}

String get_string(StrView id) {
  if (id.empty()) return String(id);
  String* res = strings().find(id);
  if (!res) return String(id);
  String parsed = parse_id(*res);
  return parsed.empty() ? String(id) : parsed;
}

void get_multi_string(StrView id, Array<String>& lines) {
  lines.clear();
  String s = get_string(id);
  u32 start = 0;
  for (u32 i = 0; i <= s.size(); ++i)
    if (i == s.size() || s[i] == '|') {
      lines.push(String(s.c_str() + start, i - start));
      start = i + 1;
    }
}

bool contains(StrView id) { return strings().find(id) != nullptr; }

LanguageCode default_system_language(StrView iso) {
  if (iso.equals_nocase("pt")) return LanguageCode::pt;
  if (iso.equals_nocase("es")) return LanguageCode::es;
  if (iso.equals_nocase("it")) return LanguageCode::it;
  if (iso.equals_nocase("fr")) return LanguageCode::fr;
  if (iso.equals_nocase("de")) return LanguageCode::de;
  return LanguageCode::en;
}

}  // namespace language_manager
}  // namespace brain
