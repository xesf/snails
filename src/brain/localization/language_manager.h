#pragma once
// Port of BrainEngine.Localization.LanguageManager / LanguageCode.

#include "game_services.h"
#include "core/hashmap.h"
#include "core/str.h"

namespace brain {

class ResourceManager;

namespace language_manager {

const char* code_name(LanguageCode c);  // "en", "pt", ...
// Strings load on first use from "localization/language_<code>" (static cache).
void language_changed();  // drops the loaded table (after the language changes)
// GetString: the text for an id, or the id itself when missing or empty. Texts can hold variants per
// input device ("INPUT_MOUSE#...#INPUT_TOUCH#...#"); the one for the current input settings is used.
String get_string(StrView id);
// GetMultiString: the text split at '|' (line breaks).
void get_multi_string(StrView id, Array<String>& lines);
bool contains(StrView id);
LanguageCode default_system_language(StrView two_letter_iso);  // GetDefaultSystemLanguage
String parse_id(StrView text);  // exposed for tests

}  // namespace language_manager
}  // namespace brain
