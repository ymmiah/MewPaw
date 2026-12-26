// PAW-05 security-core unit tests: PSL referrer, CIDR edges,
// per-tab isolation, permission state, HTTPS fallback, DoH and
// switch hardening. Standalone: c++ -std=c++17 this file.
#include <cstdio>
#include <string>
#include "../security_core.h"
using namespace mewpaw::sec;
static int fails = 0, checks = 0;
#define CHECK(cond) do { checks++; if (!(cond)) { fails++; \
  printf("FAIL %s:%d %s\n", __FILE__, __LINE__, #cond); } } while (0)
#define EQ(a, b) CHECK((a) == (b))
int main() {
  // PSL registrable domain
  EQ(RegistrableDomain("www.example.com"), "example.com");
  EQ(RegistrableDomain("a.b.example.co.uk"), "example.co.uk");
  EQ(RegistrableDomain("example.co.uk"), "example.co.uk");
  EQ(RegistrableDomain("foo.github.io"), "foo.github.io");
  EQ(RegistrableDomain("a.foo.github.io"), "foo.github.io");
  EQ(RegistrableDomain("shop.example.com.au"), "example.com.au");
  EQ(RegistrableDomain("EXAMPLE.COM."), "example.com");
  EQ(RegistrableDomain("192.168.1.1"), "192.168.1.1");
  EQ(RegistrableDomain("localhost"), "localhost");
  CHECK(!SameSite("a.co.uk", "b.co.uk"));
  CHECK(!SameSite("alice.github.io", "bob.github.io"));
  CHECK(SameSite("www.example.co.uk", "api.example.co.uk"));
  CHECK(SameSite("www.example.com", "example.com"));
  CHECK(!SameSite("example.com.evil.com", "example.com"));
  // Referrer trim
  EQ(TrimReferrerPsl("https://a.co.uk/secret?q=1", "https://b.co.uk/"),
     "https://a.co.uk/");
  EQ(TrimReferrerPsl("https://www.example.co.uk/a", "https://api.example.co.uk/b"),
     "https://www.example.co.uk/a");
  EQ(TrimReferrerPsl("https://alice.github.io/post", "https://bob.github.io/"),
     "https://alice.github.io/");
  EQ(TrimReferrerPsl("", "https://example.com/"), "");
  // CIDR edges: the old 172.2* bug must stay dead
  CHECK(IsLocalHostExact("172.16.0.1"));
  CHECK(IsLocalHostExact("172.31.255.255"));
  CHECK(!IsLocalHostExact("172.15.0.1"));
  CHECK(!IsLocalHostExact("172.32.0.1"));
  CHECK(!IsLocalHostExact("172.2.0.1"));    // public, old bug matched
  CHECK(!IsLocalHostExact("172.20.0.1") == false);
  CHECK(IsLocalHostExact("10.0.0.5"));
  CHECK(IsLocalHostExact("192.168.0.1"));
  CHECK(!IsLocalHostExact("192.169.0.1"));
  CHECK(IsLocalHostExact("127.0.0.1"));
  CHECK(IsLocalHostExact("169.254.1.1"));
  CHECK(IsLocalHostExact("100.64.0.1"));
  CHECK(!IsLocalHostExact("100.128.0.1"));
  CHECK(!IsLocalHostExact("8.8.8.8"));
  CHECK(!IsLocalHostExact("999.1.1.1"));
  CHECK(!IsLocalHostExact("0177.0.0.1"));  // octal trick refused
  CHECK(IsLocalHostExact("localhost"));
  CHECK(IsLocalHostExact("dev.localhost"));
  CHECK(IsLocalHostExact("printer.local"));
  CHECK(!IsLocalHostExact("notlocalhost.com"));
  CHECK(!IsLocalHostExact("example.local.com"));
  // D6 phase 1: intranet suffixes + single-label names.
  CHECK(IsLocalHostExact("printer.lan"));
  CHECK(IsLocalHostExact("nas.home"));
  CHECK(IsLocalHostExact("db.corp"));
  CHECK(IsLocalHostExact("wiki.intranet"));
  CHECK(IsLocalHostExact("router.home.arpa"));
  CHECK(IsLocalHostExact("nas"));
  CHECK(IsLocalHostExact("printer"));
  CHECK(!IsLocalHostExact("example.lan.com"));
  CHECK(!IsLocalHostExact("notlan.com"));
  CHECK(!IsLocalHostExact("example.home.com"));
  CHECK(!IsLocalHostExact("home.arpa.example.com"));
  CHECK(!IsLocalHostExact("example.com"));
  // All-numeric single label: IP parsers judge it, not the name rule.
  CHECK(!IsLocalHostExact("2130706433"));
  CHECK(IsLocalHostExact("::1"));
  CHECK(IsLocalHostExact("fe80::1"));
  CHECK(IsLocalHostExact("fd00::1"));
  CHECK(IsLocalHostExact("::ffff:192.168.1.1"));
  CHECK(!IsLocalHostExact("::ffff:8.8.8.8"));
  CHECK(IsLocalHostExact("::ffff:c0a8:101"));     // 192.168.1.1 hex
  CHECK(IsLocalHostExact("::ffff:c0a8:0101"));
  CHECK(IsLocalHostExact("::FFFF:C0A8:101"));
  CHECK(IsLocalHostExact("0:0:0:0:0:ffff:c0a8:101"));
  CHECK(IsLocalHostExact("::ffff:7f00:1"));       // 127.0.0.1 hex
  CHECK(IsLocalHostExact("::ffff:0a00:0005"));    // 10.0.0.5 hex
  CHECK(!IsLocalHostExact("::ffff:0808:0808"));   // 8.8.8.8 hex
  CHECK(!IsLocalHostExact("2606:4700:4700::1111"));
  // Per-tab isolation
  TabNetStore store;
  store.For(1).Record({"https://tracker.example/x", "tracker.example",
                       "script", true, 0}, "analytics");
  store.For(1).Record({"https://example.com/", "example.com",
                       "main", false, 0}, "");
  store.For(2).Record({"https://bank.example/", "bank.example",
                       "main", false, 0}, "");
  CHECK(store.Find(1)->blocked == 1);
  CHECK(store.Find(2)->blocked == 0);
  CHECK(store.Find(2)->log.size() == 1);
  store.For(1).SetStatus("https://example.com/", 200);
  CHECK(store.Find(1)->log[1].status == 200);
  CHECK(store.Find(2)->log[0].status == 0);
  store.For(1).main_headers["server"] = "nginx";
  CHECK(store.Find(2)->main_headers.empty());
  store.Erase(1);
  CHECK(store.Find(1) == nullptr);
  CHECK(store.Find(2) != nullptr);
  store.KeepOnly({3});
  CHECK(store.Find(2) == nullptr);
  // Permissions
  PermissionStore perms;
  CHECK(perms.Lookup("personal", "https://meet.example",
                     PermKind::Camera, false) == PermDecision::Ask);
  perms.Decide("personal", "https://meet.example", PermKind::Camera,
               PermDecision::Allow, true, false);
  CHECK(perms.Lookup("personal", "https://meet.example",
                     PermKind::Camera, false) == PermDecision::Allow);
  // Container isolation: banking never inherits personal's allow.
  CHECK(perms.Lookup("banking", "https://meet.example",
                     PermKind::Camera, false) == PermDecision::Ask);
  // Allow Once stores nothing.
  perms.Decide("personal", "https://chat.example", PermKind::Microphone,
               PermDecision::Allow, false, false);
  CHECK(perms.Lookup("personal", "https://chat.example",
                     PermKind::Microphone, false) == PermDecision::Ask);
  // Private decisions are ephemeral and never serialised.
  perms.Decide("personal", "https://secret.example",
               PermKind::Geolocation, PermDecision::Allow, true, true);
  CHECK(perms.Lookup("personal", "https://secret.example",
                     PermKind::Geolocation, true) == PermDecision::Allow);
  CHECK(perms.Lookup("personal", "https://secret.example",
                     PermKind::Geolocation, false) == PermDecision::Ask);
  CHECK(perms.Serialise().find("secret.example") == std::string::npos);
  PermissionStore perms2;
  perms2.Parse(perms.Serialise());
  CHECK(perms2.Lookup("personal", "https://meet.example",
                      PermKind::Camera, false) == PermDecision::Allow);
  perms.ForgetOrigin("personal", "https://meet.example");
  CHECK(perms.Lookup("personal", "https://meet.example",
                     PermKind::Camera, false) == PermDecision::Ask);
  CHECK(perms.Lookup("personal", "https://x.example",
                     PermKind::DangerousDevice, false) ==
        PermDecision::Deny);
  CHECK(!PermPromptable(PermKind::DangerousDevice));
  // HTTPS fallback
  HttpsFallbackStore fb;
  CHECK(!fb.Allowed("personal", "legacy.example", false));
  fb.Allow("personal", "legacy.example", false);
  CHECK(fb.Allowed("personal", "legacy.example", false));
  CHECK(!fb.Allowed("banking", "legacy.example", false));
  fb.Allow("personal", "private-legacy.example", true);
  CHECK(fb.Allowed("personal", "private-legacy.example", true));
  CHECK(fb.Serialise().find("private-legacy") == std::string::npos);
  CHECK(fb.Allowed("personal", "192.168.1.1", false));  // local exempt
  CHECK(HttpsFailureEligible(-102, "https://legacy.example/"));
  CHECK(HttpsFailureEligible(-118, "https://legacy.example/"));
  CHECK(!HttpsFailureEligible(-202, "https://legacy.example/"));  // TLS
  CHECK(!HttpsFailureEligible(-3, "https://legacy.example/"));    // abort
  CHECK(!HttpsFailureEligible(-105, "https://legacy.example/"));  // DNS
  CHECK(!HttpsFailureEligible(-106, "https://legacy.example/"));  // offline
  CHECK(!HttpsFailureEligible(-102, "http://legacy.example/"));
  CHECK(!HttpsFailureEligible(-102, "https://192.168.1.1/"));
  // Per-tab permission prompt queue
  PermissionPromptQueue pq;
  PendingPermPrompt a; a.browser_id = 1; a.prompt_id = 11;
  a.origin = "https://meet.example"; a.label = "camera";
  PendingPermPrompt b; b.browser_id = 2; b.prompt_id = 22;
  b.origin = "https://chat.example"; b.label = "microphone";
  PendingPermPrompt a2; a2.browser_id = 1; a2.prompt_id = 12;
  a2.origin = "https://meet.example"; a2.label = "notifications";
  pq.Enqueue(a); pq.Enqueue(b); pq.Enqueue(a2);
  CHECK(pq.FrontFor(1) && pq.FrontFor(1)->prompt_id == 11);
  CHECK(pq.FrontFor(2) && pq.FrontFor(2)->prompt_id == 22);
  CHECK(pq.FrontFor(3) == nullptr);
  PendingPermPrompt taken;
  CHECK(pq.TakeFront(1, &taken) && taken.prompt_id == 11);
  CHECK(pq.FrontFor(1) && pq.FrontFor(1)->prompt_id == 12);
  CHECK(pq.Dismiss(2, 22, &taken) && taken.browser_id == 2);
  CHECK(pq.FrontFor(2) == nullptr);
  auto dropped = pq.EraseTab(1);
  CHECK(dropped.size() == 1 && dropped[0].prompt_id == 12);
  CHECK(pq.FrontFor(1) == nullptr);
  // Per-tab HTTPS / protocol prompts stay isolated by browser_id.
  struct FakePrompt { bool active = false; int browser_id = -1; std::string url; };
  TabPromptStore<FakePrompt> prompts;
  FakePrompt a_https; a_https.url = "https://a.example/";
  FakePrompt b_https; b_https.url = "https://b.example/";
  prompts.Show(1, a_https);
  prompts.Show(2, b_https);
  CHECK(prompts.For(1) && prompts.For(1)->url == "https://a.example/");
  CHECK(prompts.For(2) && prompts.For(2)->url == "https://b.example/");
  prompts.Clear(1);
  CHECK(prompts.For(1) == nullptr);
  CHECK(prompts.For(2) && prompts.For(2)->url == "https://b.example/");
  prompts.EraseTab(2);
  CHECK(prompts.For(2) == nullptr);
  // External protocol classification
  CHECK(ClassifyNavigationScheme("https://example.com/") ==
        ExternalProtocolDecision::Internal);
  CHECK(ClassifyNavigationScheme("mailto:user@example.com") ==
        ExternalProtocolDecision::Confirm);
  CHECK(ClassifyNavigationScheme("tel:+15555550100") ==
        ExternalProtocolDecision::Confirm);
  CHECK(ClassifyNavigationScheme("javascript:alert(1)") ==
        ExternalProtocolDecision::Refuse);
  CHECK(ClassifyNavigationScheme("file:///etc/passwd") ==
        ExternalProtocolDecision::Refuse);
  CHECK(ClassifyNavigationScheme("file:///tmp/evil/ui.html") ==
        ExternalProtocolDecision::Refuse);
  CHECK(!IsInternalBrowseScheme("file"));
  CHECK(ClassifyNavigationScheme("ms-msdt:foo") ==
        ExternalProtocolDecision::Refuse);
  CHECK(ClassifyNavigationScheme("search-ms:query=x") ==
        ExternalProtocolDecision::Refuse);
  CHECK(WantJitless(false, false) == false);
  CHECK(WantJitless(true, false) == true);
  CHECK(WantJitless(false, true) == true);
  bool has_jitless = false;
  for (auto& [k, v] : HardenedSwitches(true))
    if (k == "js-flags" && v == "--jitless") has_jitless = true;
  CHECK(has_jitless);
  // DoH
  EQ(ResolveDoh("quad9", "").templates,
     "https://dns.quad9.net/dns-query{?dns}");
  EQ(ResolveDoh("system", "").mode, "off");
  EQ(ResolveDoh("custom", "https://dns.example/dns-query{?dns}").templates,
     "https://dns.example/dns-query{?dns}");
  EQ(ResolveDoh("custom", "http://dns.example/dns-query").mode, "off");
  EQ(ResolveDoh("custom", "https://192.168.1.1/dns-query").mode, "off");
  EQ(ResolveDoh("bogus", "").id, "cloudflare");
  EQ(ResolveDoh("cloudflare", "").mode, "automatic");
  EQ(ResolveDoh("quad9", "", "automatic").mode, "automatic");
  EQ(ResolveDoh("quad9", "", "strict").mode, "secure");
  EQ(ResolveDoh("nextdns", "", "secure").mode, "secure");
  EQ(ResolveDoh("custom", "https://dns.example/dns-query{?dns}", "strict").mode,
     "secure");
  EQ(ResolveDoh("custom", "http://dns.example/dns-query", "strict").mode, "off");
  EQ(ResolveDoh("system", "", "strict").mode, "off");
  EQ(NormalizeDohMode(""), "automatic");
  EQ(NormalizeDohMode("STRICT"), "secure");
  EQ(NormalizeDohMode("bogus"), "automatic");
  CHECK(DohModeIsStrict("strict") && DohModeIsStrict("secure"));
  CHECK(!DohModeIsStrict("automatic") && !DohModeIsStrict("off"));
  // Switch hardening
  CHECK(IsForbiddenSwitch("remote-debugging-port"));
  CHECK(IsForbiddenSwitch("--remote-debugging-port=9222"));
  CHECK(IsForbiddenSwitch("no-sandbox"));
  CHECK(IsForbiddenSwitch("ignore-certificate-errors"));
  CHECK(IsForbiddenSwitch("load-extension"));
  CHECK(!IsForbiddenSwitch("site-per-process"));
  bool has_site_isolation = false, has_webrtc = false, has_pna = false;
  for (auto& [k, v] : HardenedSwitches(false)) {
    if (k == "site-per-process") has_site_isolation = true;
    if (k == "force-webrtc-ip-handling-policy") has_webrtc = true;
    if (k == "block-insecure-private-network-requests") has_pna = true;
    CHECK(!IsForbiddenSwitch(k));
  }
  CHECK(has_site_isolation && has_webrtc && has_pna);
  printf("security_core_test: %d checks, %d failures\n", checks, fails);
  return fails ? 1 : 0;
}
