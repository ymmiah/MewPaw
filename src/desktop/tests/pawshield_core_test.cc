#include "../pawshield_core.h"
#include "../antiphishing.h"
#include <cassert>
#include <cstdio>
int main() {
  int n = 0;
  auto check = [&](bool ok) { assert(ok); n++; };
  mewpaw::PawShield p;
  check(p.ShouldBlock("https://ads.doubleclick.net/x", "example.com"));
  check(p.ShouldBlock("https://tracker.example.net/p", "news.site"));
  check(!p.ShouldBlock("https://example.com/app.js", "example.com"));
  check(!p.ShouldBlock("https://cdn.example.com/a", "example.com"));
  check(!p.ShouldBlock("https://other.com/a", "example.com"));
  p.SetTracking("example.com", false);
  check(!p.ShouldBlock("https://ads.doubleclick.net/x", "example.com"));
  check(p.ShouldBlock("https://ads.doubleclick.net/x", "other.site"));
  check(mewpaw::NormalizeUrl("example.com") == "https://example.com");
  check(mewpaw::NormalizeUrl("https://x.y/") == "https://x.y/");

  // Filter-list syntax: domain, path, exception, third-party, cosmetic.
  mewpaw::PawShield f;
  int rules = f.LoadFilters(
      "! Version: test1\n"
      "! Category: advertising\n"
      "||ads.example.net^\n"
      "||cdn.example.net/ads/*\n"
      "@@||ads.example.net/allowed.js\n"
      "! Category: analytics\n"
      "||metrics.example.org^$third-party\n"
      "##.ad-banner\n"
      "example.com##.promo\n"
      "example.com#@#.promo\n"
      "/regex[0-9]+/\n", "test");
  check(rules == 4);
  check(f.filters.version == "test1");
  check(f.filters.skipped_regex == 1);
  check(f.ShouldBlock("https://ads.example.net/b.js", "news.site"));
  check(!f.ShouldBlock("https://ads.example.net/allowed.js", "news.site"));
  check(f.ShouldBlock("https://cdn.example.net/ads/banner.js", "news.site"));
  check(!f.ShouldBlock("https://cdn.example.net/app.js", "news.site"));
  check(f.ShouldBlock("https://metrics.example.org/p", "news.site"));
  check(f.advertising_count == 2 && f.analytics_count == 1);
  auto sel = f.CosmeticSelectors("example.com");
  check(sel.size() == 1 && sel[0] == ".ad-banner");
  check(f.CosmeticSelectors("other.site").size() == 1);

  // SHA-256 known vectors.
  check(mewpaw::Sha256Hex("") ==
        "e3b0c44298fc1c149afbf4c8996fb92427ae41e4649b934ca495991b7852b855");
  check(mewpaw::Sha256Hex("abc") ==
        "ba7816bf8f01cfea414140de5dae2223b00361a396177a9cb410ff61f20015ad");

  // Anti-phishing.
  auto v1 = mewpaw::CheckPhishing("https://rnicrosoft.com/login");
  check(v1.verdict == "block" && v1.real_site == "microsoft.com");
  check(v1.age_days == 2);
  check(mewpaw::CheckPhishing("https://microsoft.com/login").verdict == "ok");
  check(mewpaw::CheckPhishing("https://outlook.com/mail").verdict == "ok");
  check(mewpaw::CheckPhishing("https://facebook-login.com/").verdict == "block");
  check(mewpaw::CheckPhishing("https://example.com/").verdict == "ok");
  check(mewpaw::CheckPhishing("https://paypa1-secure.com/").verdict == "block");
  auto v2 = mewpaw::CheckPhishing("https://microsft.com/");
  check(v2.verdict == "warn" || v2.verdict == "block");
  printf("pawshield_core: %d/%d passed blocked=%d allowed=%d\n", n, n,
         p.blocked_count, p.allowed_count);
}
