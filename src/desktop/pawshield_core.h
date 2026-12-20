// PawShield core logic (pure, testable): filter-list blocking +
// per-site toggle. Rules come from the bundled starter list file,
// replaced by a hash-verified cached update when one is fetched.
#pragma once
#include <map>
#include <string>
#include <vector>
#include "filterlist.h"
#include "search.h"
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
  // PAW-05: no global counters. Counts live per tab in
  // sec::TabNetState so private/container tabs never leak into
  // another tab's PawShield report.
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
  // Returns the block category, or "" when allowed.
  std::string BlockCategory(const std::string& url, const std::string& top_site) {
    std::string host = HostOf(url);
    if (host.empty() || host == top_site || HostMatches(host, top_site))
      return "";
    if (!TrackingEnabledFor(top_site)) return "";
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
    return category;
  }
  // Returns the block category, or "" when allowed.
  std::string BlockCategory(const std::string& url, const std::string& top_site) {
    return !BlockCategory(url, top_site).empty();
  }
  std::vector<std::string> CosmeticSelectors(const std::string& host) const {
    if (!filters_loaded || !TrackingEnabledFor(host)) return {};
    return filters.CosmeticSelectors(host);
  }
};
// URL-only helper for callers that cannot POST (agent navigate,
// downloads). Search text becomes the default engine's GET form via
// search.h - never a placeholder. The address bar itself goes
// through ClassifyInput + BuildSearchRequest so POST engines POST
// and private tabs use their own engine.
inline std::string NormalizeUrl(const std::string& u) {
  return SearchUrlForInput(u);
}
}  // namespace mewpaw
