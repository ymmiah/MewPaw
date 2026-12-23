// MewPaw security round 2: pure, unit-tested guards.
// Deny-by-default helpers for agent navigation, private-address
// fetches, DOM-resolved consequential actions, vault lock policy.
#pragma once
#include <cctype>
#include <cstdint>
#include <string>
#include <vector>
#include "filterlist.h"
#include "../core/security/security_core.h"

namespace mewpaw {

// Authority part of a URL (between :// and first / ? #), lowercased.
inline std::string UrlAuthority(const std::string& url) {
  auto p = url.find("://");
  if (p == std::string::npos) return "";
  std::string rest = url.substr(p + 3);
  auto e = rest.find_first_of("/?#");
  return FLow(rest.substr(0, e));
}
// True if authority carries userinfo (brand@evil spoof): an '@'
// before the host. Real host is after the last '@'.
inline bool UrlHasUserinfo(const std::string& url) {
  return UrlAuthority(url).find('@') != std::string::npos;
}
inline std::string UrlRealHost(const std::string& url) {
  std::string a = UrlAuthority(url);
  auto at = a.find_last_of('@');
  if (at != std::string::npos) a = a.substr(at + 1);
  if (!a.empty() && a[0] == '[') {  // IPv6 literal
    auto e = a.find(']');
    return e == std::string::npos ? a : a.substr(1, e - 1);
  }
  auto colon = a.find(':');
  if (colon != std::string::npos) a = a.substr(0, colon);
  while (!a.empty() && a.back() == '.') a.pop_back();
  return a;
}

// Private / loopback / link-local / reserved literal addresses and
// local names. Hostnames that merely resolve privately (DNS
// rebinding) cannot be seen here; that residual is documented.
inline bool IsPrivateHost(const std::string& raw_host) {
  std::string h = FLow(raw_host);
  while (!h.empty() && h.back() == '.') h.pop_back();
  if (h == "localhost" ||
      (h.size() > 6 && h.compare(h.size() - 6, 6, ".local") == 0) ||
      (h.size() > 9 && h.compare(h.size() - 9, 9, ".internal") == 0) ||
      (h.size() > 9 && h.compare(h.size() - 9, 9, ".intranet") == 0) ||
      (h.size() > 5 && h.compare(h.size() - 5, 5, ".home") == 0) ||
      (h.size() > 4 && h.compare(h.size() - 4, 4, ".lan") == 0) ||
      (h.size() > 5 && h.compare(h.size() - 5, 5, ".corp") == 0))
    return true;
  // IPv6 literals (with or without brackets).
  std::string v6 = h;
  if (!v6.empty() && v6[0] == '[') v6 = v6.substr(1, v6.size() - 2);
  if (v6.find(':') != std::string::npos) {
    if (v6 == "::1" || v6 == "::") return true;
    auto starts = [&](const char* p) { return v6.rfind(p, 0) == 0; };
    if (starts("fe8") || starts("fe9") || starts("fea") || starts("feb"))
      return true;  // fe80::/10 link-local
    if (starts("fc") || starts("fd")) return true;  // fc00::/7 ULA
    if (starts("ff")) return true;                  // multicast
    if (starts("::ffff:")) return IsPrivateHost(v6.substr(7));
    if (starts("64:ff9b:")) return true;  // NAT64 embedding
    return false;
  }
  // IPv4 in dotted, integer, hex or octal forms.
  auto parse_num = [](const std::string& s, uint64_t* out) {
    if (s.empty()) return false;
    int base = 10; size_t i = 0;
    if (s.size() > 2 && s[0] == '0' && (s[1] == 'x' || s[1] == 'X')) {
      base = 16; i = 2;
    } else if (s.size() > 1 && s[0] == '0') base = 8;
    uint64_t v = 0;
    for (; i < s.size(); i++) {
      int d;
      if (s[i] >= '0' && s[i] <= '9') d = s[i] - '0';
      else if (s[i] >= 'a' && s[i] <= 'f') d = s[i] - 'a' + 10;
      else return false;
      if (d >= base) return false;
      v = v * (uint64_t)base + (uint64_t)d;
      if (v > 0xffffffffull) return false;
    }
    *out = v; return true;
  };
  std::vector<std::string> parts; size_t pos = 0;
  while (true) {
    auto dot = h.find('.', pos);
    parts.push_back(h.substr(pos, dot == std::string::npos
                                       ? std::string::npos : dot - pos));
    if (dot == std::string::npos) break;
    pos = dot + 1;
  }
  bool all_num = true;
  std::vector<uint64_t> nums;
  for (auto& p : parts) {
    uint64_t v = 0;
    if (!parse_num(p, &v)) { all_num = false; break; }
    nums.push_back(v);
  }
  if (!all_num) return false;  // ordinary hostname
  uint32_t ip = 0;
  if (nums.size() == 1) ip = (uint32_t)nums[0];
  else if (nums.size() == 2) {
    if (nums[0] > 255 || nums[1] > 0xffffff) return true;
    ip = ((uint32_t)nums[0] << 24) | (uint32_t)nums[1];
  } else if (nums.size() == 3) {
    if (nums[0] > 255 || nums[1] > 255 || nums[2] > 0xffff) return true;
    ip = ((uint32_t)nums[0] << 24) | ((uint32_t)nums[1] << 16) |
         (uint32_t)nums[2];
  } else if (nums.size() == 4) {
    for (auto v : nums) if (v > 255) return true;
    ip = ((uint32_t)nums[0] << 24) | ((uint32_t)nums[1] << 16) |
         ((uint32_t)nums[2] << 8) | (uint32_t)nums[3];
  } else return true;  // malformed numeric host: refuse
  uint32_t a = ip >> 24, b = (ip >> 16) & 255;
  if (a == 0 || a == 10 || a == 127) return true;
  if (a == 172 && b >= 16 && b <= 31) return true;
  if (a == 192 && b == 168) return true;
  if (a == 169 && b == 254) return true;          // link-local / metadata
  if (a == 100 && b >= 64 && b <= 127) return true;  // CGNAT
  if (a == 192 && b == 0) return true;
  if (a == 198 && (b == 18 || b == 19)) return true;  // benchmarking
  if (a >= 224) return true;                      // multicast/reserved
  return false;
}
inline bool UrlHostIsPrivate(const std::string& url) {
  return IsPrivateHost(UrlRealHost(url));
}

// D6 phase 1: union of both local-spelling judges. IsLocalHostExact
// knows intranet suffixes/single-label names; IsPrivateHost parses
// numeric IPv4 forms (2130706433, 0x7f000001, 0177.0.0.1) the exact
// judge refuses. Neither sees DNS answers: a public-looking name
// resolving privately (rebinding) is the documented residual,
// mitigated by Chromium Private Network Access, not closed here.
inline bool HostIsLocalSpelling(const std::string& h) {
  return sec::IsLocalHostExact(h) || IsPrivateHost(h);
}
// A public initiator may not reach a local-spelling target. No
// same-site exemption (app.example.com probing nas.example.com is
// still judged by spelling; that name is public-spelling, so the
// resolved-private case remains the phase-2 residual). Empty
// initiator (typed/bookmark/file:// start page) and local
// initiators (LAN/dev pages) are allowed: user intent wins.
inline bool PrivateNetworkBlocked(const std::string& initiator_host,
                                  const std::string& target_url) {
  std::string target = UrlRealHost(target_url);
  if (target.empty() || initiator_host.empty()) return false;
  if (HostIsLocalSpelling(initiator_host)) return false;
  return HostIsLocalSpelling(target);
}

// DOM-resolved consequential check: judged on what the element
// actually is (tag/type/label/form action), not what the model
// claimed. Used before any agent click/type executes.
inline bool DomLooksConsequential(const std::string& tag,
                                  const std::string& type,
                                  const std::string& label,
                                  const std::string& form_action,
                                  const std::string& autocomplete) {
  std::string t = FLow(type), l = FLow(label), ac = FLow(autocomplete);
  if (t == "password" || t == "file") return true;
  // <button> defaults to type=submit in the DOM even outside forms;
  // only treat submit as consequential for inputs or real forms.
  if ((t == "submit" || t == "image") &&
      (FLow(tag) == "input" || !form_action.empty()))
    return true;
  if (ac.find("cc-") != std::string::npos ||
      ac.find("one-time-code") != std::string::npos ||
      ac.find("current-password") != std::string::npos ||
      ac.find("new-password") != std::string::npos)
    return true;
  std::string h = l + " " + FLow(form_action) + " " + FLow(tag);
  static const char* kWords[] = {
      "pay", "checkout", "purchase", "buy", "order", "send", "submit",
      "delete", "remove", "upload", "transfer", "confirm", "password",
      "card", "cvv", "vault", "sign in", "log in", "login", "authorize",
      "authorise", "approve", "withdraw", "donate", "subscribe"};
  for (auto* w : kWords) if (h.find(w) != std::string::npos) return true;
  return false;
}

// Vault unlock rate limit + auto-lock policy (pure; caller persists
// failure count / lockout-until so restarts do not reset it).
inline int VaultLockoutSeconds(int consecutive_failures) {
  if (consecutive_failures < 3) return 0;
  int s = 30 << (consecutive_failures - 3);
  return s > 900 ? 900 : s;
}
inline bool VaultShouldAutoLock(int64_t unlocked_at, int64_t last_activity,
                                int64_t now) {
  const int64_t kIdle = 5 * 60;       // 5 minutes idle
  const int64_t kMax = 30 * 60;       // 30 minutes absolute
  if (unlocked_at <= 0) return false;
  return now - last_activity >= kIdle || now - unlocked_at >= kMax;
}

}  // namespace mewpaw
