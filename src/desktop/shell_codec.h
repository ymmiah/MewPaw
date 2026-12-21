// PAW-15 M1: settings blob codec and JS/JSON string helpers extracted
// from main.cc so ctest can cover escaping without linking CEF.
#pragma once
#include <cstdio>
#include <string>

namespace mewpaw {
namespace codec {

inline std::string EncodeBlob(const std::string& v) {
  std::string o;
  for (char c : v) {
    if (c == '%') o += "%25";
    else if (c == '\t') o += "%09";
    else if (c == '\n') o += "%0A";
    else if (c == '\r') o += "%0D";
    else o += c;
  }
  return o;
}

inline std::string DecodeBlob(const std::string& v) {
  std::string o;
  for (size_t i = 0; i < v.size(); i++) {
    if (v[i] == '%' && i + 2 < v.size()) {
      std::string h = v.substr(i + 1, 2);
      if (h == "25") { o += '%'; i += 2; continue; }
      if (h == "09") { o += '\t'; i += 2; continue; }
      if (h == "0A") { o += '\n'; i += 2; continue; }
      if (h == "0D") { o += '\r'; i += 2; continue; }
    }
    o += v[i];
  }
  return o;
}

inline std::string JsonEscape(const std::string& s) {
  std::string o;
  for (char c : s) {
    if (c == '"' || c == '\\') { o += '\\'; o += c; }
    else if (c == '\n') o += "\\n";
    else if (c == '\r') o += "\\r";
    else if (c == '\t') o += "\\t";
    else if ((unsigned char)c >= 0x20) o += c;
  }
  return o;
}

// Proper JS string literal (double-quoted, all breakouts escaped).
inline std::string JsString(const std::string& v) {
  std::string o = "\"";
  char buf[8];
  for (size_t i = 0; i < v.size(); i++) {
    unsigned char c = v[i];
    if (c == '"' || c == '\\') {
      o += '\\';
      o += (char)c;
    } else if (c == '\n') {
      o += "\\n";
    } else if (c == '\r') {
      o += "\\r";
    } else if (c == '\t') {
      o += "\\t";
    } else if (c == '<') {
      o += "\\u003c";
    } else if (c == 0xe2 && i + 2 < v.size() &&
               (unsigned char)v[i + 1] == 0x80 &&
               ((unsigned char)v[i + 2] == 0xa8 ||
                (unsigned char)v[i + 2] == 0xa9)) {
      o += ((unsigned char)v[i + 2] == 0xa8 ? "\\u2028" : "\\u2029");
      i += 2;
    } else if (c < 0x20) {
      snprintf(buf, sizeof buf, "\\u%04x", c);
      o += buf;
    } else {
      o += (char)c;
    }
  }
  return o + "\"";
}

}  // namespace codec
}  // namespace mewpaw
