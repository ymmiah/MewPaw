// PawShield filter-list engine (pure, testable).
// Supports the common subset of standard filter-list syntax:
//   ||domain^            domain-anchored network rule
//   ||domain/path*       domain + path pattern (* wildcard, ^ separator)
//   |https://...         URL-anchored pattern
//   @@||domain^          exception (allow) rule, wins over blocking
//   ##.selector          generic cosmetic rule
//   domain##.selector    site cosmetic rule; #@# is a cosmetic exception
//   ! comment            (also "! Category: analytics" section markers)
//   rule$third-party     options: third-party / ~third-party honoured,
//                        other options parsed and ignored for now
// Regex rules (/.../) are counted and skipped honestly, not faked.
#pragma once
#include <algorithm>
#include <cctype>
#include <cstdint>
#include <cstring>
#include <string>
#include <unordered_map>
#include <vector>

namespace mewpaw {
inline std::string FLow(std::string s) {
  for (char& c : s) c = (char)tolower((unsigned char)c);
  return s;
}
inline std::string FHost(const std::string& u) {
  // Real host only: userinfo (brand@evil spoof), port and brackets
  // stripped, trailing dot removed. Never trust the part before '@'.
  auto p = u.find("://");
  if (p == std::string::npos) return "";
  std::string a = u.substr(p + 3);
  auto e = a.find_first_of("/?#");
  a = FLow(a.substr(0, e));
  auto at = a.find_last_of('@');
  if (at != std::string::npos) a = a.substr(at + 1);
  if (!a.empty() && a[0] == '[') {
    auto b = a.find(']');
    return b == std::string::npos ? a : a.substr(1, b - 1);
  }
  auto colon = a.find(':');
  if (colon != std::string::npos) a = a.substr(0, colon);
  while (!a.empty() && a.back() == '.') a.pop_back();
  return a;
}
inline bool FHostMatch(const std::string& host, const std::string& domain) {
  return host == domain ||
         (host.size() > domain.size() &&
          host.compare(host.size() - domain.size(), domain.size(), domain) == 0 &&
          host[host.size() - domain.size() - 1] == '.');
}
inline std::string FPath(const std::string& u) {
  auto p = u.find("://");
  if (p == std::string::npos) return "/";
  auto s = u.find('/', p + 3);
  return s == std::string::npos ? "/" : FLow(u.substr(s));
}
// Wildcard match: * = any run, ^ = separator (non alnum/_/-/. or end).
inline bool WildMatch(const std::string& pat, const std::string& text) {
  size_t p = 0, t = 0, star_p = std::string::npos, star_t = 0;
  auto is_sep = [](char c) {
    return !(isalnum((unsigned char)c) || c == '_' || c == '-' || c == '.');
  };
  while (t < text.size()) {
    if (p < pat.size() && pat[p] == '*') { star_p = p++; star_t = t; }
    else if (p < pat.size() && pat[p] == '^' && is_sep(text[t])) { p++; t++; }
    else if (p < pat.size() && pat[p] == text[t]) { p++; t++; }
    else if (star_p != std::string::npos) { p = star_p + 1; t = ++star_t; }
    else return false;
  }
  while (p < pat.size() && (pat[p] == '*' || pat[p] == '^')) p++;
  return p == pat.size();
}

struct FilterRule {
  std::string domain;    // empty = any host (URL pattern rule)
  std::string pattern;   // path pattern or full-URL pattern
  std::string category;  // analytics / advertising / third-party
  bool exception = false;
  bool third_party_only = false;
  bool first_party_only = false;
};
struct CosmeticRule {
  std::vector<std::string> domains;  // empty = generic
  std::string selector;
  bool exception = false;
};
struct FilterList {
  std::vector<FilterRule> rules;
  std::vector<CosmeticRule> cosmetic;
  // Indexes built at load: 100k+ rules must not be scanned per
  // request. Domain rules keyed by registrable-ish rule domain;
  // a request checks its host and each parent suffix only.
  std::unordered_map<std::string, std::vector<int>> by_domain;
  std::vector<int> generic_rules;  // pattern rules with no domain
  std::unordered_map<std::string, std::vector<int>> cosmetic_by_domain;
  std::vector<int> cosmetic_generic;
  void BuildIndex() {
    by_domain.clear(); generic_rules.clear();
    cosmetic_by_domain.clear(); cosmetic_generic.clear();
    for (int i = 0; i < (int)rules.size(); i++) {
      if (rules[i].domain.empty()) generic_rules.push_back(i);
      else by_domain[rules[i].domain].push_back(i);
    }
    for (int i = 0; i < (int)cosmetic.size(); i++) {
      if (cosmetic[i].domains.empty()) cosmetic_generic.push_back(i);
      else for (auto& d : cosmetic[i].domains)
        cosmetic_by_domain[d].push_back(i);
    }
  }
  int skipped_regex = 0, skipped_other = 0;
  std::string version;  // from "! Version:" header if present

  void Clear() { *this = FilterList(); }
  int LoadFromText(const std::string& text) {
    Clear();
    std::string category = "third-party";
    size_t pos = 0;
    while (pos <= text.size()) {
      size_t nl = text.find('\n', pos);
      std::string line = text.substr(pos, nl == std::string::npos
                                              ? std::string::npos : nl - pos);
      pos = nl == std::string::npos ? text.size() + 1 : nl + 1;
      while (!line.empty() && (line.back() == '\r' || line.back() == ' '))
        line.pop_back();
      size_t b = line.find_first_not_of(" \t");
      if (b == std::string::npos) continue;
      line = line.substr(b);
      if (line[0] == '!' || line[0] == '[') {
        std::string low = FLow(line);
        auto c = low.find("category:");
        if (c != std::string::npos) {
          category = FLow(line.substr(c + 9));
          size_t s = category.find_first_not_of(" \t");
          if (s) category = category.substr(s);
        }
        auto v = low.find("version:");
        if (v != std::string::npos) {
          version = line.substr(v + 8);
          size_t s = version.find_first_not_of(" \t");
          if (s) version = version.substr(s);
        }
        continue;
      }
      // Cosmetic rules.
      auto hash = line.find("##");
      auto hash_ex = line.find("#@#");
      if (hash != std::string::npos || hash_ex != std::string::npos) {
        bool ex = hash_ex != std::string::npos &&
                  (hash == std::string::npos || hash_ex < hash);
        size_t at = ex ? hash_ex : hash;
        CosmeticRule cr;
        cr.exception = ex;
        cr.selector = line.substr(at + (ex ? 3 : 2));
        std::string doms = line.substr(0, at);
        size_t dpos = 0;
        while (dpos <= doms.size() && !doms.empty()) {
          size_t comma = doms.find(',', dpos);
          std::string d = doms.substr(dpos, comma == std::string::npos
                                                ? std::string::npos
                                                : comma - dpos);
          if (!d.empty() && d[0] != '~') cr.domains.push_back(FLow(d));
          if (comma == std::string::npos) break;
          dpos = comma + 1;
        }
        if (!cr.selector.empty()) cosmetic.push_back(cr);
        continue;
      }
      if (line.find("#$#") != std::string::npos ||
          line.find("#%#") != std::string::npos) { skipped_other++; continue; }
      FilterRule r;
      r.category = category;
      std::string body = line;
      if (body.rfind("@@", 0) == 0) { r.exception = true; body = body.substr(2); }
      // Options after last '$' (not inside a regex).
      auto dollar = body.rfind('$');
      if (dollar != std::string::npos && body[0] != '/') {
        std::string opts = FLow(body.substr(dollar + 1));
        if (opts.find("third-party") != std::string::npos &&
            opts.find("~third-party") == std::string::npos)
          r.third_party_only = true;
        if (opts.find("~third-party") != std::string::npos)
          r.first_party_only = true;
        body = body.substr(0, dollar);
      }
      if (!body.empty() && body[0] == '/') { skipped_regex++; continue; }
      if (body.rfind("||", 0) == 0) {
        std::string rest = FLow(body.substr(2));
        size_t cut = rest.find_first_of("/^*");
        r.domain = rest.substr(0, cut);
        r.pattern = cut == std::string::npos ? "" : rest.substr(cut);
        if (r.domain.empty()) { skipped_other++; continue; }
      } else if (!body.empty() && body[0] == '|') {
        r.pattern = FLow(body.substr(1));
      } else if (body.find("://") != std::string::npos) {
        r.pattern = FLow(body);
      } else {
        // Plain substring pattern (e.g. /ads/banner.js style without host).
        r.pattern = FLow(body);
      }
      rules.push_back(r);
    }
    BuildIndex();
    return (int)rules.size();
  }
  bool RuleMatches(const FilterRule& r, const std::string& url,
                   const std::string& host, const std::string& top) const {
    bool third = !top.empty() && !FHostMatch(host, top) && host != top;
    if (r.third_party_only && !third) return false;
    if (r.first_party_only && third) return false;
    if (!r.domain.empty()) {
      if (!FHostMatch(host, r.domain)) return false;
      if (r.pattern.empty() || r.pattern == "^") return true;
      if (r.pattern[0] == '^')
        return r.pattern.size() == 1 || WildMatch(r.pattern.substr(1), FPath(url)) ||
               WildMatch("*" + r.pattern.substr(1), FPath(url));
      return WildMatch(r.pattern, FPath(url)) ||
             WildMatch("*" + r.pattern, FPath(url));
    }
    return WildMatch("*" + r.pattern + "*", FLow(url));
  }
  // Returns category if blocked, "" if allowed. Exceptions win.
  std::string MatchCategory(const std::string& url,
                            const std::string& top) const {
    std::string host = FHost(url);
    std::string hit;
    auto consider = [&](const FilterRule& r) {
      if (!RuleMatches(r, url, host, top)) return false;
      if (r.exception) return true;  // exception wins outright
      if (hit.empty()) hit = r.category;
      return false;
    };
    // Host + parent suffixes only (ads.example.com -> example.com).
    std::string suffix = host;
    while (true) {
      auto it = by_domain.find(suffix);
      if (it != by_domain.end())
        for (int i : it->second) if (consider(rules[i])) return "";
      auto dot = suffix.find('.');
      if (dot == std::string::npos) break;
      suffix = suffix.substr(dot + 1);
      if (suffix.find('.') == std::string::npos) {
        auto it2 = by_domain.find(suffix);
        if (it2 != by_domain.end())
          for (int i : it2->second) if (consider(rules[i])) return "";
        break;
      }
    }
    for (int i : generic_rules) if (consider(rules[i])) return "";
    return hit;
  }
  std::vector<std::string> CosmeticSelectors(const std::string& host) const {
    std::vector<std::string> out, excluded;
    auto add = [&](int i) {
      auto& c = cosmetic[i];
      (c.exception ? excluded : out).push_back(c.selector);
    };
    for (int i : cosmetic_generic) add(i);
    std::string suffix = host;
    while (true) {
      auto it = cosmetic_by_domain.find(suffix);
      if (it != cosmetic_by_domain.end())
        for (int i : it->second) add(i);
      auto dot = suffix.find('.');
      if (dot == std::string::npos) break;
      suffix = suffix.substr(dot + 1);
    }
    out.erase(std::remove_if(out.begin(), out.end(), [&](const std::string& s) {
                return std::find(excluded.begin(), excluded.end(), s) !=
                       excluded.end();
              }), out.end());
    return out;
  }
};

// SHA-256 (own implementation) for filter-list update verification.
inline std::string Sha256Hex(const std::string& data) {
  static const uint32_t K[64] = {
    0x428a2f98,0x71374491,0xb5c0fbcf,0xe9b5dba5,0x3956c25b,0x59f111f1,0x923f82a4,0xab1c5ed5,
    0xd807aa98,0x12835b01,0x243185be,0x550c7dc3,0x72be5d74,0x80deb1fe,0x9bdc06a7,0xc19bf174,
    0xe49b69c1,0xefbe4786,0x0fc19dc6,0x240ca1cc,0x2de92c6f,0x4a7484aa,0x5cb0a9dc,0x76f988da,
    0x983e5152,0xa831c66d,0xb00327c8,0xbf597fc7,0xc6e00bf3,0xd5a79147,0x06ca6351,0x14292967,
    0x27b70a85,0x2e1b2138,0x4d2c6dfc,0x53380d13,0x650a7354,0x766a0abb,0x81c2c92e,0x92722c85,
    0xa2bfe8a1,0xa81a664b,0xc24b8b70,0xc76c51a3,0xd192e819,0xd6990624,0xf40e3585,0x106aa070,
    0x19a4c116,0x1e376c08,0x2748774c,0x34b0bcb5,0x391c0cb3,0x4ed8aa4a,0x5b9cca4f,0x682e6ff3,
    0x748f82ee,0x78a5636f,0x84c87814,0x8cc70208,0x90befffa,0xa4506ceb,0xbef9a3f7,0xc67178f2};
  uint32_t h[8] = {0x6a09e667,0xbb67ae85,0x3c6ef372,0xa54ff53a,
                   0x510e527f,0x9b05688c,0x1f83d9ab,0x5be0cd19};
  std::string msg = data;
  uint64_t bits = (uint64_t)data.size() * 8;
  msg += static_cast<char>(-128);  // 0x80 padding byte; -128 avoids MSVC C4310
  while (msg.size() % 64 != 56) msg += (char)0;
  for (int i = 7; i >= 0; i--) msg += (char)(bits >> (i * 8));
  auto rotr = [](uint32_t x, int n) { return (x >> n) | (x << (32 - n)); };
  for (size_t off = 0; off < msg.size(); off += 64) {
    uint32_t w[64];
    for (int i = 0; i < 16; i++)
      w[i] = ((uint32_t)(unsigned char)msg[off + i*4] << 24) |
             ((uint32_t)(unsigned char)msg[off + i*4 + 1] << 16) |
             ((uint32_t)(unsigned char)msg[off + i*4 + 2] << 8) |
             (uint32_t)(unsigned char)msg[off + i*4 + 3];
    for (int i = 16; i < 64; i++) {
      uint32_t s0 = rotr(w[i-15],7) ^ rotr(w[i-15],18) ^ (w[i-15] >> 3);
      uint32_t s1 = rotr(w[i-2],17) ^ rotr(w[i-2],19) ^ (w[i-2] >> 10);
      w[i] = w[i-16] + s0 + w[i-7] + s1;
    }
    uint32_t a=h[0],b=h[1],c=h[2],d=h[3],e=h[4],f=h[5],g=h[6],hh=h[7];
    for (int i = 0; i < 64; i++) {
      uint32_t S1 = rotr(e,6) ^ rotr(e,11) ^ rotr(e,25);
      uint32_t ch = (e & f) ^ (~e & g);
      uint32_t t1 = hh + S1 + ch + K[i] + w[i];
      uint32_t S0 = rotr(a,2) ^ rotr(a,13) ^ rotr(a,22);
      uint32_t mj = (a & b) ^ (a & c) ^ (b & c);
      uint32_t t2 = S0 + mj;
      hh=g; g=f; f=e; e=d+t1; d=c; c=b; b=a; a=t1+t2;
    }
    h[0]+=a;h[1]+=b;h[2]+=c;h[3]+=d;h[4]+=e;h[5]+=f;h[6]+=g;h[7]+=hh;
  }
  const char* hex = "0123456789abcdef";
  std::string out;
  for (int i = 0; i < 8; i++)
    for (int s = 28; s >= 0; s -= 4) out += hex[(h[i] >> s) & 15];
  return out;
}
}  // namespace mewpaw
