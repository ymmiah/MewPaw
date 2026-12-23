// MewPaw extensions: own extension host.
//
// Research (2026-12-18): the pinned engine (CEF 158, Alloy style)
// ships no extension API headers at all - CefRequestContext::
// LoadExtension / CefExtensionHandler were Alloy-only and are gone;
// Chrome-runtime style would replace our branded shell and still
// does not expose a store/install UI we control. Full Chromium
// fork = permanent rebase train (rejected before). Chosen: own
// host for the honest subset - unpacked MV3/MV2, .crx/.zip install
// with plain-English permission prompt, content scripts (js+css),
// toolbar popup, options page, per-extension isolated storage
// (native-side, never in page storage), per-site toggle, private
// off by default, update check. NOT supported and labelled in UI:
// background service workers/persistent pages (declared, not run),
// webRequest/declarativeNetRequest blocking, native messaging,
// most chrome.* APIs beyond storage/runtime basics. Content
// scripts run in the page world (no isolated world in this
// engine style), but get chrome/browser as lexical bindings
// only: nothing is published on window, and storage writes are
// accepted only under a native grant bound to the extension,
// browser and approved host pattern. They still share the DOM
// and page prototypes, so a page that altered built-ins before
// injection could observe values a content script itself uses -
// stated plainly, same honesty as fingerprint injection. The
// install prompt lists every host pattern an extension can run
// on, and only approved patterns inject. Extensions get no
// vault access and never run in the agent sandbox tab.
#pragma once
#include <algorithm>
#include <cctype>
#include <cstdint>
#include <map>
#include <set>
#include <string>
#include <vector>

namespace mewpaw {

// ---- tiny JSON parser (manifests only, size-capped by caller) ----
struct ExtJson {
  enum Type { Null, Bool, Num, StrT, Arr, Obj } type = Null;
  bool b = false;
  double num = 0;
  std::string s;
  std::vector<ExtJson> arr;
  std::map<std::string, ExtJson> obj;
  const ExtJson* Get(const std::string& k) const {
    if (type != Obj) return nullptr;
    auto it = obj.find(k);
    return it == obj.end() ? nullptr : &it->second;
  }
  std::string Str(const std::string& k,
                  const std::string& dflt = "") const {
    const ExtJson* v = Get(k);
    return v && v->type == StrT ? v->s : dflt;
  }
  std::vector<std::string> StrList(const std::string& k) const {
    std::vector<std::string> out;
    const ExtJson* v = Get(k);
    if (v && v->type == Arr)
      for (auto& e : v->arr)
        if (e.type == StrT) out.push_back(e.s);
    return out;
  }
};
struct ExtJsonParser {
  const char* p; const char* end; bool ok = true; int depth = 0;
  void Ws() { while (p < end && (*p==' '||*p=='\t'||*p=='\n'||*p=='\r')) p++; }
  bool Eat(char c) { Ws(); if (p < end && *p == c) { p++; return true; } return false; }
  std::string ParseStr() {
    std::string o;
    if (p >= end || *p != '"') { ok = false; return o; }
    p++;
    while (p < end && *p != '"') {
      unsigned char c = (unsigned char)*p++;
      if (c == '\\' && p < end) {
        char e = *p++;
        if (e == 'n') o += '\n'; else if (e == 't') o += '\t';
        else if (e == 'r') o += '\r'; else if (e == 'b') o += '\b';
        else if (e == 'f') o += '\f';
        else if (e == 'u' && end - p >= 4) {
          unsigned cp = 0;
          for (int i = 0; i < 4; i++) {
            char h = *p++; cp <<= 4;
            cp += h >= '0' && h <= '9' ? h - '0'
                : h >= 'a' && h <= 'f' ? h - 'a' + 10
                : h >= 'A' && h <= 'F' ? h - 'A' + 10 : 0;
          }
          if (cp >= 0xD800 && cp <= 0xDBFF && end - p >= 6 &&
              p[0] == '\\' && p[1] == 'u') {
            p += 2; unsigned lo = 0;
            for (int i = 0; i < 4; i++) {
              char h = *p++; lo <<= 4;
              lo += h >= '0' && h <= '9' ? h - '0'
                  : h >= 'a' && h <= 'f' ? h - 'a' + 10
                  : h >= 'A' && h <= 'F' ? h - 'A' + 10 : 0;
            }
            if (lo >= 0xDC00 && lo <= 0xDFFF)
              cp = 0x10000 + ((cp - 0xD800) << 10) + (lo - 0xDC00);
          }
          if (cp < 0x80) o += (char)cp;
          else if (cp < 0x800) {
            o += (char)(0xC0 | (cp >> 6));
            o += (char)(0x80 | (cp & 63));
          } else if (cp < 0x10000) {
            o += (char)(0xE0 | (cp >> 12));
            o += (char)(0x80 | ((cp >> 6) & 63));
            o += (char)(0x80 | (cp & 63));
          } else {
            o += (char)(0xF0 | (cp >> 18));
            o += (char)(0x80 | ((cp >> 12) & 63));
            o += (char)(0x80 | ((cp >> 6) & 63));
            o += (char)(0x80 | (cp & 63));
          }
        } else o += e;
      } else o += (char)c;
      if (o.size() > 65536) { ok = false; return o; }
    }
    if (p < end) p++; else ok = false;
    return o;
  }
  ExtJson ParseVal() {
    ExtJson v;
    if (++depth > 40) { ok = false; depth--; return v; }
    Ws();
    if (p >= end) { ok = false; depth--; return v; }
    if (*p == '{') {
      p++; v.type = ExtJson::Obj;
      if (!Eat('}')) {
        while (true) {
          Ws(); std::string k = ParseStr();
          if (!Eat(':')) { ok = false; break; }
          v.obj[k] = ParseVal();
          if (Eat('}')) break;
          if (!Eat(',')) { ok = false; break; }
        }
      }
    } else if (*p == '[') {
      p++; v.type = ExtJson::Arr;
      if (!Eat(']')) {
        while (true) {
          v.arr.push_back(ParseVal());
          if (v.arr.size() > 2000) { ok = false; break; }
          if (Eat(']')) break;
          if (!Eat(',')) { ok = false; break; }
        }
      }
    } else if (*p == '"') { v.type = ExtJson::StrT; v.s = ParseStr(); }
    else if (end - p >= 4 && std::string(p, p + 4) == "true") {
      p += 4; v.type = ExtJson::Bool; v.b = true;
    } else if (end - p >= 5 && std::string(p, p + 5) == "false") {
      p += 5; v.type = ExtJson::Bool;
    } else if (end - p >= 4 && std::string(p, p + 4) == "null") {
      p += 4;
    } else {
      char* e2 = nullptr;
      v.num = strtod(p, &e2);
      if (e2 == p) ok = false;
      else { p = e2; v.type = ExtJson::Num; }
    }
    depth--;
    return v;
  }
};
inline bool ExtParseJson(const std::string& text, ExtJson* out) {
  if (text.empty() || text.size() > 1024 * 1024) return false;
  ExtJsonParser ps{text.data(), text.data() + text.size()};
  *out = ps.ParseVal();
  ps.Ws();
  return ps.ok && ps.p == ps.end;
}
inline std::string ExtJsonEscape(const std::string& s) {
  std::string o;
  for (unsigned char c : s) {
    if (c == '"') o += "\\\"";
    else if (c == '\\') o += "\\\\";
    else if (c == '\n') o += "\\n";
    else if (c == '\r') o += "\\r";
    else if (c == '\t') o += "\\t";
    else if (c < 32) { char buf[8]; snprintf(buf, 8, "\\u%04x", c); o += buf; }
    else o += (char)c;
  }
  return o;
}

// ---- manifest ----
struct ExtContentScript {
  std::vector<std::string> matches, js, css;
  std::string run_at = "document_idle";
  bool all_frames = false;
};
struct ExtManifest {
  int manifest_version = 0;
  std::string name, version, description, popup, popup_title;
  std::string options_page, update_url, background;
  std::vector<std::string> permissions, host_permissions;
  std::vector<ExtContentScript> content_scripts;
  bool ok = false;
  std::string error;
};
// Relative resource path inside an extension: never absolute,
// never escaping, no scheme.
inline bool ExtSafeRelPath(const std::string& p) {
  if (p.empty() || p.size() > 300 || p[0] == '/' || p[0] == '\\')
    return false;
  if (p.find("://") != std::string::npos) return false;
  if (p.size() > 1 && p[1] == ':') return false;
  size_t i = 0;
  while (i <= p.size()) {
    size_t j = p.find_first_of("/\\", i);
    std::string part = p.substr(i, j == std::string::npos
                                       ? std::string::npos : j - i);
    if (part == "..") return false;
    if (j == std::string::npos) break;
    i = j + 1;
  }
  return true;
}
inline ExtManifest ExtParseManifest(const std::string& text) {
  ExtManifest m;
  ExtJson root;
  if (!ExtParseJson(text, &root) || root.type != ExtJson::Obj) {
    m.error = "manifest.json is not valid JSON.";
    return m;
  }
  const ExtJson* mv = root.Get("manifest_version");
  m.manifest_version = mv && mv->type == ExtJson::Num ? (int)mv->num : 0;
  if (m.manifest_version != 2 && m.manifest_version != 3) {
    m.error = "Only Manifest V2/V3 extensions are supported.";
    return m;
  }
  m.name = root.Str("name");
  m.version = root.Str("version");
  m.description = root.Str("description");
  if (m.name.empty() || m.name.size() > 120 || m.version.empty()) {
    m.error = "manifest.json needs a name and version.";
    return m;
  }
  // __MSG_ names need locale files; show the key honestly.
  m.permissions = root.StrList("permissions");
  m.host_permissions = root.StrList("host_permissions");
  // MV2 puts host patterns inside permissions.
  for (auto& p : m.permissions)
    if (p.find("://") != std::string::npos || p == "<all_urls>")
      m.host_permissions.push_back(p);
  const ExtJson* action = root.Get("action");
  if (!action) action = root.Get("browser_action");
  if (!action) action = root.Get("page_action");
  if (action) {
    m.popup = action->Str("default_popup");
    m.popup_title = action->Str("default_title", m.name);
  }
  m.options_page = root.Str("options_page");
  if (m.options_page.empty()) {
    const ExtJson* ou = root.Get("options_ui");
    if (ou) m.options_page = ou->Str("page");
  }
  m.update_url = root.Str("update_url");
  const ExtJson* bg = root.Get("background");
  if (bg) {
    m.background = bg->Str("service_worker");
    auto scripts = bg->StrList("scripts");
    if (m.background.empty() && !scripts.empty())
      m.background = scripts[0];
    if (m.background.empty()) m.background = bg->Str("page");
  }
  const ExtJson* cs = root.Get("content_scripts");
  if (cs && cs->type == ExtJson::Arr) {
    for (auto& e : cs->arr) {
      if (e.type != ExtJson::Obj) continue;
      ExtContentScript c;
      c.matches = e.StrList("matches");
      c.js = e.StrList("js");
      c.css = e.StrList("css");
      c.run_at = e.Str("run_at", "document_idle");
      const ExtJson* af = e.Get("all_frames");
      c.all_frames = af && af->type == ExtJson::Bool && af->b;
      if (!c.matches.empty() && (!c.js.empty() || !c.css.empty()))
        m.content_scripts.push_back(c);
      if (m.content_scripts.size() > 50) break;
    }
  }
  for (auto* f : {&m.popup, &m.options_page, &m.background})
    if (!f->empty() && !ExtSafeRelPath(*f)) f->clear();
  m.ok = true;
  return m;
}

// Plain-English permission lines for the install prompt.
inline std::string ExtPermissionPlain(const std::string& p) {
  static const std::map<std::string, std::string> k = {
    {"storage", "Store its own data on this device"},
    {"tabs", "See the address and title of your tabs"},
    {"activeTab", "Access the current tab when you click it"},
    {"scripting", "Run scripts on pages you visit"},
    {"cookies", "Read and change cookies (can sign you in/out)"},
    {"history", "Read and change your browsing history"},
    {"bookmarks", "Read and change your bookmarks"},
    {"downloads", "Download files and see your downloads"},
    {"notifications", "Show notifications"},
    {"alarms", "Run on a schedule in the background"},
    {"contextMenus", "Add items to the right-click menu"},
    {"webRequest", "Observe network requests pages make"},
    {"webRequestBlocking", "Block or change network requests"},
    {"declarativeNetRequest", "Block network requests by rules"},
    {"proxy", "Change proxy settings (can reroute all traffic)"},
    {"privacy", "Change privacy-related browser settings"},
    {"management", "See and manage other extensions"},
    {"nativeMessaging", "Talk to programs installed on this computer"},
    {"clipboardRead", "Read your clipboard"},
    {"clipboardWrite", "Write to your clipboard"},
    {"geolocation", "See your location"},
    {"identity", "Sign-in identity information"},
    {"offscreen", "Run hidden background documents"},
    {"sidePanel", "Show a side panel"},
    {"commands", "Keyboard shortcuts"},
    {"unlimitedStorage", "Store unlimited data on this device"},
    {"browsingData", "Clear browsing data"},
    {"topSites", "See your most-visited sites"},
    {"sessions", "See recently closed tabs"},
    {"tts", "Text-to-speech"},
    {"idle", "Know when you are idle"},
    {"power", "Keep the device awake"},
  };
  auto it = k.find(p);
  if (it != k.end()) return it->second;
  if (p == "<all_urls>") return "Read and change data on ALL websites";
  if (p.find("://") != std::string::npos)
    return "Read and change data on " + p;
  return "Permission: " + p + " (not recognised - treat with care)";
}
inline bool ExtPermissionDangerous(const std::string& p) {
  static const std::set<std::string> k = {
      "cookies", "history", "proxy", "nativeMessaging", "management",
      "webRequestBlocking", "privacy", "clipboardRead", "tabs",
      "<all_urls>", "browsingData", "bookmarks"};
  return k.count(p) || p.find("*://*") == 0 ||
         p.find("://") != std::string::npos;
}
// Every host pattern the extension can run on: declared host
// permissions plus every content-script match. This is the set
// the install prompt must disclose and the grant must record.
inline std::vector<std::string> ExtHostPatterns(const ExtManifest& m) {
  std::vector<std::string> out;
  auto add = [&](const std::string& p) {
    if (std::find(out.begin(), out.end(), p) == out.end())
      out.push_back(p);
  };
  for (auto& p : m.host_permissions) add(p);
  for (auto& cs : m.content_scripts)
    for (auto& p : cs.matches) add(p);
  return out;
}
// Full prompt list: API permissions + all host patterns, deduped
// (MV2 host patterns appear in both permissions/host_permissions).
inline std::vector<std::string> ExtDisclosedPermissions(
    const ExtManifest& m) {
  std::vector<std::string> out;
  auto add = [&](const std::string& p) {
    if (std::find(out.begin(), out.end(), p) == out.end())
      out.push_back(p);
  };
  for (auto& p : m.permissions) add(p);
  for (auto& p : ExtHostPatterns(m)) add(p);
  return out;
}

// ---- match patterns: scheme://host/path, <all_urls> ----
inline bool ExtGlobMatch(const std::string& pat, const std::string& s) {
  size_t p = 0, i = 0, star = std::string::npos, mark = 0;
  while (i < s.size()) {
    if (p < pat.size() && pat[p] == '*') { star = p++; mark = i; }
    else if (p < pat.size() && pat[p] == s[i]) { p++; i++; }
    else if (star != std::string::npos) { p = star + 1; i = ++mark; }
    else return false;
  }
  while (p < pat.size() && pat[p] == '*') p++;
  return p == pat.size();
}
inline std::string ExtLow(std::string s) {
  for (auto& c : s) c = (char)std::tolower((unsigned char)c);
  return s;
}
inline bool ExtMatchPattern(const std::string& pattern,
                            const std::string& url) {
  if (pattern == "<all_urls>")
    return url.rfind("http://", 0) == 0 || url.rfind("https://", 0) == 0;
  size_t sp = pattern.find("://");
  if (sp == std::string::npos) return false;
  std::string scheme = ExtLow(pattern.substr(0, sp));
  size_t up = url.find("://");
  if (up == std::string::npos) return false;
  std::string uscheme = ExtLow(url.substr(0, up));
  if (scheme == "*") {
    if (uscheme != "http" && uscheme != "https") return false;
  } else if (scheme != uscheme) return false;
  std::string prest = pattern.substr(sp + 3);
  size_t pslash = prest.find('/');
  std::string phost = ExtLow(prest.substr(0, pslash));
  while (phost.size() > 1 && phost.back() == '.') phost.pop_back();
  std::string ppath = pslash == std::string::npos ? "/*"
                                                  : prest.substr(pslash);
  std::string urest = url.substr(up + 3);
  size_t uslash = urest.find('/');
  // Authority ends at first / ? #; userinfo (up to last '@') is
  // stripped BEFORE port, or "trusted:pass@attacker" spoofs host.
  size_t uauth_end = urest.find_first_of("/?#");
  std::string uhost = ExtLow(urest.substr(0, uauth_end));
  size_t at = uhost.rfind('@');
  if (at != std::string::npos) uhost = uhost.substr(at + 1);
  if (!uhost.empty() && uhost[0] == '[') {  // IPv6 literal
    size_t rb = uhost.find(']');
    uhost = rb == std::string::npos ? uhost : uhost.substr(1, rb - 1);
  } else {
    size_t colon = uhost.find(':');
    if (colon != std::string::npos) uhost = uhost.substr(0, colon);
  }
  while (!uhost.empty() && uhost.back() == '.') uhost.pop_back();
  std::string upath = uslash == std::string::npos ? "/"
                                                  : urest.substr(uslash);
  size_t q = upath.find_first_of("?#");
  if (q != std::string::npos) upath = upath.substr(0, q);
  bool host_ok;
  if (phost == "*") host_ok = true;
  else if (phost.rfind("*.", 0) == 0) {
    std::string dom = phost.substr(2);
    host_ok = uhost == dom ||
        (uhost.size() > dom.size() &&
         uhost.compare(uhost.size() - dom.size(), dom.size(), dom) == 0 &&
         uhost[uhost.size() - dom.size() - 1] == '.');
  } else host_ok = phost == uhost;
  return host_ok && ExtGlobMatch(ppath, upath);
}

// ---- zip / crx reading (stored + deflate, own inflate) ----
struct ExtInflate {
  const uint8_t* d; size_t n, pos = 0; uint32_t bitbuf = 0; int bitcnt = 0;
  bool ok = true;
  int Bits(int need) {
    while (bitcnt < need) {
      if (pos >= n) { ok = false; return 0; }
      bitbuf |= (uint32_t)d[pos++] << bitcnt;
      bitcnt += 8;
    }
    int v = (int)(bitbuf & ((1u << need) - 1));
    bitbuf >>= need; bitcnt -= need;
    return v;
  }
  struct Huff {
    int counts[16] = {0};
    std::vector<int> symbols;
    bool Build(const std::vector<int>& lengths) {
      for (int l : lengths) {
        if (l < 0 || l > 15) return false;
        counts[l]++;
      }
      // Reject oversubscribed tables (Kraft sum > 1): they cannot
      // be a real prefix code. Incomplete tables stay allowed
      // (single distance code is legal deflate); Decode fails
      // safely on unused paths.
      int left = 1;
      for (int len = 1; len < 16; len++) {
        left <<= 1;
        left -= counts[len];
        if (left < 0) return false;
      }
      if (counts[0] == (int)lengths.size()) return true;
      int offs[16] = {0};
      for (int i = 2; i < 16; i++)
        offs[i] = offs[i - 1] + counts[i - 1];
      symbols.assign(lengths.size(), 0);
      for (size_t i = 0; i < lengths.size(); i++)
        if (lengths[i]) symbols[offs[lengths[i]]++] = (int)i;
      return true;
    }
  };
  int Decode(const Huff& h) {
    int code = 0, first = 0, index = 0;
    for (int len = 1; len < 16; len++) {
      code |= Bits(1);
      int count = h.counts[len];
      if (code >= first && code - first < count &&
          index + code - first < (int)h.symbols.size())
        return h.symbols[index + code - first];
      index += count; first = (first + count) << 1; code <<= 1;
    }
    ok = false;
    return -1;
  }
  bool Run(std::string* out, size_t cap) {
    static const int kLenBase[] = {3,4,5,6,7,8,9,10,11,13,15,17,19,23,
        27,31,35,43,51,59,67,83,99,115,131,163,195,227,258};
    static const int kLenExt[] = {0,0,0,0,0,0,0,0,1,1,1,1,2,2,2,2,3,3,
        3,3,4,4,4,4,5,5,5,5,0};
    static const int kDistBase[] = {1,2,3,4,5,7,9,13,17,25,33,49,65,97,
        129,193,257,385,513,769,1025,1537,2049,3073,4097,6145,8193,
        12289,16385,24577};
    static const int kDistExt[] = {0,0,0,0,1,1,2,2,3,3,4,4,5,5,6,6,7,
        7,8,8,9,9,10,10,11,11,12,12,13,13};
    while (ok) {
      int last = Bits(1), type = Bits(2);
      if (!ok) return false;
      if (type == 0) {
        bitbuf = 0; bitcnt = 0;
        if (pos + 4 > n) return false;
        int len = d[pos] | (d[pos + 1] << 8);
        pos += 4;
        if (pos + (size_t)len > n || out->size() + len > cap) return false;
        out->append((const char*)d + pos, len);
        pos += len;
      } else if (type == 1 || type == 2) {
        Huff lit, dist;
        if (type == 1) {
          std::vector<int> ll(288), dd(32, 5);
          for (int i = 0; i < 144; i++) ll[i] = 8;
          for (int i = 144; i < 256; i++) ll[i] = 9;
          for (int i = 256; i < 280; i++) ll[i] = 7;
          for (int i = 280; i < 288; i++) ll[i] = 8;
          if (!lit.Build(ll) || !dist.Build(dd)) return false;
        } else {
          int hlit = Bits(5) + 257, hdist = Bits(5) + 1,
              hclen = Bits(4) + 4;
          static const int kOrder[] = {16,17,18,0,8,7,9,6,10,5,11,4,
                                       12,3,13,2,14,1,15};
          std::vector<int> cl(19, 0);
          for (int i = 0; i < hclen; i++) cl[kOrder[i]] = Bits(3);
          Huff ch;
          if (!ch.Build(cl)) return false;
          std::vector<int> lens;
          while ((int)lens.size() < hlit + hdist && ok) {
            int sym = Decode(ch);
            if (sym < 16) lens.push_back(sym);
            else if (sym == 16) {
              if (lens.empty()) return false;
              int rep = 3 + Bits(2);
              while (rep--) lens.push_back(lens.back());
            } else if (sym == 17) {
              int rep = 3 + Bits(3);
              while (rep--) lens.push_back(0);
            } else if (sym == 18) {
              int rep = 11 + Bits(7);
              while (rep--) lens.push_back(0);
            } else return false;
          }
          if ((int)lens.size() != hlit + hdist) return false;
          if (!lit.Build(std::vector<int>(lens.begin(),
                                          lens.begin() + hlit)) ||
              !dist.Build(std::vector<int>(lens.begin() + hlit,
                                           lens.end())))
            return false;
        }
        while (ok) {
          int sym = Decode(lit);
          if (!ok || sym < 0) return false;
          if (sym < 256) {
            out->push_back((char)sym);
            if (out->size() > cap) return false;
          } else if (sym == 256) break;
          else {
            int li = sym - 257;
            if (li >= 29) return false;
            int len = kLenBase[li] + Bits(kLenExt[li]);
            int dsym = Decode(dist);
            if (!ok || dsym < 0 || dsym >= 30) return false;
            int distv = kDistBase[dsym] + Bits(kDistExt[dsym]);
            if ((size_t)distv > out->size()) return false;
            if (out->size() + len > cap) return false;
            size_t from = out->size() - distv;
            for (int i = 0; i < len; i++) out->push_back((*out)[from + i]);
          }
        }
      } else return false;
      if (last) return ok;
    }
    return false;
  }
};
inline uint16_t ExtU16(const std::string& s, size_t o) {
  return (uint16_t)((uint8_t)s[o] | ((uint8_t)s[o + 1] << 8));
}
inline uint32_t ExtU32(const std::string& s, size_t o) {
  return (uint32_t)(uint8_t)s[o] | ((uint32_t)(uint8_t)s[o + 1] << 8) |
         ((uint32_t)(uint8_t)s[o + 2] << 16) |
         ((uint32_t)(uint8_t)s[o + 3] << 24);
}
// Extract zip (or crx wrapping one) into name->bytes. Caps: 500
// files, 64 MB total, 16 MB each; traversal names refused.
inline bool ExtUnzip(const std::string& data,
                     std::map<std::string, std::string>* files,
                     std::string* why) {
  files->clear();
  size_t base = 0;
  if (data.size() > 16 && data.compare(0, 4, "Cr24") == 0) {
    uint32_t ver = ExtU32(data, 4);
    if (ver == 2) {
      if (data.size() < 16) { *why = "Bad .crx header."; return false; }
      base = 16 + ExtU32(data, 8) + ExtU32(data, 12);
    } else if (ver == 3) {
      if (data.size() < 12) { *why = "Bad .crx header."; return false; }
      base = 12 + ExtU32(data, 8);
    } else { *why = "Unsupported .crx version."; return false; }
    if (base >= data.size()) { *why = "Bad .crx header."; return false; }
  }
  size_t total = 0;
  size_t pos = base;
  while (pos + 30 <= data.size() && ExtU32(data, pos) == 0x04034b50) {
    uint16_t method = ExtU16(data, pos + 8);
    uint32_t csize = ExtU32(data, pos + 18);
    uint32_t usize = ExtU32(data, pos + 22);
    uint16_t nlen = ExtU16(data, pos + 26);
    uint16_t elen = ExtU16(data, pos + 28);
    if (pos + 30 + nlen + elen + csize > data.size()) {
      *why = "Truncated archive.";
      return false;
    }
    std::string name = data.substr(pos + 30, nlen);
    size_t cpos = pos + 30 + nlen + elen;
    pos = cpos + csize;
    if (name.empty() || name.back() == '/') continue;
    // Strip a single top folder later; here refuse escapes.
    std::string norm = name;
    for (auto& c : norm) if (c == '\\') c = '/';
    if (!ExtSafeRelPath(norm)) {
      *why = "Archive contains an unsafe path: " + name;
      return false;
    }
    if (usize > 16 * 1024 * 1024 || files->size() >= 500 ||
        total + usize > 64 * 1024 * 1024) {
      *why = "Extension too large (caps: 500 files, 64 MB).";
      return false;
    }
    std::string out;
    if (method == 0) {
      out = data.substr(cpos, csize);
    } else if (method == 8) {
      ExtInflate inf{(const uint8_t*)data.data() + cpos, csize};
      if (!inf.Run(&out, 16 * 1024 * 1024)) {
        *why = "Could not decompress " + name;
        return false;
      }
    } else {
      *why = "Unsupported compression in archive.";
      return false;
    }
    if (out.size() != usize) {
      *why = "Archive entry size mismatch: " + name;
      return false;
    }
    total += out.size();
    (*files)[norm] = out;
  }
  if (files->empty()) { *why = "No files in archive."; return false; }
  // Single wrapping folder: strip it when manifest is inside.
  if (!files->count("manifest.json")) {
    std::string prefix;
    bool same = true;
    for (auto& kv : *files) {
      size_t slash = kv.first.find('/');
      if (slash == std::string::npos) { same = false; break; }
      std::string p = kv.first.substr(0, slash + 1);
      if (prefix.empty()) prefix = p;
      else if (prefix != p) { same = false; break; }
    }
    if (same && files->count(prefix + "manifest.json")) {
      std::map<std::string, std::string> stripped;
      for (auto& kv : *files)
        stripped[kv.first.substr(prefix.size())] = kv.second;
      *files = stripped;
    }
  }
  return true;
}

// ---- installed extension record + store ----
struct ExtRecord {
  std::string id, name, version, description, source;  // folder name
  int manifest_version = 3;
  bool enabled = true;
  bool private_allowed = false;  // off by default, opt-in per ext
  std::set<std::string> site_off;  // per-site toggle (host)
  // Host patterns the user approved at install/upgrade. Content
  // scripts whose match pattern is not in here never inject.
  std::set<std::string> approved_hosts;
  bool host_grant_recorded = false;  // false = legacy state file
  std::string update_url, latest_seen;  // update check result
  ExtManifest manifest;
  // Isolated storage: native-side only, key -> JSON text.
  std::map<std::string, std::string> storage;
  bool RunsOn(const std::string& host, bool is_private,
              bool is_agent) const {
    if (!enabled || is_agent) return false;  // never in agent tab
    if (is_private && !private_allowed) return false;
    return !site_off.count(host);
  }
};
inline std::string ExtIdFor(const std::string& name,
                            const std::string& source) {
  // Stable id from name+source (FNV-1a, hex) - not a store id.
  uint64_t h = 1469598103934665603ull;
  for (char c : name + "|" + source) {
    h ^= (uint8_t)c;
    h *= 1099511628211ull;
  }
  char buf[32];
  snprintf(buf, 32, "mewpaw-%016llx", (unsigned long long)h);
  return buf;
}
inline int ExtVersionCompare(const std::string& a,
                             const std::string& b) {
  auto parts = [](const std::string& v) {
    std::vector<long> out;
    std::string cur;
    for (char c : v + ".") {
      if (c == '.') { out.push_back(atol(cur.c_str())); cur.clear(); }
      else if (std::isdigit((unsigned char)c)) cur += c;
    }
    return out;
  };
  auto pa = parts(a), pb = parts(b);
  for (size_t i = 0; i < std::max(pa.size(), pb.size()); i++) {
    long x = i < pa.size() ? pa[i] : 0;
    long y = i < pb.size() ? pb[i] : 0;
    if (x != y) return x < y ? -1 : 1;
  }
  return 0;
}
// Parse an update manifest (gupdate XML or JSON) for a version.
inline std::string ExtUpdateVersion(const std::string& body) {
  size_t p = body.find("version=");
  if (p != std::string::npos) {
    size_t q1 = body.find_first_of("\"'", p);
    if (q1 != std::string::npos) {
      size_t q2 = body.find(body[q1], q1 + 1);
      if (q2 != std::string::npos) return body.substr(q1 + 1, q2 - q1 - 1);
    }
  }
  ExtJson j;
  if (ExtParseJson(body, &j)) return j.Str("version");
  return "";
}

inline std::string ExtEsc(const std::string& s) {
  std::string o;
  for (char c : s) {
    if (c == '\\') o += "\\\\";
    else if (c == '\t') o += "\\t";
    else if (c == '\n') o += "\\n";
    else if (c == '\r') o += "\\r";
    else o += c;
  }
  return o;
}
inline std::string ExtUnesc(const std::string& s) {
  std::string o;
  for (size_t i = 0; i < s.size(); i++) {
    if (s[i] == '\\' && i + 1 < s.size()) {
      i++;
      o += s[i] == 't' ? '\t' : s[i] == 'n' ? '\n'
           : s[i] == 'r' ? '\r' : s[i];
    } else o += s[i];
  }
  return o;
}
class ExtStore {
 public:
  std::vector<ExtRecord> exts;
  ExtRecord* Find(const std::string& id) {
    for (auto& e : exts) if (e.id == id) return &e;
    return nullptr;
  }
  bool Remove(const std::string& id) {
    for (size_t i = 0; i < exts.size(); i++)
      if (exts[i].id == id) { exts.erase(exts.begin() + i); return true; }
    return false;
  }
  std::string Serialize() const {
    std::string o = "MEWPAW-EXTENSIONS-1\n";
    for (auto& e : exts) {
      o += "E\t" + e.id + "\t" + ExtEsc(e.source) + "\t" +
           (e.enabled ? "1" : "0") + "\t" +
           (e.private_allowed ? "1" : "0") + "\t" +
           ExtEsc(e.latest_seen) + "\t" +
           (e.host_grant_recorded ? "1" : "0") + "\n";
      for (auto& h : e.site_off) o += "S\t" + e.id + "\t" + h + "\n";
      for (auto& h : e.approved_hosts)
        o += "H\t" + e.id + "\t" + ExtEsc(h) + "\n";
      for (auto& kv : e.storage)
        o += "D\t" + e.id + "\t" + ExtEsc(kv.first) + "\t" +
             ExtEsc(kv.second) + "\n";
    }
    return o;
  }
  // State only; manifests are re-read from each source folder.
  bool ParseState(const std::string& text) {
    if (text.rfind("MEWPAW-EXTENSIONS-1\n", 0) != 0) return false;
    size_t pos = 20;
    while (pos < text.size()) {
      size_t nl = text.find('\n', pos);
      std::string line = text.substr(
          pos, nl == std::string::npos ? std::string::npos : nl - pos);
      pos = nl == std::string::npos ? text.size() : nl + 1;
      std::vector<std::string> f;
      size_t p = 0;
      while (true) {
        size_t t = line.find('\t', p);
        f.push_back(ExtUnesc(line.substr(
            p, t == std::string::npos ? std::string::npos : t - p)));
        if (t == std::string::npos) break;
        p = t + 1;
      }
      if (f.size() < 2) continue;
      ExtRecord* e = Find(f[1]);
      if (!e) continue;
      if (f[0] == "E" && f.size() >= 6) {
        e->enabled = f[3] == "1";
        e->private_allowed = f[4] == "1";
        e->latest_seen = f[5];
        e->host_grant_recorded = f.size() >= 7 && f[6] == "1";
      } else if (f[0] == "H" && f.size() >= 3) {
        e->approved_hosts.insert(f[2]);
      } else if (f[0] == "S" && f.size() >= 3) {
        e->site_off.insert(ExtLow(f[2]));
      } else if (f[0] == "D" && f.size() >= 4 &&
                 e->storage.size() < 1000 && f[3].size() < 65536) {
        e->storage[f[2]] = f[3];
      }
    }
    return true;
  }
};

// chrome.* API for content scripts / extension pages. Storage
// snapshot comes from native and stays in a closure; writes go
// back through the isolated renderer IPC reporter (never
// document.title) so page storage never holds extension data.
// Deliberately small API surface.
// Browser-process grant binding one injected reporter closure to
// one extension in one browser on one approved pattern (content
// script) or under its own base URL (popup/options page).
struct ExtReportGrant {
  std::string ext_id;
  int browser_id = -1;
  std::string pattern;   // content-script match pattern, or empty
  std::string base_url;  // extension page base, or empty
};
inline bool ExtGrantAllows(const ExtReportGrant& g, const ExtRecord& e,
                           int browser_id, const std::string& url,
                           const std::string& host, bool is_private,
                           bool is_agent) {
  if (g.ext_id != e.id || g.browser_id != browser_id || !e.enabled ||
      is_agent)
    return false;
  if (!g.base_url.empty()) return url.rfind(g.base_url, 0) == 0;
  return e.RunsOn(host, is_private, is_agent) &&
         e.approved_hosts.count(g.pattern) &&
         ExtMatchPattern(g.pattern, url);
}
// API object as a JS expression. The storage snapshot and the
// reporter token live only in this closure: nothing is published
// on window, so page scripts cannot read storage or forge writes.
// `token` must be hex (minted natively); it is embedded quoted.
inline std::string ExtApiJs(const ExtRecord& e,
                            const std::string& report_fn,
                            const std::string& base_url,
                            const std::string& token) {
  std::string store = "{";
  bool first = true;
  for (auto& kv : e.storage) {
    if (!first) store += ",";
    first = false;
    store += "\"" + ExtJsonEscape(kv.first) + "\":" + kv.second;
  }
  store += "}";
  std::string js =
      "(()=>{const reportFn=" + report_fn + ";"
      "const store=" + store + ";"
      "const report=(op,k,v)=>{try{reportFn("
      "encodeURIComponent(JSON.stringify({tok:'" + token +
      "',op:op,k:k,v:v})))}catch(e){}};"
      "const area={get:(keys,cb)=>{let out={};"
      "if(keys==null)out=Object.assign({},store);"
      "else if(typeof keys==='string')out[keys]=store[keys];"
      "else if(Array.isArray(keys))keys.forEach(k=>out[k]=store[k]);"
      "else Object.keys(keys).forEach(k=>out[k]=k in store?store[k]:keys[k]);"
      "if(cb)cb(out);return Promise.resolve(out)},"
      "set:(items,cb)=>{Object.keys(items).forEach(k=>{store[k]=items[k];"
      "report('set',k,items[k])});if(cb)cb();return Promise.resolve()},"
      "remove:(keys,cb)=>{(Array.isArray(keys)?keys:[keys]).forEach(k=>{"
      "delete store[k];report('remove',k,null)});if(cb)cb();"
      "return Promise.resolve()},"
      "clear:(cb)=>{Object.keys(store).forEach(k=>{delete store[k];"
      "report('remove',k,null)});if(cb)cb();return Promise.resolve()}};"
      "const api={runtime:{id:'" + e.id + "',"
      "getManifest:()=>({name:'" + ExtJsonEscape(e.name) +
      "',version:'" + ExtJsonEscape(e.version) +
      "',manifest_version:" + std::to_string(e.manifest_version) + "}),"
      "getURL:(p)=>'" + base_url + "'+String(p).replace(/^\\//,''),"
      "sendMessage:(m,cb)=>{if(cb)cb(undefined);"
      "return Promise.resolve(undefined)},"
      "onMessage:{addListener:()=>{}},onInstalled:{addListener:()=>{}}},"
      "storage:{local:area,sync:area,session:area,"
      "onChanged:{addListener:()=>{}}},"
      "i18n:{getMessage:(k)=>k},"
      "action:{setBadgeText:()=>{},onClicked:{addListener:()=>{}}},"
      "browserAction:{setBadgeText:()=>{},onClicked:{addListener:()=>{}}}};"
      "return api;})()";
  return js;
}
// Extension popup/options pages only: the extension's own page
// gets window.chrome/browser. Never use on web pages.
inline std::string ExtShimJs(const ExtRecord& e,
                             const std::string& report_fn,
                             const std::string& base_url,
                             const std::string& token) {
  return "(()=>{const api=" + ExtApiJs(e, report_fn, base_url, token) +
         ";window.chrome=api;window.browser=api;})();";
}

}  // namespace mewpaw
