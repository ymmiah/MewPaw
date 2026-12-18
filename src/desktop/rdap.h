// Live domain-age lookup via RDAP (pure, testable parts).
//
// Privacy contract:
//  - Only the registrable domain is ever sent (never the page URL,
//    path, query, subdomain or anything about the user).
//  - The query goes to the registry bootstrap redirector, which
//    forwards to the authoritative registry for that TLD - the same
//    registry the domain itself is delegated from.
//  - Results are cached on disk (7 days known / 1 day unknown) so
//    repeat visits make no query at all.
//  - Unknown stays unknown: no date is ever invented. A TLD with no
//    RDAP service, a network failure or a redacted record all yield
//    age -1, labelled "unknown" in the UI.
//  - Users can turn it off (rdap=off in settings); then no query.
#pragma once
#include <cstdint>
#include <map>
#include <string>
#include <vector>
#include "antiphishing.h"

namespace mewpaw {
// Days since civil epoch (Howard Hinnant's algorithm), for ISO dates.
inline int64_t DaysFromCivil(int y, unsigned m, unsigned d) {
  y -= m <= 2;
  const int era = (y >= 0 ? y : y - 399) / 400;
  const unsigned yoe = (unsigned)(y - era * 400);
  const unsigned doy = (153 * (m + (m > 2 ? -3 : 9)) + 2) / 5 + d - 1;
  const unsigned doe = yoe * 365 + yoe / 4 - yoe / 100 + doy;
  return (int64_t)era * 146097 + (int64_t)doe - 719468;
}
// Parse "1995-08-14T04:00:00Z" -> epoch days, or -1.
inline int64_t ParseIsoDateDays(const std::string& s) {
  if (s.size() < 10 || s[4] != '-' || s[7] != '-') return -1;
  auto num = [&](size_t at, size_t len) {
    int v = 0;
    for (size_t i = at; i < at + len; i++) {
      if (s[i] < '0' || s[i] > '9') return -1;
      v = v * 10 + (s[i] - '0');
    }
    return v;
  };
  int y = num(0, 4), m = num(5, 2), d = num(8, 2);
  if (y < 1985 || y > 2100 || m < 1 || m > 12 || d < 1 || d > 31)
    return -1;
  return DaysFromCivil(y, (unsigned)m, (unsigned)d);
}
// Extract the registration event date from an RDAP JSON body.
// Deliberately a narrow scan, not a general JSON parser: find an
// eventAction of "registration" and its neighbouring eventDate.
inline int64_t RdapRegistrationDays(const std::string& json) {
  size_t pos = 0;
  while (true) {
    auto a = json.find("\"eventAction\"", pos);
    if (a == std::string::npos) return -1;
    auto colon = json.find(':', a);
    if (colon == std::string::npos) return -1;
    auto q1 = json.find('"', colon);
    auto q2 = q1 == std::string::npos ? q1 : json.find('"', q1 + 1);
    if (q2 == std::string::npos) return -1;
    std::string action = FLow(json.substr(q1 + 1, q2 - q1 - 1));
    if (action == "registration") {
      // eventDate may come before or after eventAction in the object.
      // Take the eventDate nearest this action, so a neighbouring
      // expiration event can never be mistaken for registration.
      size_t best = std::string::npos, scan = 0;
      while (true) {
        auto d = json.find("\"eventDate\"", scan);
        if (d == std::string::npos) break;
        size_t dist = d > a ? d - a : a - d;
        if (dist < 300 &&
            (best == std::string::npos ||
             dist < (best > a ? best - a : a - best)))
          best = d;
        scan = d + 1;
      }
      if (best == std::string::npos) return -1;
      auto c2 = json.find(':', best);
      auto dq1 = c2 == std::string::npos ? c2 : json.find('"', c2);
      auto dq2 = dq1 == std::string::npos ? dq1 : json.find('"', dq1 + 1);
      if (dq2 == std::string::npos) return -1;
      return ParseIsoDateDays(json.substr(dq1 + 1, dq2 - dq1 - 1));
    }
    pos = q2 + 1;
  }
}
inline bool RdapDomainValid(const std::string& reg) {
  if (reg.size() < 4 || reg.size() > 253) return false;
  if (reg.find('.') == std::string::npos) return false;
  for (char c : reg)
    if (!(isalnum((unsigned char)c) || c == '-' || c == '.'))
      return false;
  // No IP literals, no local/internal names: nothing to look up.
  if (reg.find_first_not_of("0123456789.") == std::string::npos)
    return false;
  for (const char* suffix : {".local", ".internal", ".lan", ".home",
                             ".example", ".test", ".invalid"})
    if (reg.size() > std::string(suffix).size() &&
        reg.compare(reg.size() - std::string(suffix).size(),
                    std::string::npos, suffix) == 0)
      return false;
  return true;
}
// The only thing that leaves the machine: the registrable domain.
inline std::string RdapUrl(const std::string& registrable) {
  if (!RdapDomainValid(registrable)) return "";
  return "https://rdap.org/domain/" + registrable;
}
struct DomainAge {
  int age_days = -1;          // -1 = unknown, never faked
  std::string level = "unknown";  // red | amber | watch | ok | unknown
  std::string label;          // plain-English, for the sidebar
};
inline DomainAge AgeFromRegistration(int64_t reg_days, int64_t now_days) {
  DomainAge a;
  if (reg_days < 0 || now_days < reg_days) {
    a.label = "Domain age: unknown (registry gave no date)";
    return a;
  }
  a.age_days = (int)(now_days - reg_days);
  if (a.age_days < 7) a.level = "red";
  else if (a.age_days < 30) a.level = "amber";
  else if (a.age_days < 90) a.level = "watch";
  else a.level = "ok";
  a.label = "Domain age: " + std::to_string(a.age_days) +
            " day(s) (live registry lookup)";
  if (a.level == "red")
    a.label += " - registered this week, be very careful";
  else if (a.level == "amber")
    a.label += " - registered this month, be careful";
  return a;
}
// On-disk cache: "domain age_days fetched_epoch" per line.
struct RdapCache {
  struct Entry { int age_days; int64_t fetched; };
  std::map<std::string, Entry> entries;
  static int64_t Ttl(int age_days) {
    return age_days >= 0 ? 7 * 86400 : 86400;
  }
  bool Get(const std::string& reg, int64_t now, int* age_days) const {
    auto it = entries.find(reg);
    if (it == entries.end()) return false;
    if (now - it->second.fetched > Ttl(it->second.age_days))
      return false;
    *age_days = it->second.age_days;
    return true;
  }
  void Put(const std::string& reg, int age_days, int64_t now) {
    if (RdapDomainValid(reg)) entries[reg] = {age_days, now};
  }
  std::string Serialize() const {
    std::string out;
    for (auto& [d, e] : entries)
      out += d + " " + std::to_string(e.age_days) + " " +
             std::to_string((long long)e.fetched) + "\n";
    return out;
  }
  void Parse(const std::string& text) {
    entries.clear();
    size_t pos = 0;
    while (pos < text.size()) {
      size_t nl = text.find('\n', pos);
      std::string line = text.substr(
          pos, nl == std::string::npos ? std::string::npos : nl - pos);
      pos = nl == std::string::npos ? text.size() : nl + 1;
      auto s1 = line.find(' '), s2 = line.rfind(' ');
      if (s1 == std::string::npos || s2 == s1) continue;
      std::string d = line.substr(0, s1);
      if (!RdapDomainValid(d)) continue;
      try {
        entries[d] = {std::stoi(line.substr(s1 + 1, s2 - s1 - 1)),
                      (int64_t)std::stoll(line.substr(s2 + 1))};
      } catch (...) { /* skip malformed line */ }
    }
  }
};
}  // namespace mewpaw
