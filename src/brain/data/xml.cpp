#include "data/xml.h"

#include <stdlib.h>

namespace brain {

namespace {

struct Parser {
  StrView s;
  u32 pos = 0;
  String error;

  bool eof() const { return pos >= s.len; }
  char peek(u32 off = 0) const { return pos + off < s.len ? s[pos + off] : 0; }
  bool at(StrView lit) const { return s.sub(pos).starts_with(lit); }

  u32 line() const {
    u32 n = 1;
    for (u32 i = 0; i < pos && i < s.len; ++i)
      if (s[i] == '\n') ++n;
    return n;
  }
  bool fail(const char* msg) {
    if (error.empty()) error = String::format("line %u: %s", line(), msg);
    return false;
  }

  void skip_ws() {
    while (!eof() && (peek() == ' ' || peek() == '\t' || peek() == '\r' || peek() == '\n')) ++pos;
  }
  bool skip_until(StrView end) {
    while (!eof() && !at(end)) ++pos;
    if (eof()) return false;
    pos += end.len;
    return true;
  }

  // Skips comments, PIs, DOCTYPE and text until the next element tag ('<' + name char) or "</".
  bool skip_misc() {
    for (;;) {
      while (!eof() && peek() != '<') ++pos;
      if (eof()) return true;
      if (at("<!--")) { if (!skip_until("-->")) return fail("unterminated comment"); continue; }
      if (at("<?")) { if (!skip_until("?>")) return fail("unterminated processing instruction"); continue; }
      if (at("<![CDATA[")) { if (!skip_until("]]>")) return fail("unterminated CDATA"); continue; }
      if (at("<!")) { if (!skip_until(">")) return fail("unterminated declaration"); continue; }
      return true;
    }
  }

  static bool name_char(char c) {
    return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == '_' ||
           c == '-' || c == '.' || c == ':' || (u8)c >= 0x80;
  }
  bool read_name(String& out) {
    u32 start = pos;
    while (!eof() && name_char(peek())) ++pos;
    if (pos == start) return fail("expected a name");
    out = s.sub(start, pos - start);
    return true;
  }

  bool decode_entity(String& out) {
    // pos is at '&'
    i32 semi = s.find(';', pos);
    if (semi < 0 || (u32)semi - pos > 12) return fail("bad entity");
    StrView ent = s.sub(pos + 1, (u32)semi - pos - 1);
    pos = (u32)semi + 1;
    if (ent == "amp") out.push('&');
    else if (ent == "lt") out.push('<');
    else if (ent == "gt") out.push('>');
    else if (ent == "quot") out.push('"');
    else if (ent == "apos") out.push('\'');
    else if (ent.len > 1 && ent[0] == '#') {
      String num(ent.sub(ent[1] == 'x' || ent[1] == 'X' ? 2 : 1));
      u32 cp = (u32)strtoul(num.c_str(), nullptr, ent[1] == 'x' || ent[1] == 'X' ? 16 : 10);
      char tmp[4];
      out.append(tmp, utf8_encode(cp, tmp));
    } else {
      return fail("unknown entity");
    }
    return true;
  }

  bool read_attr_value(String& out) {
    char q = peek();
    if (q != '"' && q != '\'') return fail("expected quoted attribute value");
    ++pos;
    while (!eof() && peek() != q) {
      if (peek() == '&') {
        if (!decode_entity(out)) return false;
      } else if (peek() == '<') {
        return fail("'<' in attribute value");
      } else {
        // XML attribute-value normalization: tab, CR, LF become spaces.
        char c = peek();
        if (c == '\r' && peek(1) == '\n') { ++pos; continue; }
        out.push((c == '\t' || c == '\n' || c == '\r') ? ' ' : c);
        ++pos;
      }
    }
    if (eof()) return fail("unterminated attribute value");
    ++pos;
    return true;
  }

  bool parse_element(XmlElement& el, int depth) {
    if (depth > 256) return fail("nesting too deep");
    if (peek() != '<') return fail("expected '<'");
    ++pos;
    if (!read_name(el.name)) return false;
    for (;;) {
      skip_ws();
      if (at("/>")) { pos += 2; return true; }
      if (peek() == '>') { ++pos; break; }
      XmlAttribute& a = el.attributes.push();
      if (!read_name(a.name)) return false;
      skip_ws();
      if (peek() != '=') return fail("expected '=' after attribute name");
      ++pos;
      skip_ws();
      if (!read_attr_value(a.value)) return false;
    }
    for (;;) {
      if (!skip_misc()) return false;
      if (eof()) return fail("missing closing tag");
      if (at("</")) {
        pos += 2;
        String close;
        if (!read_name(close)) return false;
        if (close != el.name.view()) return fail("mismatched closing tag");
        skip_ws();
        if (peek() != '>') return fail("expected '>'");
        ++pos;
        return true;
      }
      if (!parse_element(el.children.push(), depth + 1)) return false;
    }
  }
};

}  // namespace

XmlResult xml_parse(StrView text, XmlElement& root) {
  Parser p;
  p.s = text;
  XmlResult r;
  root = XmlElement();
  if (p.skip_misc() && !p.eof() && p.parse_element(root, 0)) {
    if (p.skip_misc() && p.eof()) r.ok = true;
    else p.fail("content after the root element");
  } else if (p.error.empty()) {
    p.fail("no root element");
  }
  r.error = move(p.error);
  return r;
}

}  // namespace brain
