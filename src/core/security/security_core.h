// MewPaw security core (PAW-05): pure, zero-dependency, shared logic
// for PSL-aware referrer trimming, private-address checks, per-tab
// shield isolation, site-permission decisions, HTTPS-Only fallback,
// encrypted-DNS providers and Chromium switch hardening. No CEF or
// OS headers here so every rule is unit-tested standalone and the
// same header can ship on desktop, Android and iOS.
#pragma once
#include <algorithm>
#include <cstdint>
#include <deque>
#include <map>
#include <set>
#include <string>
#include <utility>
#include <vector>

namespace mewpaw::sec {

inline std::string Low(std::string s) {
  for (auto& c : s) if (c >= 'A' && c <= 'Z') c += 32;
  return s;
}
inline std::vector<std::string> Split(const std::string& s, char sep) {
  std::vector<std::string> out;
  size_t p = 0;
  while (p <= s.size()) {
    size_t q = s.find(sep, p);
    out.push_back(s.substr(p, q == std::string::npos ? q : q - p));
    if (q == std::string::npos) break;
    p = q + 1;
  }
  return out;
}
inline std::string HostOfUrl(const std::string& url) {
  size_t p = url.find("://");
  std::string rest = p == std::string::npos ? url : url.substr(p + 3);
  size_t at = rest.rfind('@');
  size_t slash = rest.find_first_of("/?#");
  if (at != std::string::npos && (slash == std::string::npos || at < slash))
    rest = rest.substr(at + 1);
  if (!rest.empty() && rest[0] == '[') {
    size_t e = rest.find(']');
    return Low(e == std::string::npos ? rest : rest.substr(1, e - 1));
  }
  size_t end = rest.find_first_of(":/?#");
  std::string h = Low(rest.substr(0, end));
  while (!h.empty() && h.back() == '.') h.pop_back();
  return h;
}
inline std::string OriginOfUrl(const std::string& url) {
  size_t p = url.find("://");
  if (p == std::string::npos) return "";
  size_t end = url.find('/', p + 3);
  return url.substr(0, end) + "/";
}

// ---- Public-suffix-aware registrable domain (eTLD+1) ----
// Curated multi-label public suffixes (ICANN + common private
// suffixes). This is deliberately a bundled subset, not the full
// PSL download: it covers the suffixes where a naive two-label
// split leaks (co.uk, com.au, github.io, ...). Unknown suffixes
// fall back to the standard PSL "*" rule (rightmost label).
inline bool IsMultiLabelSuffix(const std::string& suffix) {
  static const std::set<std::string> kSuffixes = {
      "ac.uk","co.uk","gov.uk","ltd.uk","me.uk","net.uk","nhs.uk",
      "org.uk","plc.uk","police.uk","sch.uk",
      "asn.au","com.au","csiro.au","edu.au","gov.au","id.au","net.au","org.au",
      "ac.nz","co.nz","govt.nz","net.nz","org.nz","school.nz",
      "ac.jp","co.jp","go.jp","ne.jp","or.jp",
      "ac.kr","co.kr","go.kr","ne.kr","or.kr",
      "com.br","gov.br","net.br","org.br",
      "com.cn","gov.cn","net.cn","org.cn",
      "com.hk","gov.hk","net.hk","org.hk",
      "ac.in","co.in","firm.in","gov.in","net.in","org.in",
      "ac.id","co.id","go.id","or.id","sch.id",
      "com.mx","gob.mx","org.mx",
      "com.my","edu.my","gov.my","net.my","org.my",
      "com.ng","gov.ng","org.ng",
      "com.ph","gov.ph","net.ph","org.ph",
      "com.pk","gov.pk","net.pk","org.pk",
      "com.pl","net.pl","org.pl",
      "com.ru","net.ru","org.ru",
      "com.sg","edu.sg","gov.sg","net.sg","org.sg",
      "ac.th","co.th","go.th","in.th","net.th","or.th",
      "com.tr","gov.tr","net.tr","org.tr",
      "com.tw","edu.tw","gov.tw","net.tw","org.tw",
      "ac.za","co.za","gov.za","net.za","org.za",
      "com.ar","gob.ar","net.ar","org.ar",
      "com.co","gov.co","net.co","org.co",
      "com.eg","gov.eg","net.eg","org.eg",
      "com.pe","gob.pe","net.pe","org.pe",
      "com.tr","com.ua","net.ua","org.ua",
      "com.ve","gob.ve","net.ve","org.ve",
      "com.vn","edu.vn","gov.vn","net.vn","org.vn",
      "co.il","gov.il","net.il","org.il",
      "co.ke","go.ke","ne.ke","or.ke",
      "github.io","gitlab.io","githubusercontent.com","pages.dev",
      "workers.dev","vercel.app","netlify.app","herokuapp.com",
      "appspot.com","firebaseapp.com","web.app","blogspot.com",
      "wordpress.com","s3.amazonaws.com","azurewebsites.net",
      "cloudfront.net","fastly.net","akamaized.net","b-cdn.net",
      "r2.dev","trycloudflare.com","ngrok.io","ngrok-free.app",
      "duckdns.org","dyndns.org","no-ip.org","hopto.org"};
  return kSuffixes.count(suffix) > 0;
}
inline bool ParseIpv4(const std::string& host, uint32_t* out) {
  auto parts = Split(host, '.');
  if (parts.size() != 4) return false;
  uint32_t v = 0;
  for (auto& p : parts) {
    if (p.empty() || p.size() > 3) return false;
    if (p.size() > 1 && p[0] == '0') return false;  // no octal tricks
    int n = 0;
    for (char c : p) {
      if (c < '0' || c > '9') return false;
      n = n * 10 + (c - '0');
    }
    if (n > 255) return false;
    v = (v << 8) | (uint32_t)n;
  }
  if (out) *out = v;
  return true;
}
inline bool IsIpLiteral(const std::string& host) {
  uint32_t v;
  return ParseIpv4(host, &v) || host.find(':') != std::string::npos;
}
// Registrable domain: public suffix + one label. IP literals and
// single labels are their own registrable domain.
inline std::string RegistrableDomain(const std::string& raw_host) {
  std::string host = Low(raw_host);
  while (!host.empty() && host.back() == '.') host.pop_back();
  if (host.empty() || IsIpLiteral(host)) return host;
  auto labels = Split(host, '.');
  if (labels.size() <= 2) return host;
  std::string last2 = labels[labels.size() - 2] + "." + labels.back();
  if (IsMultiLabelSuffix(last2)) {
    if (labels.size() == 3) return host;
    return labels[labels.size() - 3] + "." + last2;
  }
  return last2;
}
inline bool SameSite(const std::string& a_host, const std::string& b_host) {
  if (a_host.empty() || b_host.empty()) return false;
  return RegistrableDomain(a_host) == RegistrableDomain(b_host);
}
// Cross-site referrer trimmed to origin; same-site unchanged.
// A referrer that is itself a public suffix (a.co.uk) is never
// treated as same-site with a sibling registrable domain.
inline std::string TrimReferrerPsl(const std::string& referer,
                                   const std::string& target_url) {
  if (referer.empty()) return referer;
  std::string rh = HostOfUrl(referer), th = HostOfUrl(target_url);
  if (!rh.empty() && SameSite(rh, th)) return referer;
  return OriginOfUrl(referer);
}

// ---- Private / local address check (exact CIDRs) ----
inline bool IsPrivateIpv4(uint32_t v) {
  uint32_t a = v >> 24, b = (v >> 16) & 0xff;
  if (a == 0 || a == 10 || a == 127) return true;          // this-host, RFC1918, loopback
  if (a == 172 && b >= 16 && b <= 31) return true;         // 172.16.0.0/12 exactly
  if (a == 192 && b == 168) return true;                   // RFC1918
  if (a == 169 && b == 254) return true;                   // link-local
  if (a == 100 && b >= 64 && b <= 127) return true;        // CGNAT 100.64/10
  if (a == 192 && b == 0) return true;                     // 192.0.0.0/24 + TEST-NET-1
  if (a == 198 && (b == 18 || b == 19)) return true;       // benchmarking
  if (a >= 224) return true;                               // multicast + reserved
  return false;
}
inline bool ParseHex16(const std::string& s, uint16_t* out) {
  if (s.empty() || s.size() > 4) return false;
  unsigned n = 0;
  for (char c : s) {
    int d;
    if (c >= '0' && c <= '9') d = c - '0';
    else if (c >= 'a' && c <= 'f') d = c - 'a' + 10;
    else return false;
    n = (n << 4) | (unsigned)d;
  }
  if (out) *out = (uint16_t)n;
  return true;
}
// IPv4-mapped IPv6 tail: dotted (::ffff:192.168.1.1) or hex
// (::ffff:c0a8:101 / ::ffff:c0a8:0101).
inline bool ParseV4MappedTail(const std::string& tail, uint32_t* out) {
  uint32_t m;
  if (ParseIpv4(tail, &m)) {
    if (out) *out = m;
    return true;
  }
  auto parts = Split(tail, ':');
  if (parts.size() != 2) return false;
  uint16_t hi = 0, lo = 0;
  if (!ParseHex16(parts[0], &hi) || !ParseHex16(parts[1], &lo)) return false;
  if (out) *out = ((uint32_t)hi << 16) | (uint32_t)lo;
  return true;
}
inline bool ExtractV4Mapped(const std::string& h, uint32_t* out) {
  if (h.rfind("::ffff:", 0) == 0) return ParseV4MappedTail(h.substr(7), out);
  // Expanded 0:0:0:0:0:ffff:... (hex groups or dotted IPv4 tail).
  size_t mark = h.rfind(":ffff:");
  if (mark == std::string::npos) {
    if (h.rfind("0:0:0:0:0:ffff:", 0) == 0) mark = 10;  // points at ":ffff:"
    else return false;
  }
  std::string prefix = h.substr(0, mark);
  if (prefix.empty()) return false;
  for (char c : prefix)
    if (c != '0' && c != ':') return false;
  return ParseV4MappedTail(h.substr(mark + 6), out);
}
inline bool IsLocalHostExact(const std::string& raw_host) {
  std::string host = Low(raw_host);
  while (!host.empty() && host.back() == '.') host.pop_back();
  if (host.empty()) return false;
  if (host == "localhost" ||
      (host.size() > 10 &&
       host.compare(host.size() - 10, 10, ".localhost") == 0))
    return true;
  if (host.size() > 6 && host.compare(host.size() - 6, 6, ".local") == 0)
    return true;  // mDNS
  if (host.size() > 9 &&
      host.compare(host.size() - 9, 9, ".internal") == 0)
    return true;
  // D6 phase 1: intranet suffixes a public page must not probe.
  // Suffix-exact only: example.lan.com / notlan.com stay public.
  for (const char* suffix :
       {".lan", ".home", ".corp", ".intranet", ".home.arpa"}) {
    size_t n = std::string(suffix).size();
    if (host.size() > n && host.compare(host.size() - n, n, suffix) == 0)
      return true;
  }
  // Single-label hostnames (http://nas/) are intranet names, never
  // public DNS names. All-numeric single labels are left to the IP
  // parsers (integer IPv4 forms are judged by IsPrivateHost).
  if (host.find('.') == std::string::npos &&
      host.find(':') == std::string::npos &&
      host.find_first_not_of("0123456789") != std::string::npos)
    return true;
  uint32_t v;
  if (ParseIpv4(host, &v)) return IsPrivateIpv4(v);
  if (host.find(':') != std::string::npos) {  // IPv6 literal
    std::string h = host;
    size_t zone = h.find('%');
    if (zone != std::string::npos) h = h.substr(0, zone);
    if (h == "::1" || h == "::") return true;
    uint32_t mapped;
    if (ExtractV4Mapped(h, &mapped)) return IsPrivateIpv4(mapped);
    // fe80::/10 link-local, fc00::/7 unique-local
    auto first = h.substr(0, h.find(':'));
    if (first.size() == 4) {
      int n = 0; bool hex = true;
      for (char c : first) {
        n <<= 4;
        if (c >= '0' && c <= '9') n += c - '0';
        else if (c >= 'a' && c <= 'f') n += c - 'a' + 10;
        else hex = false;
      }
      if (hex && ((n & 0xffc0) == 0xfe80 || (n & 0xfe00) == 0xfc00))
        return true;
    }
    if (h.rfind("fe8", 0) == 0 || h.rfind("fe9", 0) == 0 ||
        h.rfind("fea", 0) == 0 || h.rfind("feb", 0) == 0)
      return true;
    return false;
  }
  return false;
}

// ---- Per-tab shield / network isolation ----
// Counters, request log and main-frame headers live per browser
// (tab) and are erased with it: a private or container tab can
// never surface its requests in another tab's report.
struct NetEntry {
  std::string url, host, type;
  bool blocked = false;
  int status = 0;
};
struct TabNetState {
  std::vector<NetEntry> log;
  std::map<std::string, std::string> main_headers;
  int blocked = 0, allowed = 0;
  int analytics = 0, advertising = 0, thirdparty = 0;
  void Record(const NetEntry& e, const std::string& category) {
    if (log.size() > 300) log.erase(log.begin(), log.begin() + 100);
    log.push_back(e);
    if (e.blocked) {
      blocked++;
      if (category == "analytics") analytics++;
      else if (category == "advertising") advertising++;
      else thirdparty++;
    } else {
      allowed++;
    }
  }
  void SetStatus(const std::string& url, int status) {
    for (auto it = log.rbegin(); it != log.rend(); ++it)
      if (it->url == url && !it->status) { it->status = status; break; }
  }
};
struct TabNetStore {
  std::map<int, TabNetState> tabs;  // browser_id -> state
  TabNetState& For(int browser_id) { return tabs[browser_id]; }
  const TabNetState* Find(int browser_id) const {
    auto it = tabs.find(browser_id);
    return it == tabs.end() ? nullptr : &it->second;
  }
  void Erase(int browser_id) { tabs.erase(browser_id); }
  void KeepOnly(const std::set<int>& live_ids) {
    for (auto it = tabs.begin(); it != tabs.end();)
      if (!live_ids.count(it->first)) it = tabs.erase(it);
      else ++it;
  }
};

// ---- Site permissions: ask first, remember per origin+container ----
// Private tabs are ephemeral: decisions live in memory only and
// die with the tab store. Dangerous device APIs stay denied
// outright and never prompt.
enum class PermKind {
  Camera, Microphone, Geolocation, Notifications, Clipboard,
  DisplayCapture, Midi, IdleDetection, LocalFonts, MultipleDownloads,
  ProtectedMedia, ProtocolHandler, StorageAccess, WindowManagement,
  ArVr, Other, DangerousDevice
};
enum class PermDecision { Ask, Allow, Deny };
inline const char* PermKindName(PermKind k) {
  switch (k) {
    case PermKind::Camera: return "camera";
    case PermKind::Microphone: return "microphone";
    case PermKind::Geolocation: return "geolocation";
    case PermKind::Notifications: return "notifications";
    case PermKind::Clipboard: return "clipboard";
    case PermKind::DisplayCapture: return "display-capture";
    case PermKind::Midi: return "midi";
    case PermKind::IdleDetection: return "idle-detection";
    case PermKind::LocalFonts: return "local-fonts";
    case PermKind::MultipleDownloads: return "multiple-downloads";
    case PermKind::ProtectedMedia: return "protected-media";
    case PermKind::ProtocolHandler: return "protocol-handler";
    case PermKind::StorageAccess: return "storage-access";
    case PermKind::WindowManagement: return "window-management";
    case PermKind::ArVr: return "ar-vr";
    case PermKind::DangerousDevice: return "dangerous-device";
    default: return "other";
  }
}
inline bool PermKindFromName(const std::string& n, PermKind* out) {
  for (int i = 0; i <= (int)PermKind::DangerousDevice; i++) {
    auto k = (PermKind)i;
    if (n == PermKindName(k)) { *out = k; return true; }
  }
  return false;
}
inline bool PermPromptable(PermKind k) {
  return k != PermKind::DangerousDevice && k != PermKind::Other;
}
struct PermissionStore {
  // key: container \t origin \t kind  (origin = scheme://host[:port])
  std::map<std::string, PermDecision> saved;      // persisted
  std::map<std::string, PermDecision> ephemeral;  // private tabs
  static std::string Key(const std::string& container,
                         const std::string& origin, PermKind k) {
    return container + "\t" + Low(origin) + "\t" + PermKindName(k);
  }
  PermDecision Lookup(const std::string& container,
                      const std::string& origin, PermKind k,
                      bool is_private) const {
    if (!PermPromptable(k)) return PermDecision::Deny;
    const auto& m = is_private ? ephemeral : saved;
    auto it = m.find(Key(container, origin, k));
    return it == m.end() ? PermDecision::Ask : it->second;
  }
  // remember=false is Allow Once / Deny Once: nothing stored.
  void Decide(const std::string& container, const std::string& origin,
              PermKind k, PermDecision d, bool remember, bool is_private) {
    if (!remember || d == PermDecision::Ask) return;
    (is_private ? ephemeral : saved)[Key(container, origin, k)] = d;
  }
  void ForgetOrigin(const std::string& container,
                    const std::string& origin) {
    std::string prefix = container + "\t" + Low(origin) + "\t";
    for (auto* m : {&saved, &ephemeral})
      for (auto it = m->begin(); it != m->end();)
        if (it->first.rfind(prefix, 0) == 0) it = m->erase(it);
        else ++it;
  }
  std::string Serialise() const {  // saved only, never ephemeral
    std::string out;
    for (auto& [k, v] : saved)
      out += k + "\t" + (v == PermDecision::Allow ? "allow" : "deny") + "\n";
    return out;
  }
  void Parse(const std::string& text) {
    saved.clear();
    for (auto& line : Split(text, '\n')) {
      auto p = Split(line, '\t');
      if (p.size() != 4) continue;
      PermKind k;
      if (!PermKindFromName(p[2], &k) || !PermPromptable(k)) continue;
      if (p[3] != "allow" && p[3] != "deny") continue;
      saved[Key(p[0], p[1], k)] =
          p[3] == "allow" ? PermDecision::Allow : PermDecision::Deny;
    }
  }
};

// ---- Per-tab permission prompt queue (PAW-05) ----
// One visible prompt per tab, keyed by browser_id. Concurrent
// requests from the same or another tab are queued, never silently
// denied. Closing a tab or a CEF dismiss drops that tab's queue.
struct PendingPermPrompt {
  int browser_id = -1;
  uint64_t prompt_id = 0;
  uint64_t request_id = 0;
  std::string origin, label, container;
  std::vector<PermKind> kinds;
  bool is_private = false;
};
struct PermissionPromptQueue {
  std::map<int, std::deque<PendingPermPrompt>> by_tab;
  uint64_t next_request_id = 1;
  uint64_t Enqueue(PendingPermPrompt p) {
    p.request_id = next_request_id++;
    by_tab[p.browser_id].push_back(p);
    return p.request_id;
  }
  const PendingPermPrompt* FrontFor(int browser_id) const {
    auto it = by_tab.find(browser_id);
    if (it == by_tab.end() || it->second.empty()) return nullptr;
    return &it->second.front();
  }
  bool TakeFront(int browser_id, PendingPermPrompt* out) {
    auto it = by_tab.find(browser_id);
    if (it == by_tab.end() || it->second.empty()) return false;
    if (out) *out = it->second.front();
    it->second.pop_front();
    if (it->second.empty()) by_tab.erase(it);
    return true;
  }
  // Drop a withdrawn CEF prompt (navigation / engine cancel).
  bool Dismiss(int browser_id, uint64_t prompt_id, PendingPermPrompt* out) {
    auto it = by_tab.find(browser_id);
    if (it == by_tab.end()) return false;
    auto& q = it->second;
    for (auto qi = q.begin(); qi != q.end(); ++qi) {
      if (prompt_id != 0 && qi->prompt_id != prompt_id) continue;
      if (out) *out = *qi;
      q.erase(qi);
      if (q.empty()) by_tab.erase(it);
      return true;
    }
    return false;
  }
  std::vector<PendingPermPrompt> EraseTab(int browser_id) {
    std::vector<PendingPermPrompt> dropped;
    auto it = by_tab.find(browser_id);
    if (it == by_tab.end()) return dropped;
    dropped.assign(it->second.begin(), it->second.end());
    by_tab.erase(it);
    return dropped;
  }
};

// Per-tab HTTPS-only fallback and external-protocol prompts (PAW-14).
// Keyed by browser_id so concurrent tabs cannot overwrite or dismiss
// each other's interstitial. Closing or navigating a tab drops only
// that tab's prompt.
template <typename Prompt>
struct TabPromptStore {
  std::map<int, Prompt> by_tab;
  Prompt* For(int browser_id) {
    auto it = by_tab.find(browser_id);
    if (it == by_tab.end() || !it->second.active) return nullptr;
    return &it->second;
  }
  const Prompt* For(int browser_id) const {
    auto it = by_tab.find(browser_id);
    if (it == by_tab.end() || !it->second.active) return nullptr;
    return &it->second;
  }
  void Show(int browser_id, Prompt p) {
    p.active = true;
    p.browser_id = browser_id;
    by_tab[browser_id] = std::move(p);
  }
  void Clear(int browser_id) { by_tab.erase(browser_id); }
  void EraseTab(int browser_id) { Clear(browser_id); }
};

// ---- External protocol handlers ----
inline std::string SchemeOfUrl(const std::string& url) {
  size_t p = url.find(':');
  if (p == std::string::npos || p == 0) return "";
  return Low(url.substr(0, p));
}
inline bool IsInternalBrowseScheme(const std::string& scheme) {
  // file:// is never a generic internal browse scheme. Only the exact
  // bundled shell / allowlisted local pages may load, and that check
  // lives with the desktop shell (PAW-13 S2).
  return scheme == "http" || scheme == "https" ||
         scheme == "about" || scheme == "chrome-extension" ||
         scheme == "blob" || scheme == "mewpaw";
}
inline bool IsDangerousExternalScheme(const std::string& scheme) {
  static const std::set<std::string> kDanger = {
      "javascript", "data", "vbscript", "ms-msdt", "search-ms",
      "ms-officecmd", "shell", "jar", "view-source", "wyciwyg"};
  return kDanger.count(scheme) > 0;
}
enum class ExternalProtocolDecision { Internal, Confirm, Refuse };
inline ExternalProtocolDecision ClassifyNavigationScheme(
    const std::string& url) {
  std::string scheme = SchemeOfUrl(url);
  if (scheme.empty() || IsInternalBrowseScheme(scheme))
    return ExternalProtocolDecision::Internal;
  if (scheme == "file")
    return ExternalProtocolDecision::Refuse;
  if (IsDangerousExternalScheme(scheme))
    return ExternalProtocolDecision::Refuse;
  return ExternalProtocolDecision::Confirm;
}

// ---- HTTPS-Only with per-site HTTP fallback ----
// Upgrade stays the default. Only after an HTTPS load failure on
// a public host may the user allow HTTP for that exact host; the
// exception is remembered per container and never for local hosts
// (already exempt) or private tabs (session only).
struct HttpsFallbackStore {
  std::set<std::string> saved;      // container \t host
  std::set<std::string> ephemeral;  // private tabs
  static std::string Key(const std::string& c, const std::string& h) {
    return c + "\t" + Low(h);
  }
  bool Allowed(const std::string& container, const std::string& host,
               bool is_private) const {
    if (IsLocalHostExact(host)) return true;
    const auto& s = is_private ? ephemeral : saved;
    return s.count(Key(container, host)) > 0;
  }
  void Allow(const std::string& container, const std::string& host,
             bool is_private) {
    if (IsLocalHostExact(host)) return;
    (is_private ? ephemeral : saved).insert(Key(container, host));
  }
  std::string Serialise() const {
    std::string out;
    for (auto& k : saved) out += k + "\n";
    return out;
  }
  void Parse(const std::string& text) {
    saved.clear();
    for (auto& line : Split(text, '\n'))
      if (line.find('\t') != std::string::npos) saved.insert(line);
  }
};
inline bool HttpsFailureEligible(int error_code, const std::string& url) {
  // HTTPS connection failures where plain HTTP could succeed.
  // DNS failure (-105) and internet disconnected (-106) are not
  // HTTP-fallback cases: the host is unreachable either way.
  // TLS errors and aborts stay ineligible.
  // -7 timed out, -101 connection reset, -102 connection refused,
  // -104 connection failed, -118 connection timed out.
  if (url.rfind("https://", 0) != 0) return false;
  if (IsLocalHostExact(HostOfUrl(url))) return false;
  switch (error_code) {
    case -7: case -101: case -102: case -104: case -118:
      return true;
    default:
      return false;
  }
}

// ---- Encrypted DNS providers ----
struct DohProvider {
  std::string id, label, mode, templates;
};
// Chromium dns-over-https-mode values:
//   automatic — DoH with silent plaintext fallback (legacy default)
//   secure    — DoH only; no plaintext fallback (strict / secure)
//   off       — system resolver
inline std::string NormalizeDohMode(const std::string& mode) {
  std::string m = Low(mode);
  if (m == "strict" || m == "secure") return "secure";
  if (m == "off") return "off";
  return "automatic";
}
inline bool DohModeIsStrict(const std::string& mode) {
  return NormalizeDohMode(mode) == "secure";
}
inline std::vector<DohProvider> DohProviders() {
  return {
      {"cloudflare", "Cloudflare", "automatic",
       "https://cloudflare-dns.com/dns-query{?dns}"},
      {"quad9", "Quad9", "automatic",
       "https://dns.quad9.net/dns-query{?dns}"},
      {"nextdns", "NextDNS", "automatic",
       "https://dns.nextdns.io/dns-query{?dns}"},
      {"custom", "Custom", "automatic", ""},
      {"system", "System (no encrypted DNS)", "off", ""},
  };
}
inline bool ValidDohTemplate(const std::string& t) {
  if (t.rfind("https://", 0) != 0) return false;
  std::string host = HostOfUrl(t);
  if (host.empty() || IsLocalHostExact(host)) return false;
  if (t.find_first_of(" \t\r\n\"'<>") != std::string::npos) return false;
  return t.size() <= 512;
}
inline DohProvider ResolveDoh(const std::string& id,
                              const std::string& custom_template,
                              const std::string& mode_pref = "automatic") {
  for (auto& p : DohProviders())
    if (p.id == id) {
      if (p.id == "custom") {
        if (ValidDohTemplate(custom_template)) p.templates = custom_template;
        else { p.mode = "off"; p.templates = ""; }
      }
      if (p.mode != "off") p.mode = NormalizeDohMode(mode_pref);
      return p;
    }
  DohProvider fallback = DohProviders()[0];
  fallback.mode = NormalizeDohMode(mode_pref);
  return fallback;
}

// ---- Chromium switch hardening ----
// Switches that must never reach the engine from the command line,
// environment or a shortcut: remote control, sandbox escapes and
// certificate bypasses. Stripped in OnBeforeCommandLineProcessing.
inline std::vector<std::string> ForbiddenSwitches() {
  return {"remote-debugging-port", "remote-debugging-pipe",
          "remote-allow-origins", "remote-debugging-address",
          "no-sandbox", "disable-web-security",
          "allow-running-insecure-content", "ignore-certificate-errors",
          "ignore-certificate-errors-spki-list", "load-extension",
          "disable-site-isolation-trials", "single-process",
          "in-process-gpu", "disable-gpu-sandbox",
          "allow-insecure-localhost", "unsafely-treat-insecure-origin-as-secure",
          "enable-automation", "headless", "dump-dom",
          "virtual-time-budget", "run-all-compositor-stages-before-draw"};
}
inline bool IsForbiddenSwitch(const std::string& name) {
  std::string n = Low(name);
  while (!n.empty() && n[0] == '-') n.erase(n.begin());
  size_t eq = n.find('=');
  if (eq != std::string::npos) n = n.substr(0, eq);
  for (auto& f : ForbiddenSwitches()) if (n == f) return true;
  return false;
}
// Switches MewPaw always sets itself: telemetry/adware off,
// site isolation on, dangerous device APIs off, WebRTC local-IP
// hiding, Private Network Access enforcement.
inline std::vector<std::pair<std::string, std::string>> HardenedSwitches(
    bool hardened_jit) {
  std::vector<std::pair<std::string, std::string>> s = {
      {"site-per-process", ""},
      {"disable-features",
       "PrivacySandboxAdsAPIs,TopicsAPI,Fledge,AttributionReporting,"
       "InterestCohortAPI,MediaRouter,TranslateUI,OptimizationHints,"
       "AutofillServerCommunication,BackgroundSync"},
      {"disable-background-networking", ""},
      {"disable-component-update", ""},
      {"disable-domain-reliability", ""},
      {"disable-sync", ""},
      {"no-pings", ""},
      {"metrics-recording-only", ""},
      {"disable-breakpad", ""},
      {"force-webrtc-ip-handling-policy", "disable_non_proxied_udp"},
      {"enforce-webrtc-ip-permission-check", ""},
      {"block-insecure-private-network-requests", ""},
      {"enable-features",
       "PrivateNetworkAccessSendPreflights,"
       "PrivateNetworkAccessRespectPreflightResults"},
  };
  if (hardened_jit) s.push_back({"js-flags", "--jitless"});
  return s;
}
// CEF applies --js-flags on the browser-process command line at
// launch. There is no per-tab or per-request-context JIT switch, so
// Emerald Vault / Disposable Sandbox (private + agent) tabs inherit
// the process-wide flag. Enable via setting or --mewpaw-jitless.
inline bool WantJitless(bool setting_on, bool launch_flag) {
  return setting_on || launch_flag;
}

}  // namespace mewpaw::sec
