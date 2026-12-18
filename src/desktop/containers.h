// MewPaw containers + shred: named isolated identities. Each
// container is its own request context with its own on-disk profile
// (cookies, storage, cache, HSTS), so a site signed in inside Work
// is signed out inside Personal. Private tabs stay separate
// (memory-only, never a container). Shred wipes one site, one
// container, or everything (New Identity).
//
// Research comparison (2026-12-18): per-container request contexts
// (engine-native isolation, no dependency - chosen) vs separate
// processes/profiles per identity (heavy, window sprawl - rejected)
// vs cookie-only partitioning (storage/cache still shared, leaks
// identity - rejected). Colours are keys, not hex: the shell maps
// each key per theme so containers recolour with Midnight/Cloud/
// Electric Violet like the icon pack.
#pragma once
#include <algorithm>
#include <cctype>
#include <cstdint>
#include <map>
#include <string>
#include <vector>

namespace mewpaw {

inline std::string ContLow(std::string s) {
  for (auto& c : s) c = (char)std::tolower((unsigned char)c);
  return s;
}
inline std::string ContEsc(const std::string& s) {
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
inline std::string ContUnesc(const std::string& s) {
  std::string o;
  for (size_t i = 0; i < s.size(); i++) {
    if (s[i] == '\\' && i + 1 < s.size()) {
      i++;
      o += s[i] == 't' ? '\t' : s[i] == 'n' ? '\n' : s[i] == 'r' ? '\r' : s[i];
    } else o += s[i];
  }
  return o;
}
// Host from a URL or bare host; strips userinfo/port/path.
inline std::string ContHost(const std::string& url) {
  size_t p = url.find("://");
  std::string rest = p == std::string::npos ? url : url.substr(p + 3);
  size_t at = rest.rfind('@');
  size_t slash = rest.find('/');
  if (at != std::string::npos &&
      (slash == std::string::npos || at < slash))
    rest = rest.substr(at + 1);
  size_t end = rest.find_first_of("/?#:");
  std::string host = ContLow(rest.substr(0, end));
  while (!host.empty() && host.back() == '.') host.pop_back();
  return host;
}
// True when `host` is `site` or a subdomain of it.
inline bool HostInSite(const std::string& host, const std::string& site) {
  if (host.empty() || site.empty()) return false;
  if (host == site) return true;
  return host.size() > site.size() &&
         host.compare(host.size() - site.size(), site.size(), site) == 0 &&
         host[host.size() - site.size() - 1] == '.';
}
// Parent domains of a host, longest first, stopping before a bare
// TLD: login.bank.example -> login.bank.example, bank.example.
inline std::vector<std::string> ParentDomains(const std::string& host) {
  std::vector<std::string> out;
  std::string h = ContHost(host);
  while (true) {
    size_t dots = 0;
    for (char c : h) if (c == '.') dots++;
    if (dots < 1) break;
    out.push_back(h);
    size_t dot = h.find('.');
    if (dot == std::string::npos) break;
    h = h.substr(dot + 1);
  }
  return out;
}

struct ContainerDef {
  std::string id, name, color, icon;
};

inline bool ValidContainerColor(const std::string& c) {
  static const char* k[] = {"violet", "blue", "green", "amber",
                            "rose",   "teal", "slate", "orange"};
  for (auto* x : k) if (c == x) return true;
  return false;
}
inline bool ValidContainerIcon(const std::string& i) {
  static const char* k[] = {"paw",   "briefcase", "shield", "cart",
                            "globe", "star",      "key",    "eye"};
  for (auto* x : k) if (i == x) return true;
  return false;
}
// Ids become directory names: strict slug, never a path.
inline bool ValidContainerId(const std::string& id) {
  if (id.empty() || id.size() > 40) return false;
  for (char c : id)
    if (!(std::islower((unsigned char)c) || std::isdigit((unsigned char)c) ||
          c == '-'))
      return false;
  return id.front() != '-' && id.back() != '-';
}
inline std::string ContainerSlug(const std::string& name) {
  std::string o;
  for (char c : ContLow(name)) {
    if (std::islower((unsigned char)c) || std::isdigit((unsigned char)c))
      o += c;
    else if (!o.empty() && o.back() != '-')
      o += '-';
  }
  while (!o.empty() && o.back() == '-') o.pop_back();
  if (o.size() > 40) o.resize(40);
  while (!o.empty() && o.back() == '-') o.pop_back();
  return o;
}

class ContainerStore {
 public:
  std::vector<ContainerDef> defs;
  std::map<std::string, std::string> sites;  // host -> container id

  ContainerStore() { ResetDefaults(); }
  void ResetDefaults() {
    defs = {{"personal", "Personal", "violet", "paw"},
            {"work", "Work", "blue", "briefcase"},
            {"banking", "Banking", "green", "shield"},
            {"shopping", "Shopping", "amber", "cart"}};
    sites.clear();
  }
  const ContainerDef* Find(const std::string& id) const {
    for (auto& d : defs) if (d.id == id) return &d;
    return nullptr;
  }
  // Returns the new id, or "" when refused (empty/duplicate name,
  // bad colour/icon, too many containers).
  std::string Add(const std::string& name, const std::string& color,
                  const std::string& icon) {
    if (defs.size() >= 12) return "";
    std::string clean;
    for (char c : name)
      if ((unsigned char)c >= 32 && c != '\t') clean += c;
    if (clean.empty() || clean.size() > 40) return "";
    if (!ValidContainerColor(color) || !ValidContainerIcon(icon))
      return "";
    std::string id = ContainerSlug(clean);
    if (!ValidContainerId(id)) return "";
    for (auto& d : defs)
      if (d.id == id || ContLow(d.name) == ContLow(clean)) return "";
    defs.push_back({id, clean, color, icon});
    return id;
  }
  // Personal can never be deleted (it is the default identity).
  bool Remove(const std::string& id) {
    if (id == "personal" || !Find(id)) return false;
    defs.erase(std::remove_if(defs.begin(), defs.end(),
                              [&](const ContainerDef& d) {
                                return d.id == id;
                              }),
               defs.end());
    for (auto it = sites.begin(); it != sites.end();)
      if (it->second == id) it = sites.erase(it);
      else ++it;
    return true;
  }
  bool Assign(const std::string& host, const std::string& id) {
    std::string h = ContHost(host);
    if (h.empty() || h.find('.') == std::string::npos || !Find(id))
      return false;
    if (id == "personal") sites.erase(h);
    else sites[h] = id;
    return true;
  }
  void Unassign(const std::string& host) { sites.erase(ContHost(host)); }
  // Assigned container for a host: exact, then parent domains.
  std::string ForHost(const std::string& host) const {
    for (auto& d : ParentDomains(host)) {
      auto it = sites.find(d);
      if (it != sites.end() && Find(it->second)) return it->second;
    }
    return "personal";
  }
  std::string Serialize() const {
    std::string out = "MEWPAW-CONTAINERS-1\n";
    for (auto& d : defs)
      out += "C\t" + d.id + "\t" + ContEsc(d.name) + "\t" + d.color +
             "\t" + d.icon + "\n";
    for (auto& kv : sites)
      out += "S\t" + kv.first + "\t" + kv.second + "\n";
    return out;
  }
  bool Parse(const std::string& text) {
    if (text.rfind("MEWPAW-CONTAINERS-1\n", 0) != 0) return false;
    std::vector<ContainerDef> nd;
    std::map<std::string, std::string> ns;
    size_t pos = 20;
    while (pos < text.size()) {
      size_t nl = text.find('\n', pos);
      std::string line = text.substr(
          pos, nl == std::string::npos ? std::string::npos : nl - pos);
      pos = nl == std::string::npos ? text.size() : nl + 1;
      if (line.empty()) continue;
      std::vector<std::string> f;
      size_t p = 0;
      while (true) {
        size_t t = line.find('\t', p);
        f.push_back(ContUnesc(line.substr(
            p, t == std::string::npos ? std::string::npos : t - p)));
        if (t == std::string::npos) break;
        p = t + 1;
      }
      if (f[0] == "C" && f.size() >= 5 && ValidContainerId(f[1]) &&
          ValidContainerColor(f[3]) && ValidContainerIcon(f[4]) &&
          nd.size() < 12) {
        bool dup = false;
        for (auto& d : nd) if (d.id == f[1]) dup = true;
        if (!dup) nd.push_back({f[1], f[2], f[3], f[4]});
      } else if (f[0] == "S" && f.size() >= 3) {
        ns[ContHost(f[1])] = f[2];
      }
    }
    bool has_personal = false;
    for (auto& d : nd) if (d.id == "personal") has_personal = true;
    if (!has_personal)
      nd.insert(nd.begin(), {"personal", "Personal", "violet", "paw"});
    defs = nd;
    sites.clear();
    for (auto& kv : ns)
      if (Find(kv.second) && kv.second != "personal" &&
          kv.first.find('.') != std::string::npos)
        sites[kv.first] = kv.second;
    return true;
  }
};

}  // namespace mewpaw
