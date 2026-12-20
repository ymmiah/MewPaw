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
  CHECK(IsLocalHostExact("::1"));
  CHECK(IsLocalHostExact("fe80::1"));
  CHECK(IsLocalHostExact("fd00::1"));
  CHECK(IsLocalHostExact("::ffff:192.168.1.1"));
  CHECK(!IsLocalHostExact("::ffff:8.8.8.8"));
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
  CHECK(!HttpsFailureEligible(-202, "https://legacy.example/"));  // TLS
  CHECK(!HttpsFailureEligible(-3, "https://legacy.example/"));    // abort
  CHECK(!HttpsFailureEligible(-102, "http://legacy.example/"));
  CHECK(!HttpsFailureEligible(-102, "https://192.168.1.1/"));
  // DoH
  EQ(ResolveDoh("quad9", "").templates,
     "https://dns.quad9.net/dns-query{?dns}");
  EQ(ResolveDoh("system", "").mode, "off");
  EQ(ResolveDoh("custom", "https://dns.example/dns-query{?dns}").templates,
     "https://dns.example/dns-query{?dns}");
  EQ(ResolveDoh("custom", "http://dns.example/dns-query").mode, "off");
  EQ(ResolveDoh("custom", "https://192.168.1.1/dns-query").mode, "off");
  EQ(ResolveDoh("bogus", "").id, "cloudflare");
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
