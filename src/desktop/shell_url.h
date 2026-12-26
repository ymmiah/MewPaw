// PAW-13 S2: exact bundled-shell URL matching and file:// containment.
// Pure helpers so ctest can prove suffix tricks and path traversal fail.
#pragma once
#include <cctype>
#include <string>
#include <vector>

namespace mewpaw {
namespace shell {

inline std::string Low(std::string s) {
  for (auto& c : s)
    if (c >= 'A' && c <= 'Z') c = (char)(c + 32);
  return s;
}

inline int HexVal(char c) {
  if (c >= '0' && c <= '9') return c - '0';
  if (c >= 'a' && c <= 'f') return c - 'a' + 10;
  if (c >= 'A' && c <= 'F') return c - 'A' + 10;
  return -1;
}

inline std::string PercentDecode(const std::string& s) {
  std::string o;
  o.reserve(s.size());
  for (size_t i = 0; i < s.size(); i++) {
    if (s[i] == '%' && i + 2 < s.size()) {
      int hi = HexVal(s[i + 1]), lo = HexVal(s[i + 2]);
      if (hi >= 0 && lo >= 0) {
        o += (char)((hi << 4) | lo);
        i += 2;
        continue;
      }
    }
    o += s[i];
  }
  return o;
}

inline std::string StripQueryHash(std::string s) {
  auto q = s.find_first_of("?#");
  if (q != std::string::npos) s = s.substr(0, q);
  return s;
}

inline std::string NormalizeSlashes(std::string s) {
  for (auto& c : s)
    if (c == '\\') c = '/';
  return s;
}

// Collapse "." / ".." without touching the leading slash / drive.
inline std::string CollapseDots(const std::string& path) {
  std::string p = NormalizeSlashes(path);
  std::vector<std::string> parts;
  std::string cur;
  bool abs = !p.empty() && p[0] == '/';
  for (size_t i = 0; i <= p.size(); i++) {
    if (i == p.size() || p[i] == '/') {
      if (cur == "..") {
        if (!parts.empty() && parts.back() != "..") parts.pop_back();
        else if (!abs) parts.push_back("..");
      } else if (!cur.empty() && cur != ".") {
        parts.push_back(cur);
      }
      cur.clear();
    } else {
      cur += p[i];
    }
  }
  std::string o = abs ? "/" : "";
  for (size_t i = 0; i < parts.size(); i++) {
    if (i) o += '/';
    o += parts[i];
  }
  if (o.empty()) o = abs ? "/" : ".";
  return o;
}

inline std::string FilePathOfUrl(const std::string& url) {
  std::string u = StripQueryHash(url);
  std::string low = Low(u);
  if (low.rfind("file://", 0) != 0) return "";
  std::string rest = u.substr(7);
  // file://localhost/path and file:///path
  if (Low(rest).rfind("localhost/", 0) == 0) rest = rest.substr(9);
  rest = PercentDecode(rest);
  rest = NormalizeSlashes(rest);
#ifdef _WIN32
  // file:///C:/foo -> C:/foo
  if (rest.size() >= 3 && rest[0] == '/' &&
      std::isalpha((unsigned char)rest[1]) && rest[2] == ':')
    rest = rest.substr(1);
#endif
  return CollapseDots(rest);
}

inline bool PathEqual(const std::string& a, const std::string& b) {
#ifdef _WIN32
  return Low(NormalizeSlashes(a)) == Low(NormalizeSlashes(b));
#else
  return NormalizeSlashes(a) == NormalizeSlashes(b);
#endif
}

inline bool PathIsInside(const std::string& path, const std::string& dir) {
  if (path.empty() || dir.empty()) return false;
  std::string p = CollapseDots(NormalizeSlashes(path));
  std::string d = CollapseDots(NormalizeSlashes(dir));
  while (d.size() > 1 && d.back() == '/') d.pop_back();
#ifdef _WIN32
  p = Low(p);
  d = Low(d);
#endif
  if (p == d) return true;
  return p.size() > d.size() && p.compare(0, d.size(), d) == 0 &&
         p[d.size()] == '/';
}

inline std::string BaseName(const std::string& path) {
  std::string p = NormalizeSlashes(path);
  auto s = p.find_last_of('/');
  return s == std::string::npos ? p : p.substr(s + 1);
}

// True only for the exact canonical bundled ui.html, never a suffix match.
inline bool IsExactShellUrl(const std::string& url,
                            const std::string& canonical_ui_path) {
  if (canonical_ui_path.empty()) return false;
  std::string path = FilePathOfUrl(url);
  if (path.empty()) return false;
  return PathEqual(path, CollapseDots(NormalizeSlashes(canonical_ui_path)));
}

// PAW-15 S8: fingerprint-test.html is recognised only at the exact
// canonical bundled path, matching IsExactShellUrl. Suffix tricks
// such as /tmp/fingerprint-test.html or .../fingerprint-test.html.bak
// must not be treated as the test page.
inline bool IsExactFingerprintTestUrl(const std::string& url,
                                      const std::string& canonical_fp_path) {
  return IsExactShellUrl(url, canonical_fp_path);
}

inline bool IsBundledContentFile(const std::string& url,
                                 const std::string& bundled_dir) {
  std::string path = FilePathOfUrl(url);
  if (path.empty() || bundled_dir.empty()) return false;
  if (!PathIsInside(path, bundled_dir)) return false;
  std::string dir = CollapseDots(NormalizeSlashes(bundled_dir));
  while (dir.size() > 1 && dir.back() == '/') dir.pop_back();
  std::string name = BaseName(path);
  std::string parent = path.size() > name.size()
                           ? path.substr(0, path.size() - name.size())
                           : "";
  while (parent.size() > 1 && parent.back() == '/') parent.pop_back();
  if (!PathEqual(parent, dir)) return false;
#ifdef _WIN32
  name = Low(name);
#endif
  static const char* kOk[] = {"start.html", "interstitial.html",
                              "agent-demo.html", "fingerprint-test.html",
                              "leak-test.html", "demo.html",
                              "settings.html"};
  for (auto* n : kOk)
    if (name == n) return true;
  return false;
}

// Content tabs may load bundled pages and installed extension files.
// Arbitrary file:// (e.g. /etc/passwd, attacker ui.html) is refused.
inline bool AllowContentFileUrl(const std::string& url,
                                const std::string& bundled_dir,
                                const std::string& ext_dir) {
  std::string path = FilePathOfUrl(url);
  if (path.empty()) return false;
  if (IsBundledContentFile(url, bundled_dir)) return true;
  if (!ext_dir.empty() && PathIsInside(path, ext_dir)) return true;
  return false;
}

// PAW-16: full-tab settings is recognised only at the exact canonical
// bundled settings.html path, same rule as the shell (PAW-13 S2).
inline bool IsExactSettingsUrl(const std::string& url,
                               const std::string& canonical_settings_path) {
  return IsExactShellUrl(url, canonical_settings_path);
}

// mewpaw://settings and mewpaw://settings/<section> are the only
// settings routes; lookalikes (mewpaw://settings.evil, userinfo,
// ports, traversal in the section) are refused.
inline bool IsSettingsRoute(const std::string& url,
                            std::string* section_out = nullptr) {
  std::string u = StripQueryHash(url);
  std::string low = Low(u);
  const std::string base = "mewpaw://settings";
  if (low == base || low == base + "/") {
    if (section_out) *section_out = "";
    return true;
  }
  if (low.rfind(base + "/", 0) != 0) return false;
  std::string section = Low(u.substr(base.size() + 1));
  if (section.empty() || section.find('/') != std::string::npos)
    return false;
  for (char c : section)
    if (!((c >= 'a' && c <= 'z') || c == '-')) return false;
  if (section_out) *section_out = section;
  return true;
}

// Bundled locale codes only; anything else falls back to English and
// can never become a path (no separators, dots or traversal).
inline bool LocaleCodeAllowed(const std::string& code) {
  return code == "en" || code == "ur" || code == "bn";
}
inline std::string NormalizeLocaleCode(const std::string& code) {
  return LocaleCodeAllowed(Low(code)) ? Low(code) : "en";
}

}  // namespace shell
}  // namespace mewpaw
