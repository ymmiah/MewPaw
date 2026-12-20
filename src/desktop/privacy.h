// Navigation privacy (privacytests.org categories): tracking
// query-parameter stripping, HTTPS-first upgrade, referrer trim.
#pragma once
#include <string>
#include <vector>
#include "filterlist.h"
#include "../core/security/security_core.h"
namespace mewpaw {
inline bool IsTrackingParam(const std::string& raw) {
  std::string k = FLow(raw);
  static const char* kExact[] = {
      "fbclid", "gclid", "dclid", "gbraid", "wbraid", "msclkid",
      "mc_cid", "mc_eid", "igshid", "twclid", "ttclid", "li_fat_id",
      "yclid", "rbclid", "_hsenc", "_hsmi", "hsa_acc", "vero_id",
      "oly_anon_id", "oly_enc_id", "__s", "rb_clickid", "s_cid",
      "mkt_tok", "trk_contact", "trk_msg", "trk_module", "trk_sid",
      "gclsrc", "dclsrc", "gad_source", "gad_medium", "gad_campaign",
      "ef_id", "s_kwcid", "icid", "ncid", "cmpid", "os_ehash"};
  for (auto* e : kExact) if (k == e) return true;
  static const char* kPrefix[] = {"utm_", "pk_", "mtm_", "matomo_",
                                  "hsa_", "ga_", "_ga", "mc_"};
  for (auto* p : kPrefix) if (k.rfind(p, 0) == 0) return true;
  return false;
}
// Remove tracking parameters; keep everything else byte-identical.
inline std::string StripTrackingParams(const std::string& url) {
  size_t q = url.find('?');
  if (q == std::string::npos) return url;
  size_t hash = url.find('#', q);
  std::string query = url.substr(q + 1, hash == std::string::npos
                                            ? std::string::npos
                                            : hash - q - 1);
  std::string kept;
  size_t p = 0;
  while (p <= query.size()) {
    size_t amp = query.find('&', p);
    std::string item = query.substr(p, amp == std::string::npos
                                           ? std::string::npos : amp - p);
    std::string key = item.substr(0, item.find('='));
    if (!item.empty() && !IsTrackingParam(key)) {
      if (!kept.empty()) kept += "&";
      kept += item;
    }
    if (amp == std::string::npos) break;
    p = amp + 1;
  }
  std::string out = url.substr(0, q);
  if (!kept.empty()) out += "?" + kept;
  if (hash != std::string::npos) out += url.substr(hash);
  return out;
}
// Exact CIDR check (PAW-05): 172.16.0.0/12 only, proper IPv4/IPv6
// parsing. The old prefix check matched public hosts in that range.
inline bool IsLocalHost(const std::string& host) {
  return sec::IsLocalHostExact(host);
}
// HTTPS-first: upgrade public http navigations. Local/private and
// already-https URLs are returned unchanged.
inline std::string HttpsUpgrade(const std::string& url) {
  if (url.rfind("http://", 0) != 0) return url;
  if (IsLocalHost(FHost(url))) return url;
  return "https://" + url.substr(7);
}
inline std::string CleanNavigationUrl(const std::string& url) {
  return StripTrackingParams(HttpsUpgrade(url));
}
// HTTPS-Only with a user-approved per-site HTTP fallback (PAW-05):
// hosts the user allowed after an HTTPS failure stay on HTTP.
inline std::string CleanNavigationUrl(const std::string& url,
                                      bool http_fallback_allowed) {
  if (http_fallback_allowed && url.rfind("http://", 0) == 0)
    return StripTrackingParams(url);
  return CleanNavigationUrl(url);
}
// Cross-site referrer trimmed to origin; same-site unchanged.
// Same-site is PSL-aware (PAW-05): a.co.uk and b.co.uk, and
// alice.github.io and bob.github.io, are cross-site.
inline std::string TrimReferrer(const std::string& referer,
                                const std::string& target_url) {
  return sec::TrimReferrerPsl(referer, target_url);
}
}  // namespace mewpaw
