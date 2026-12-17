// PawShield core logic (pure, testable): filter-list blocking +
// per-site toggle. Rules come from the bundled starter list file,
// replaced by a hash-verified cached update when one is fetched.
#pragma once
#include <map>
#include <string>
#include <vector>
#include "filterlist.h"
namespace mewpaw {
inline std::string Lower(std::string s) { return FLow(s); }
inline std::string HostOf(const std::string& u) { return FHost(u); }
inline bool HostMatches(const std::string& host, const std::string& domain) {
  return FHostMatch(host, domain);
}
struct PawShield {
  FilterList filters;
  bool filters_loaded = false;
  std::string filter_source = "built-in starter domains";
  // Fallback if the bundled list file is missing (fresh checkout).
  std::vector<std::string> blocked_domains = {
      "doubleclick.net", "googlesyndication.com", "googleadservices.com",
      "ads.example.net", "tracker.example.net", "scorecardresearch.com",
      "quantserve.com", "amazon-adsystem.com", "taboola.com", "outbrain.com"};
  std::map<std::string, bool> site_tracking;  // host -> enabled (default true)
  int blocked_count = 0, allowed_count = 0;
  int analytics_count = 0, advertising_count = 0, thirdparty_count = 0;
  bool TrackingEnabledFor(const std::string& site) const {
    auto it = site_tracking.find(site);
    return it == site_tracking.end() || it->second;
  }
  void SetTracking(const std::string& site, bool on) {
    site_tracking[site] = on;
  }
  int LoadFilters(const std::string& text, const std::string& source) {
    int n = filters.LoadFromText(text);
    if (n > 0) { filters_loaded = true; filter_source = source; }
    return n;
  }
  bool ShouldBlock(const std::string& url, const std::string& top_site) {
    std::string host = HostOf(url);
    if (host.empty() || host == top_site || HostMatches(host, top_site)) {
      allowed_count++; return false;
    }
    if (!TrackingEnabledFor(top_site)) { allowed_count++; return false; }
    std::string category;
    if (filters_loaded) {
      category = filters.MatchCategory(url, top_site);
    } else {
      for (auto& d : blocked_domains)
        if (HostMatches(host, d)) {
          category = (d.find("scorecard") != std::string::npos ||
                      d.find("quantserve") != std::string::npos)
                         ? "analytics"
                     : (d.find("ads") != std::string::npos ||
                        d.find("doubleclick") != std::string::npos ||
                        d.find("taboola") != std::string::npos ||
                        d.find("outbrain") != std::string::npos)
                         ? "advertising"
                         : "third-party";
          break;
        }
    }
    if (category.empty()) { allowed_count++; return false; }
    blocked_count++;
    if (category == "analytics") analytics_count++;
    else if (category == "advertising") advertising_count++;
    else thirdparty_count++;
    return true;
  }
  std::vector<std::string> CosmeticSelectors(const std::string& host) const {
    if (!filters_loaded || !TrackingEnabledFor(host)) return {};
    return filters.CosmeticSelectors(host);
  }
};
inline std::string NormalizeUrl(std::string u) {
  while (!u.empty() && isspace((unsigned char)u.front())) u.erase(u.begin());
  while (!u.empty() && isspace((unsigned char)u.back())) u.pop_back();
  if (u.empty()) return "about:blank";
  if (u.find("://") == std::string::npos) {
    if (u.find('.') != std::string::npos &&
        u.find(' ') == std::string::npos)
      return "https://" + u;
    return "https://search.example/?q=" + u;
  }
  return u;
}
}  // namespace mewpaw
