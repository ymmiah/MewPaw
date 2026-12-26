#include "../pawshield_core.h"
#include "../antiphishing.h"
#include "../rdap.h"
#include <chrono>
#include <fstream>
#include <sstream>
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
  // PAW-05: counters live per tab, not on the global PawShield.
  // Category is still reported by BlockCategory for the active tab.
  check(f.BlockCategory("https://ads.example.net/b.js", "news.site") ==
        "advertising");
  check(f.BlockCategory("https://cdn.example.net/ads/banner.js", "news.site") ==
        "advertising");
  check(f.BlockCategory("https://metrics.example.org/p", "news.site") ==
        "analytics");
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
  check(v1.age_days == -1);  // unknown until live RDAP returns
  check(mewpaw::CheckPhishing("https://rnicrosoft.com/login", 2)
            .verdict == "block");
  check(mewpaw::CheckPhishing("https://brand-new-site.example.org/", 3)
            .verdict == "warn");  // red age alone warns, never blocks
  check(mewpaw::CheckPhishing("https://example.com/", -1).verdict == "ok");
  check(mewpaw::CheckPhishing("https://microsoft.com/login").verdict == "ok");
  check(mewpaw::CheckPhishing("https://outlook.com/mail").verdict == "ok");
  check(mewpaw::CheckPhishing("https://facebook-login.com/").verdict == "block");
  check(mewpaw::CheckPhishing("https://example.com/").verdict == "ok");
  check(mewpaw::CheckPhishing("https://paypa1-secure.com/").verdict == "block");
  auto v2 = mewpaw::CheckPhishing("https://microsft.com/");
  check(v2.verdict == "warn" || v2.verdict == "block");
  // D4 PhishPendingStore: Proceed only against a native pending
  // verdict for that tab, proven by a single-use token.
  {
    mewpaw::PhishPendingStore store;
    std::string url, host;
    // No pending record (forged interstitial): nothing consumed.
    check(!store.Consume(1, "0123456789abcdef0123456789abcdef", 1000,
                         &url, &host));
    // Happy path returns the native URL/host exactly once.
    store.Show(1, "https://facebook-login.com/x", "facebook-login.com",
               "aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa", 1000);
    check(store.Consume(1, "aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa", 1001,
                        &url, &host));
    check(url == "https://facebook-login.com/x" &&
          host == "facebook-login.com");
    check(!store.Consume(1, "aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa", 1002,
                         &url, &host));  // replay
    // Wrong token fails AND kills the genuine prompt (fail closed).
    store.Show(1, "https://facebook-login.com/", "facebook-login.com",
               "bbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbb", 1000);
    check(!store.Consume(1, "cccccccccccccccccccccccccccccccc", 1001,
                         &url, &host));
    check(!store.Consume(1, "bbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbb", 1001,
                         &url, &host));
    // Other tab cannot spend this tab's token; pending survives for
    // the owning tab (consume is keyed by browser_id).
    store.Show(1, "https://facebook-login.com/", "facebook-login.com",
               "dddddddddddddddddddddddddddddddd", 1000);
    check(!store.Consume(2, "dddddddddddddddddddddddddddddddd", 1001,
                         &url, &host));
    check(store.Consume(1, "dddddddddddddddddddddddddddddddd", 1001,
                        &url, &host));
    // Expiry (600s) and empty stored token never consume.
    store.Show(1, "https://facebook-login.com/", "facebook-login.com",
               "eeeeeeeeeeeeeeeeeeeeeeeeeeeeeeee", 1000);
    check(!store.Consume(1, "eeeeeeeeeeeeeeeeeeeeeeeeeeeeeeee", 1601,
                         &url, &host));
    store.Show(1, "https://facebook-login.com/", "facebook-login.com",
               "", 1000);
    check(!store.Consume(1, "", 1001, &url, &host));
    // ClearPending drops the prompt (Back / navigate away).
    store.Show(1, "https://facebook-login.com/", "facebook-login.com",
               "ffffffffffffffffffffffffffffffff", 1000);
    store.ClearPending(1);
    check(!store.Consume(1, "ffffffffffffffffffffffffffffffff", 1001,
                         &url, &host));
    // Grant is per-tab, per-host, expiring (900s).
    store.Grant(1, "facebook-login.com", 1000);
    check(store.Allowed(1, "facebook-login.com", 1000));
    check(store.Allowed(1, "facebook-login.com", 1900));
    check(!store.Allowed(1, "facebook-login.com", 1901));
    check(!store.Allowed(2, "facebook-login.com", 1000));
    check(!store.Allowed(1, "other-login.com", 1000));
    check(!store.Allowed(-1, "facebook-login.com", 1000));
    // EraseTab drops pending + allowance for that tab only.
    store.Show(1, "https://facebook-login.com/", "facebook-login.com",
               "11111111111111111111111111111111", 1000);
    store.Grant(2, "facebook-login.com", 1000);
    store.EraseTab(1);
    check(!store.Allowed(1, "facebook-login.com", 1000));
    check(!store.Consume(1, "11111111111111111111111111111111", 1001,
                         &url, &host));
    check(store.Allowed(2, "facebook-login.com", 1000));
  }
  // RDAP: parse, thresholds, cache, privacy (registrable only).
  const char* rdap_json =
      "{\"events\":[{\"eventAction\":\"expiration\","
      "\"eventDate\":\"2027-08-13T04:00:00Z\"},{\"eventAction\":"
      "\"registration\",\"eventDate\":\"1995-08-14T04:00:00Z\"}]}";
  int64_t reg = mewpaw::RdapRegistrationDays(rdap_json);
  check(reg == mewpaw::DaysFromCivil(1995, 8, 14));
  check(mewpaw::RdapRegistrationDays("{\"events\":[]}") == -1);
  check(mewpaw::AgeFromRegistration(reg, reg + 3).level == "red");
  check(mewpaw::AgeFromRegistration(reg, reg + 20).level == "amber");
  check(mewpaw::AgeFromRegistration(reg, reg + 60).level == "watch");
  check(mewpaw::AgeFromRegistration(reg, reg + 4000).level == "ok");
  check(mewpaw::AgeFromRegistration(-1, reg).age_days == -1);
  check(mewpaw::RdapUrl("example.com") ==
        "https://rdap.org/domain/example.com");
  check(mewpaw::RdapUrl("192.168.1.1").empty());
  check(mewpaw::RdapUrl("host.local").empty());
  check(mewpaw::RdapUrl("evil.com/path?x=1").empty());
  mewpaw::RdapCache cache;
  cache.Put("example.com", 4000, 1000000);
  cache.Put("new.example.org", -1, 1000000);
  int got = -2;
  check(cache.Get("example.com", 1000000 + 6 * 86400, &got) && got == 4000);
  check(!cache.Get("example.com", 1000000 + 8 * 86400, &got));
  check(cache.Get("new.example.org", 1000000 + 3600, &got) && got == -1);
  check(!cache.Get("new.example.org", 1000000 + 2 * 86400, &got));
  mewpaw::RdapCache cache2;
  cache2.Parse(cache.Serialize());
  check(cache2.Get("example.com", 1000000, &got) && got == 4000);

  // Performance: 60k+ rules, indexed lookup must stay fast.
  {
    std::string big;
    big.reserve(1600000);
    for (int i = 0; i < 60000; i++)
      big += "||tracker" + std::to_string(i) + ".example.net^\n";
    big += "||doubleclick.net^\n##.ad-banner\n";
    mewpaw::PawShield bp;
    auto t0 = std::chrono::steady_clock::now();
    int loaded = bp.LoadFilters(big, "perf");
    auto t1 = std::chrono::steady_clock::now();
    int hits = 0;
    for (int i = 0; i < 20000; i++)
      if (bp.ShouldBlock("https://tracker" + std::to_string(i % 60000) +
                             ".example.net/pixel.gif",
                         "news.site"))
        hits++;
    for (int i = 0; i < 20000; i++)
      if (bp.ShouldBlock("https://cdn" + std::to_string(i) +
                             ".example.org/app.js",
                         "news.site"))
        hits++;
    auto t2 = std::chrono::steady_clock::now();
    double load_ms =
        std::chrono::duration<double, std::milli>(t1 - t0).count();
    double match_ms =
        std::chrono::duration<double, std::milli>(t2 - t1).count();
    printf("perf: %d rules load=%.0fms 40000 lookups=%.0fms hits=%d\n",
           loaded, load_ms, match_ms, hits);
    check(loaded >= 60000 && hits == 20000);
    check(match_ms < 2000);  // indexed: linear scan would take minutes
  }
  // Bundled signed list loads and blocks real trackers (when run
  // from the repo root; skipped in other working directories).
  {
    std::ifstream in("src/desktop/lists/pawshield-list.txt");
    if (in) {
      std::stringstream ss; ss << in.rdbuf();
      mewpaw::PawShield bp;
      int loaded = bp.LoadFilters(ss.str(), "bundled");
      printf("bundled list: %d network rules, %d cosmetic\n", loaded,
             (int)bp.filters.cosmetic.size());
      check(loaded > 50000);
      check(bp.ShouldBlock("https://ads.doubleclick.net/x", "news.site"));
      check(!bp.ShouldBlock("https://fonts.googleapis.com/css", "news.site"));
      check(!bp.ShouldBlock("https://example.com/app.js", "example.com"));
    }
  }
  printf("pawshield_core: %d/%d passed\n", n, n);
}
