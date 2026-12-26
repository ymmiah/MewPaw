// PawShield anti-phishing checks (pure, testable). Port of the shell
// engine in app/js/antiphishing.js. Domain age is an input from the
// live RDAP lookup (rdap.h): -1 means unknown and is labelled as
// unknown - an age is never invented.
#pragma once
#include <algorithm>
#include <cstdint>
#include <iterator>
#include <map>
#include <string>
#include <utility>
#include <vector>
#include "filterlist.h"

namespace mewpaw {
struct PhishVerdict {
  std::string host, registrable, verdict = "ok";  // ok | warn | block
  std::string brand, real_site, message;
  std::vector<std::string> findings;
  int age_days = -1;
};
inline std::string Registrable(const std::string& host) {
  std::vector<std::string> p;
  size_t pos = 0;
  while (pos <= host.size()) {
    size_t dot = host.find('.', pos);
    p.push_back(host.substr(pos, dot == std::string::npos
                                     ? std::string::npos : dot - pos));
    if (dot == std::string::npos) break;
    pos = dot + 1;
  }
  if (p.size() <= 2) return host;
  const std::string& second = p[p.size() - 2];
  const std::string& last = p.back();
  if (second.size() <= 3 &&
      (last == "uk" || last == "au" || last == "nz" || last == "jp" ||
       last == "br" || last == "in" || last == "za"))
    return p[p.size()-3] + "." + second + "." + last;
  return second + "." + last;
}
inline std::string VisualFold(std::string s) {
  auto rep = [&](const std::string& a, const std::string& b) {
    size_t i = 0;
    while ((i = s.find(a, i)) != std::string::npos) {
      s.replace(i, a.size(), b); i += b.size();
    }
  };
  rep("rn", "m"); rep("vv", "w"); rep("1", "l"); rep("0", "o");
  rep("|", "l"); rep("5", "s"); rep("3", "e");
  return s;
}
inline int EditDistance(const std::string& a, const std::string& b) {
  std::vector<std::vector<int>> d(a.size() + 1,
                                  std::vector<int>(b.size() + 1));
  for (size_t i = 0; i <= a.size(); i++) d[i][0] = (int)i;
  for (size_t j = 0; j <= b.size(); j++) d[0][j] = (int)j;
  for (size_t i = 1; i <= a.size(); i++)
    for (size_t j = 1; j <= b.size(); j++)
      d[i][j] = std::min({d[i-1][j] + 1, d[i][j-1] + 1,
                          d[i-1][j-1] + (a[i-1] == b[j-1] ? 0 : 1)});
  return d[a.size()][b.size()];
}
inline PhishVerdict CheckPhishing(const std::string& url, int age_days = -1) {
  // Protected login brands: functional security data.
  static const std::map<std::string, std::string> brands = {
      {"microsoft", "microsoft.com"}, {"google", "google.com"},
      {"facebook", "facebook.com"}, {"instagram", "instagram.com"},
      {"whatsapp", "whatsapp.com"}, {"apple", "apple.com"},
      {"amazon", "amazon.com"}, {"paypal", "paypal.com"},
      {"netflix", "netflix.com"}, {"mewlith", "mewlith.com"}};
  // Explicit vector type: nested braced init for map<string, vector>
  // is a known MSVC weak spot, so spell it out.
  using StrVec = std::vector<std::string>;
  static const std::map<std::string, StrVec> allowed = {
      {"microsoft", StrVec{"microsoft.com","live.com","outlook.com","office.com",
                     "microsoftonline.com","windows.com","xbox.com","github.com"}},
      {"google", StrVec{"google.com","youtube.com","gmail.com","google.co.uk"}},
      {"facebook", StrVec{"facebook.com","fb.com","meta.com","messenger.com"}},
      {"instagram", StrVec{"instagram.com"}},
      {"whatsapp", StrVec{"whatsapp.com","wa.me"}},
      {"apple", StrVec{"apple.com","icloud.com"}},
      {"amazon", StrVec{"amazon.com","amazon.co.uk","amazon.de"}},
      {"paypal", StrVec{"paypal.com","paypal.co.uk"}},
      {"netflix", StrVec{"netflix.com"}},
      {"mewlith", StrVec{"mewlith.com"}}};
  static const std::vector<std::string> combo = {
      "login","signin","sign-in","secure","verify","support","account",
      "update","auth","help","official","online","web","app","id"};
  PhishVerdict v;
  v.host = FHost(url);
  if (v.host.empty()) return v;
  v.registrable = Registrable(v.host);
  std::string name = v.registrable.substr(0, v.registrable.find('.'));
  std::string ext = v.registrable.substr(v.registrable.find('.') + 1);
  bool severe = false;
  // Userinfo spoof: https://microsoft.com@evil.example/ - the real
  // host is after '@'. Any userinfo on a login-looking URL is blocked.
  {
    auto p = url.find("://");
    std::string auth = p == std::string::npos ? "" : url.substr(p + 3);
    auth = auth.substr(0, auth.find_first_of("/?#"));
    if (auth.find('@') != std::string::npos) {
      v.findings.push_back("userinfo-spoof");
      severe = true;
    }
  }
  // Subdomain spoof: microsoft.com.evil.example, login.microsoft
  // .evil.example - brand labels under someone else's registrable
  // domain. The registrable domain decides who you are talking to.
  if (v.host != v.registrable) {
    std::string sub = v.host.substr(0, v.host.size() - v.registrable.size() - 1);
    for (auto& [brand, real] : brands) {
      bool own = false;
      for (auto& a : allowed.at(brand)) if (v.registrable == a) own = true;
      if (own) continue;
      std::string folded_sub = VisualFold(sub);
      if (folded_sub == brand || folded_sub == real ||
          folded_sub.rfind(brand + ".", 0) == 0 ||
          folded_sub.rfind(real + ".", 0) == 0 ||
          folded_sub.find("." + brand + ".") != std::string::npos ||
          folded_sub.find("." + real + ".") != std::string::npos ||
          (folded_sub.size() > brand.size() &&
           folded_sub.compare(folded_sub.size() - brand.size(),
                              brand.size(), brand) == 0 &&
           folded_sub[folded_sub.size() - brand.size() - 1] == '.')) {
        v.findings.push_back("subdomain-spoof");
        v.brand = brand; v.real_site = real; severe = true;
        break;
      }
    }
  }
  for (auto& [brand, real] : brands) {
    bool ok = false;
    for (auto& a : allowed.at(brand)) if (v.registrable == a) ok = true;
    if (ok || FHostMatch(v.host, real)) continue;
    std::string folded = VisualFold(name);
    std::string real_ext = real.substr(real.find('.') + 1);
    if (folded == brand && name != brand) {
      v.findings.push_back("visual-substitution");
      v.brand = brand; severe = true;
    } else if (name == brand && ext != real_ext) {
      v.findings.push_back("wrong-tld"); v.brand = brand;
    } else {
      bool is_combo = folded.rfind(brand + "-", 0) == 0 ||
                      (name.size() > brand.size() + 1 &&
                       folded.compare(folded.size() - brand.size() - 1,
                                    brand.size() + 1, "-" + brand) == 0);
      for (auto& w : combo)
        if (folded == brand + w || folded == w + brand) is_combo = true;
      if (is_combo) {
        v.findings.push_back("combosquat"); v.brand = brand; severe = true;
      } else if (folded.find(brand) != std::string::npos && name != brand) {
        v.findings.push_back("brand-embedded"); v.brand = brand;
      } else {
        int dist = EditDistance(name, brand);
        int limit = brand.size() >= 7 ? 2 : 1;
        if (dist > 0 && dist <= limit) {
          v.findings.push_back("typosquat"); v.brand = brand;
        }
      }
    }
    if (!v.brand.empty()) v.real_site = brands.at(v.brand);
  }
  if (v.host.find("xn--") != std::string::npos) {
    v.findings.push_back("punycode");
    if (!v.brand.empty()) severe = true;
  }
  v.age_days = age_days;
  // Live-age thresholds: red <7 days, amber <30 days. Age alone never
  // blocks a legitimate new site; age + brand lookalike does.
  if (v.age_days >= 0 && v.age_days < 7) {
    v.findings.push_back("domain-age-red");
    if (!v.brand.empty()) severe = true;
  } else if (v.age_days >= 0 && v.age_days < 30 && !v.brand.empty()) {
    v.findings.push_back("domain-age-amber");
  }
  if (v.findings.empty()) return v;
  v.verdict = severe ? "block" : "warn";
  v.message = !v.real_site.empty()
      ? "Careful - this looks like " + v.real_site + " but it is " +
            v.registrable + ". Do not enter your password here."
      : "Careful - " + v.registrable +
            " shows phishing signs. Do not enter your password here.";
  if (v.age_days >= 0 && v.age_days < 30)
    v.message += " This domain was registered " +
                 std::to_string(v.age_days) +
                 " day(s) ago (live registry lookup). Real brands "
                 "use old, well-known domains.";
  return v;
}

// D4: a Proceed click is honoured only against a native pending
// verdict for that exact tab + URL, proven by a single-use token.
// The interstitial page never supplies the target URL.
struct PhishPendingStore {
  struct Pending { std::string url, host, token; int64_t expires = 0; };
  std::map<int, Pending> pending;                       // browser_id
  std::map<std::pair<int, std::string>, int64_t> allowed;  // (browser_id,host)->expiry
  void Show(int bid, std::string url, std::string host,
            std::string token, int64_t now) {
    pending[bid] = {std::move(url), std::move(host), std::move(token), now + 600};
  }
  // Consumes the pending record on success, expiry, or token
  // mismatch (a forged guess kills the genuine prompt: fail closed).
  bool Consume(int bid, const std::string& token, int64_t now,
               std::string* url_out, std::string* host_out) {
    auto it = pending.find(bid);
    if (it == pending.end()) return false;
    Pending p = it->second;
    pending.erase(it);
    if (now > p.expires || p.token.empty() ||
        token.size() != p.token.size()) return false;
    unsigned char diff = 0;  // constant-time compare
    for (size_t i = 0; i < token.size(); i++)
      diff |= (unsigned char)(token[i] ^ p.token[i]);
    if (diff != 0) return false;
    if (url_out) *url_out = p.url;
    if (host_out) *host_out = p.host;
    return true;
  }
  void Grant(int bid, const std::string& host, int64_t now) {
    allowed[{bid, host}] = now + 900;  // 15 min, this tab only
  }
  bool Allowed(int bid, const std::string& host, int64_t now) const {
    auto it = allowed.find({bid, host});
    return it != allowed.end() && now <= it->second;
  }
  void ClearPending(int bid) { pending.erase(bid); }
  void EraseTab(int bid) {
    pending.erase(bid);
    for (auto it = allowed.begin(); it != allowed.end();)
      it = it->first.first == bid ? allowed.erase(it) : std::next(it);
  }
};
}  // namespace mewpaw
