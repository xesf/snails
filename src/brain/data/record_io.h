#pragma once
// Record tree serialization: legacy XML (.xdf/.ss/.fnt/...), legacy binary (.bdf) and record JSON.

#include "data/json.h"
#include "data/record.h"
#include "data/xml.h"

namespace brain {

// XmlDataFileReader: element -> record, attribute -> Str field, child elements -> child records.
void record_from_xml(const XmlElement& el, Record& out);
bool record_load_xml_text(StrView utf8, Record& out, String* error = nullptr);

// Legacy BinaryDataFile ("BRAINEBINARYDATAFILE", block ids 0xA001..0xF003, .NET BinaryWriter encoding).
// The original "encryption" step is the identity function, so encrypted and plain files are the same.
bool record_load_bdf(const u8* data, u32 size, Record& out, String* error = nullptr);
void record_save_bdf(const Record& root, Array<u8>& out);

// Record JSON: the generic text form of a record, used for every legacy file without a dedicated schema.
//   { "$record": "<name>", "<field>": <value>, ..., "$children": [ <record>, ... ] }
// Field values by type:
//   Str -> string        Int/Long/Flags -> integer   Float/Double -> number   Bool -> true/false
//   Color -> "#RRGGBBAA" Vector2/Size -> [x, y]       TimeSpan -> key "<field>Ms": milliseconds
//   Null -> null
// Reading maps them back the same way, so the typed values survive a round trip.
// Fails if a field name would be misread (starts with "$", or a non-time number ends in "Ms").
bool record_to_json(const Record& r, JsonValue& out, String* error = nullptr);
bool record_from_json(const JsonValue& v, Record& out, String* error = nullptr);

// Single-field encoding with the rules above, for schemas that reshape records but keep values
// (stage.json, loc). field_to_json adds the field to obj (TimeSpan keys get the "Ms" suffix);
// field_from_json reads one JSON member back into a field appended to out.
bool field_to_json(const Field& f, JsonValue& obj, StrView owner, String* error = nullptr);
bool field_from_json(StrView key, const JsonValue& val, Record& out, String* error = nullptr);

constexpr const char* RECORD_JSON_NAME_KEY = "$record";
constexpr const char* RECORD_JSON_CHILDREN_KEY = "$children";
constexpr const char* RECORD_JSON_TIME_SUFFIX = "Ms";

}  // namespace brain
