#pragma once
// Minimal XML reader for the legacy data files: elements and attributes only.
// Text nodes, comments, processing instructions, CDATA and DOCTYPE are skipped,
// matching XmlDataFileReader, which only looks at XmlElement nodes.

#include "core/array.h"
#include "core/str.h"

namespace brain {

struct XmlAttribute {
  String name;
  String value;  // entity-decoded
};

struct XmlElement {
  String name;
  Array<XmlAttribute> attributes;
  Array<XmlElement> children;
};

struct XmlResult {
  bool ok = false;
  String error;  // "line N: message"
};

// text must be UTF-8 (use text_to_utf8 for files with a BOM).
XmlResult xml_parse(StrView text, XmlElement& root);

}  // namespace brain
