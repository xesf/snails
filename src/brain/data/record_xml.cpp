#include "data/record_io.h"

namespace brain {

void record_from_xml(const XmlElement& el, Record& out) {
  out = Record(el.name);
  out.fields.reserve(el.attributes.size());
  for (const XmlAttribute& a : el.attributes) out.add(a.name, FieldValue::str(a.value));
  out.children.reserve(el.children.size());
  for (const XmlElement& c : el.children) record_from_xml(c, out.children.push());
}

bool record_load_xml_text(StrView utf8, Record& out, String* error) {
  XmlElement root;
  XmlResult r = xml_parse(utf8, root);
  if (!r.ok) {
    if (error) *error = r.error;
    return false;
  }
  record_from_xml(root, out);
  return true;
}

}  // namespace brain
