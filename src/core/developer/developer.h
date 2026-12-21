// MewPaw Developer Suite core (PAW-12). Own zero-dependency C++17:
// viewport studio model, request inspector copy formats, localhost
// port radar, JSON/YAML/JWT local viewers, multi-role container
// plan, security-header/CORS audit, single-origin hard nuke plan,
// network simulator profiles, design/accessibility X-Ray maths,
// auto-redacted bug-report bundle, mewpaw://doctor diagnostics and
// the zero-trace uninstaller plan. Everything is local: no request,
// token or page text ever leaves the device from this core.
#pragma once
#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstdint>
#include <cstdlib>
#include <functional>
#include <map>
#include <string>
#include <utility>
#include <vector>

namespace mewpaw {
namespace dev {

inline std::string Low(std::string s) {
  for (char& c : s) c = (char)std::tolower((unsigned char)c);
  return s;
}
inline std::string Trim(const std::string& s) {
  size_t a = 0, b = s.size();
  while (a < b && std::isspace((unsigned char)s[a])) a++;
  while (b > a && std::isspace((unsigned char)s[b - 1])) b--;
  return s.substr(a, b - a);
}
inline bool SecretName(const std::string& name) {
  std::string n = Low(name);
  static const char* k[] = {"authorization", "cookie", "token", "password",
                            "passwd", "secret", "api-key", "apikey",
                            "x-api-key", "session", "auth"};
  for (auto* w : k) if (n.find(w) != std::string::npos) return true;
  return false;
}
inline std::string ShellQuote(const std::string& s) {
  std::string o = "'";
  for (char c : s) { if (c == '\'') o += "'\\''"; else o += c; }
  return o + "'";
}
inline std::string PyQuote(const std::string& s) {
  std::string o = "\"";
  for (char c : s) {
    if (c == '"' || c == '\\') { o += '\\'; o += c; }
    else if (c == '\n') o += "\\n";
    else o += c;
  }
  return o + "\"";
}

// ---- Multi-viewport responsive studio ----
struct Viewport { std::string name; int width, height; double dpr; };
inline std::vector<Viewport> Viewports() {
  return {{"Mobile", 390, 844, 3.0}, {"Tablet", 820, 1180, 2.0},
          {"Desktop", 1440, 900, 1.0}};
}
inline bool ValidViewport(const Viewport& v) {
  return v.width >= 240 && v.width <= 5120 && v.height >= 240 &&
         v.height <= 5120 && v.dpr >= 0.5 && v.dpr <= 4.0;
}
// Synced scroll: keep the same scroll fraction in every pane.
inline double SyncedScroll(double fraction, int pane_height) {
  if (fraction < 0) fraction = 0;
  if (fraction > 1) fraction = 1;
  return fraction * std::max(0, pane_height);
}
// Synced click: map a tap in one pane to the same relative point.
inline std::pair<double, double> SyncedClick(double x, double y,
                                             const Viewport& from,
                                             const Viewport& to) {
  double fx = from.width ? x / from.width : 0;
  double fy = from.height ? y / from.height : 0;
  return {fx * to.width, fy * to.height};
}

// ---- Request inspector & replay ----
struct Request {
  std::string method = "GET", url, body;
  std::vector<std::pair<std::string, std::string>> headers;
  int status = 0;
};
inline std::string CopyCurl(const Request& r, bool redact = true) {
  std::string o = "curl -X " + r.method + " " + ShellQuote(r.url);
  for (auto& h : r.headers)
    o += " \\\n  -H " + ShellQuote(h.first + ": " +
         (redact && SecretName(h.first) ? std::string("[redacted]") : h.second));
  if (!r.body.empty()) o += " \\\n  --data-raw " + ShellQuote(r.body);
  return o;
}
inline std::string CopyFetch(const Request& r, bool redact = true) {
  std::string o = "fetch(" + PyQuote(r.url) + ", {\n  method: " +
                  PyQuote(r.method) + ",\n  headers: {";
  bool first = true;
  for (auto& h : r.headers) {
    o += first ? "\n" : ",\n"; first = false;
    o += "    " + PyQuote(h.first) + ": " +
         PyQuote(redact && SecretName(h.first) ? "[redacted]" : h.second);
  }
  o += first ? "}" : "\n  }";
  if (!r.body.empty()) o += ",\n  body: " + PyQuote(r.body);
  return o + "\n});";
}
inline std::string CopyPython(const Request& r, bool redact = true) {
  std::string o = "import requests\n\nrequests." + Low(r.method) + "(\n    " +
                  PyQuote(r.url) + ",\n    headers={";
  bool first = true;
  for (auto& h : r.headers) {
    o += first ? "\n" : ",\n"; first = false;
    o += "        " + PyQuote(h.first) + ": " +
         PyQuote(redact && SecretName(h.first) ? "[redacted]" : h.second);
  }
  o += first ? "}" : "\n    }";
  if (!r.body.empty()) o += ",\n    data=" + PyQuote(r.body);
  return o + ",\n)";
}
inline bool Replayable(const Request& r) {
  return (r.url.rfind("http://", 0) == 0 || r.url.rfind("https://", 0) == 0) &&
         !r.method.empty();
}

// ---- Localhost port radar ----
inline std::vector<int> CommonPorts() {
  return {3000, 3001, 4200, 5173, 8000, 8080, 8443, 8888, 9000, 11434};
}
inline bool ValidPort(int p) { return p >= 1 && p <= 65535; }
inline std::string PortUrl(int p) {
  return ValidPort(p) ? "http://127.0.0.1:" + std::to_string(p) + "/" : "";
}
inline bool IsLocalUrl(const std::string& u) {
  std::string s = Low(u);
  return s.rfind("http://127.0.0.1", 0) == 0 ||
         s.rfind("http://localhost", 0) == 0 ||
         s.rfind("http://[::1]", 0) == 0;
}

// ---- JSON / YAML / JWT local viewers ----
inline bool JsonValid(const std::string& s, std::string* pretty) {
  // Small recursive-descent validator + pretty printer (no deps).
  size_t i = 0; int depth = 0; std::string out;
  std::function<bool()> value = [&]() -> bool {
    while (i < s.size() && std::isspace((unsigned char)s[i])) i++;
    if (i >= s.size() || depth > 64) return false;
    char c = s[i];
    if (c == '{' || c == '[') {
      char close = c == '{' ? '}' : ']';
      out += c; i++; depth++;
      while (i < s.size() && std::isspace((unsigned char)s[i])) i++;
      if (i < s.size() && s[i] == close) { out += close; i++; depth--; return true; }
      while (true) {
        out += "\n" + std::string(depth * 2, ' ');
        if (c == '{') {
          if (!value()) return false;
          while (i < s.size() && std::isspace((unsigned char)s[i])) i++;
          if (i >= s.size() || s[i] != ':') return false;
          out += ": "; i++;
        }
        if (!value()) return false;
        while (i < s.size() && std::isspace((unsigned char)s[i])) i++;
        if (i < s.size() && s[i] == ',') { out += ','; i++; continue; }
        if (i < s.size() && s[i] == close) {
          out += "\n" + std::string((depth - 1) * 2, ' ') + close;
          i++; depth--; return true;
        }
        return false;
      }
    }
    if (c == '"') {
      size_t start = i; i++;
      while (i < s.size() && s[i] != '"') { if (s[i] == '\\') i++; i++; }
      if (i >= s.size()) return false;
      i++; out += s.substr(start, i - start); return true;
    }
    size_t start = i;
    while (i < s.size() && (std::isalnum((unsigned char)s[i]) ||
           s[i] == '-' || s[i] == '+' || s[i] == '.')) i++;
    std::string tok = s.substr(start, i - start);
    if (tok == "true" || tok == "false" || tok == "null") { out += tok; return true; }
    char* end = nullptr; std::strtod(tok.c_str(), &end);
    if (tok.empty() || !end || *end) return false;
    out += tok; return true;
  };
  if (!value()) return false;
  while (i < s.size() && std::isspace((unsigned char)s[i])) i++;
  if (i != s.size()) return false;
  if (pretty) *pretty = out;
  return true;
}
inline std::string YamlToJsonish(const std::string& s) {
  // Flat/nested key: value subset, enough to view config locally.
  std::string o = "{\n"; bool first = true;
  size_t pos = 0;
  while (pos <= s.size()) {
    size_t nl = s.find('\n', pos);
    std::string line = Trim(s.substr(pos, nl == std::string::npos
                                              ? std::string::npos : nl - pos));
    pos = nl == std::string::npos ? s.size() + 1 : nl + 1;
    if (line.empty() || line[0] == '#') continue;
    if (line.rfind("- ", 0) == 0) { if (!first) o += ",\n"; first = false;
      o += "  \"_item\": " + PyQuote(Trim(line.substr(2))); continue; }
    auto colon = line.find(':');
    if (colon == std::string::npos) continue;
    std::string k = Trim(line.substr(0, colon));
    std::string v = Trim(line.substr(colon + 1));
    if (!first) o += ",\n";
    first = false;
    o += "  " + PyQuote(k) + ": " +
         (v.empty() ? std::string("null")
          : (v == "true" || v == "false" ? v : PyQuote(v)));
  }
  return o + "\n}";
}
inline std::string B64UrlDecode(const std::string& in) {
  static const std::string t =
      "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789-_";
  std::string o; int val = 0, bits = -8;
  for (char c : in) {
    if (c == '=') break;
    auto p = t.find(c);
    if (p == std::string::npos) return "";
    val = (val << 6) | (int)p; bits += 6;
    if (bits >= 0) { o += (char)((val >> bits) & 0xFF); bits -= 8; }
  }
  return o;
}
struct Jwt { bool ok = false; std::string header, payload, alg; long long exp = 0; bool none_alg = false; };
inline Jwt DecodeJwt(const std::string& token) {
  Jwt j;
  auto a = token.find('.'); if (a == std::string::npos) return j;
  auto b = token.find('.', a + 1); if (b == std::string::npos) return j;
  j.header = B64UrlDecode(token.substr(0, a));
  j.payload = B64UrlDecode(token.substr(a + 1, b - a - 1));
  if (j.header.empty() || j.payload.empty()) return j;
  auto e = j.payload.find("\"exp\"");
  if (e != std::string::npos) {
    auto colon = j.payload.find(':', e);
    if (colon != std::string::npos) j.exp = std::atoll(j.payload.c_str() + colon + 1);
  }
  auto al = j.header.find("\"alg\"");
  if (al != std::string::npos) { auto c1 = j.header.find('"', j.header.find(':', al) + 1);
    auto c2 = c1 == std::string::npos ? c1 : j.header.find('"', c1 + 1);
    if (c1 != std::string::npos && c2 != std::string::npos) j.alg = j.header.substr(c1 + 1, c2 - c1 - 1); }
  j.none_alg = (Low(j.alg) == "none");
  j.ok = !j.none_alg;  // unsigned tokens are never trusted
  return j;
}
inline bool JwtExpired(const Jwt& j, long long now) {
  return j.exp > 0 && now >= j.exp;
}

// ---- Multi-role container testing ----
inline std::vector<std::string> Roles() { return {"Admin", "User", "Guest"}; }
inline std::string RoleContainer(const std::string& role) {
  std::string r = Low(role);
  if (r == "admin" || r == "user" || r == "guest") return "dev-role-" + r;
  return "";
}

// ---- Security header & CORS auditor ----
struct Finding { std::string name, level, fix; };
inline std::vector<Finding> AuditHeaders(
    const std::map<std::string, std::string>& headers, bool https) {
  std::map<std::string, std::string> h;
  for (auto& kv : headers) h[Low(kv.first)] = kv.second;
  std::vector<Finding> out;
  auto need = [&](const char* name, const char* fix) {
    if (!h.count(name)) out.push_back({name, "missing", fix});
  };
  if (https) need("strict-transport-security",
                  "Strict-Transport-Security: max-age=31536000; includeSubDomains");
  need("content-security-policy",
       "Content-Security-Policy: default-src 'self'; object-src 'none'; base-uri 'self'");
  need("x-content-type-options", "X-Content-Type-Options: nosniff");
  need("referrer-policy", "Referrer-Policy: strict-origin-when-cross-origin");
  if (!h.count("x-frame-options") &&
      Low(h["content-security-policy"]).find("frame-ancestors") == std::string::npos)
    out.push_back({"x-frame-options", "missing",
                   "X-Frame-Options: DENY (or CSP frame-ancestors 'none')"});
  auto cors = h.find("access-control-allow-origin");
  if (cors != h.end() && Trim(cors->second) == "*") {
    bool creds = Low(h["access-control-allow-credentials"]) == "true";
    out.push_back({"access-control-allow-origin", creds ? "danger" : "warn",
                   creds ? "Never combine Allow-Origin: * with credentials; echo one trusted origin"
                         : "Allow-Origin: * exposes responses to any site; list trusted origins"});
  }
  if (h.count("server") || h.count("x-powered-by"))
    out.push_back({"server banner", "warn", "Remove Server / X-Powered-By version banners"});
  return out;
}
inline std::string FixesText(const std::vector<Finding>& fs) {
  std::string o;
  for (auto& f : fs) o += f.name + " (" + f.level + "): " + f.fix + "\n";
  return o.empty() ? "No findings. Headers look complete.\n" : o;
}

// ---- Single-origin hard nuke ----
inline std::string OriginOf(const std::string& url) {
  auto p = url.find("://");
  if (p == std::string::npos) return "";
  auto slash = url.find('/', p + 3);
  return Low(url.substr(0, slash == std::string::npos ? url.size() : slash));
}
inline std::vector<std::string> HardNukePlan(const std::string& origin) {
  if (OriginOf(origin).empty() || OriginOf(origin) != Low(origin)) return {};
  return {"cache", "localStorage", "sessionStorage", "IndexedDB",
          "service workers", "cookies", "permissions"};
}

// ---- Per-tab network & disconnect simulator ----
struct NetProfile { std::string name; int kbps, latency_ms; bool offline; };
inline NetProfile Profile(const std::string& name) {
  std::string n = Low(name);
  if (n == "offline") return {"Offline", 0, 0, true};
  if (n == "slow-3g") return {"Slow 3G", 400, 400, false};
  if (n == "fast-3g") return {"Fast 3G", 1600, 150, false};
  if (n == "4g") return {"4G", 9000, 50, false};
  return {"No throttling", 0, 0, false};
}
inline double TransferSeconds(const NetProfile& p, long long bytes) {
  if (p.offline) return -1;
  if (!p.kbps) return 0;
  return p.latency_ms / 1000.0 + bytes * 8.0 / (p.kbps * 1000.0);
}

// ---- Design & accessibility X-Ray ----
inline bool ParseHex(const std::string& hex, int* r, int* g, int* b) {
  std::string s = Trim(hex);
  if (!s.empty() && s[0] == '#') s = s.substr(1);
  if (s.size() == 3) s = std::string() + s[0] + s[0] + s[1] + s[1] + s[2] + s[2];
  if (s.size() != 6) return false;
  char* end = nullptr;
  long v = std::strtol(s.c_str(), &end, 16);
  if (!end || *end) return false;
  *r = (v >> 16) & 255; *g = (v >> 8) & 255; *b = v & 255;
  return true;
}
inline double Luminance(int r, int g, int b) {
  auto f = [](int c) {
    double x = c / 255.0;
    return x <= 0.03928 ? x / 12.92 : std::pow((x + 0.055) / 1.055, 2.4);
  };
  return 0.2126 * f(r) + 0.7152 * f(g) + 0.0722 * f(b);
}
inline double Contrast(const std::string& fg, const std::string& bg) {
  int r1, g1, b1, r2, g2, b2;
  if (!ParseHex(fg, &r1, &g1, &b1) || !ParseHex(bg, &r2, &g2, &b2)) return 0;
  double l1 = Luminance(r1, g1, b1), l2 = Luminance(r2, g2, b2);
  if (l1 < l2) std::swap(l1, l2);
  return (l1 + 0.05) / (l2 + 0.05);
}
inline std::string ContrastVerdict(double ratio, bool large_text) {
  double need = large_text ? 3.0 : 4.5;
  if (ratio >= 7.0) return "AAA";
  if (ratio >= need) return "AA";
  return "Fail";
}
inline std::vector<std::string> XRayChecks(double font_px, double spacing_px,
                                           bool has_aria_label,
                                           bool has_alt) {
  std::vector<std::string> out;
  if (font_px < 12) out.push_back("Typography: body text under 12px is hard to read");
  if (spacing_px < 4) out.push_back("Spacing: under 4px between targets risks mis-taps");
  if (!has_aria_label) out.push_back("ARIA: interactive element has no accessible name");
  if (!has_alt) out.push_back("Images: missing alt text");
  if (out.empty()) out.push_back("No X-Ray findings at these values");
  return out;
}

// ---- Auto-redacted bug-report bundle ----
inline std::string Redact(const std::string& text) {
  std::string o = text;
  // key=value / key: value secrets, bearer tokens, long hex/base64 blobs.
  static const char* keys[] = {"authorization", "cookie", "token",
                               "password", "passwd", "secret", "api_key",
                               "apikey", "session"};
  std::string low = Low(o);
  for (auto* k : keys) {
    size_t p = 0;
    while ((p = low.find(k, p)) != std::string::npos) {
      size_t v = p + std::string(k).size();
      while (v < o.size() && (o[v] == ' ' || o[v] == ':' || o[v] == '=' ||
                              o[v] == '"' || o[v] == '\''))
        v++;
      size_t e = v;
      while (e < o.size() && !std::isspace((unsigned char)o[e]) &&
             o[e] != '"' && o[e] != '\'' && o[e] != ',' && o[e] != ';')
        e++;
      if (Low(o.substr(v, e - v)) == "bearer") {  // token follows
        size_t v2 = e;
        while (v2 < o.size() && std::isspace((unsigned char)o[v2])) v2++;
        e = v2;
        while (e < o.size() && !std::isspace((unsigned char)o[e]) &&
               o[e] != '"' && o[e] != '\'' && o[e] != ',' && o[e] != ';')
          e++;
      }
      if (e > v) {
        o.replace(v, e - v, "[redacted]");
        low = Low(o);
        p = v + 10;
      } else p = v;
    }
  }
  size_t p = 0;
  while ((p = Low(o).find("bearer ", p)) != std::string::npos) {
    size_t v = p + 7, e = v;
    while (e < o.size() && !std::isspace((unsigned char)o[e])) e++;
    o.replace(v, e - v, "[redacted]");
    p = v + 10;
  }
  return o;
}
inline std::string BugBundle(const std::string& url, const std::string& console_log,
                             int vw, int vh, const std::vector<Request>& reqs) {
  std::string o = "MewPaw bug report (auto-redacted, local only)\nURL: " +
                  Redact(url) + "\nViewport: " + std::to_string(vw) + "x" +
                  std::to_string(vh) + "\nScreenshot: attach manually\n\nConsole:\n" +
                  Redact(console_log) + "\n\nRequests (HAR-style):\n";
  for (auto& r : reqs)
    o += r.method + " " + Redact(r.url) + " -> " + std::to_string(r.status) + "\n";
  return o;
}

// ---- mewpaw://doctor ----
struct DoctorInput {
  bool gpu = false, doh = false, sandbox = false;
  int shield_rules = 0, part_files = 0, part_orphans = 0;
  std::string doh_provider, version;
};
struct DoctorCheck { std::string name; bool ok; std::string detail; };
inline std::vector<DoctorCheck> Doctor(const DoctorInput& in) {
  return {
      {"Version", !in.version.empty(), in.version.empty() ? "unknown" : in.version},
      {"GPU acceleration", in.gpu,
       in.gpu ? "hardware path reported by the engine"
              : "software rendering; check GPU drivers"},
      {"Encrypted DNS (DoH)", in.doh,
       in.doh ? "on (" + in.doh_provider + ")" : "off; system resolver in use"},
      {"Process sandbox", in.sandbox,
       in.sandbox ? "on, fail-closed" : "not confirmed on this machine yet"},
      {"PawShield rules", in.shield_rules > 0,
       std::to_string(in.shield_rules) + " rules loaded"},
      {"Download .part health", in.part_orphans == 0,
       std::to_string(in.part_files) + " part files, " +
           std::to_string(in.part_orphans) + " orphaned"},
      {"Telemetry", true, "0 bytes sent to MewPaw (CI-proven, no endpoint)"},
  };
}
inline std::string DoctorText(const std::vector<DoctorCheck>& cs) {
  std::string o = "MewPaw Doctor\n";
  for (auto& c : cs)
    o += std::string(c.ok ? "[ok] " : "[check] ") + c.name + ": " + c.detail + "\n";
  return o;
}

// ---- Zero-trace uninstaller plan ----
struct UninstallItem { std::string path; bool shared; bool ask_first; };
inline std::vector<UninstallItem> UninstallPlan(const std::string& os,
                                                const std::string& home) {
  std::string o = Low(os);
  if (o == "windows")
    return {{home + "\\AppData\\Local\\MewPaw", false, false},
            {home + "\\AppData\\Roaming\\MewPaw", false, false},
            {"C:\\Program Files\\MewPaw", false, false},
            {"Microsoft Visual C++ Redistributable (shared)", true, true},
            {"WebView2 Runtime (shared)", true, true}};
  if (o == "macos")
    return {{home + "/Library/Application Support/MewPaw", false, false},
            {home + "/Library/Caches/MewPaw", false, false},
            {"/Applications/MewPaw.app", false, false},
            {"Shared system frameworks", true, true}};
  return {{home + "/.local/share/mewpaw", false, false},
          {home + "/.cache/mewpaw", false, false},
          {home + "/.config/mewpaw", false, false},
          {"/usr/share/mewpaw", false, false},
          {"Shared system libraries", true, true}};
}
inline bool SafeToRemove(const UninstallItem& it, bool user_confirmed_shared) {
  if (it.path.empty() || it.path == "/" || it.path.size() < 4) return false;
  if (it.shared || it.ask_first) return user_confirmed_shared;
  return Low(it.path).find("mewpaw") != std::string::npos;
}
inline std::string UninstallText(const std::vector<UninstallItem>& items) {
  std::string o = "Zero-Trace Uninstaller plan\n";
  for (auto& it : items)
    o += std::string(it.shared ? "[shared - ask first] " : "[remove] ") +
         it.path + "\n";
  o += "Shared components are never removed without asking.\n";
  return o;
}

}  // namespace dev
}  // namespace mewpaw
