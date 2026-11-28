#pragma once
// Dedicated source formats for game data (docs/PLAN.md 5.1). Each converts losslessly between the
// legacy record shape (which the ported game code reads) and a JSON layout made for editing.
//
// stage.json  ("format": "snails.stage/1")
//   {
//     "format": "snails.stage/1",
//     <Stage fields: id, key, snailsToSave, targetTimeMs, lightColor, ...>,
//     "medals":  { "gold": {criteria fields}, "silver": {...}, "bronze": {...} },
//     "layers":  [ {Layer fields}, ... ],
//     "tools":   [ {Tool fields}, ... ],
//     "objects": [ {Object fields}, ... ],
//     "board":   { "columns": 19, "rows": 12,
//                  "tiles": { "width": 60, "height": 60,
//                             "palette": [ "TILE_001", {"id": "TILE_002", "drawUnderWater": true}, ... ],
//                             "grid": [ [0, 1, 1, 0, ...], ... ] } }     row-major; 0 = empty, n = palette[n-1]
//   }
//   A palette entry is a plain id when the tile has no drawUnderWater field, so the three legacy states
//   (absent, False, True) survive.
//
// loc.json  ("format": "snails.loc/1")
//   { "format": "snails.loc/1", "strings": { "BTN_START": "Start", "BTN_MAIN_MENU": "Main\nMenu", ... } }
//   Line breaks are "\n" here and '|' in the legacy text.

#include "data/json.h"
#include "data/record.h"

namespace snails {

constexpr const char* STAGE_FORMAT = "snails.stage/1";
constexpr const char* LOC_FORMAT = "snails.loc/1";

bool stage_to_json(const brain::Record& stage, brain::JsonValue& out, brain::String* error = nullptr);
bool stage_from_json(const brain::JsonValue& v, brain::Record& out, brain::String* error = nullptr);

bool loc_to_json(const brain::Record& loc, brain::JsonValue& out, brain::String* error = nullptr);
bool loc_from_json(const brain::JsonValue& v, brain::Record& out, brain::String* error = nullptr);

}  // namespace snails
