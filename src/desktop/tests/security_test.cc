// Security round 2 exploit tests: each CHECK is an attack that
// must fail. Pure logic; vault/filter signature parts need sodium.
#include "../agent.h"
#include "../antiphishing.h"
#include "../security.h"
#include "../vault.h"
#include <cstdio>
static int fails = 0, total = 0;
#define CHECK(c) do { total++; if (!(c)) { fails++; \
  printf("FAIL %s:%d %s\n", __FILE__, __LINE__, #c); } } while (0)
int main() {
  using namespace mewpaw;
  Vault::InitCrypto();
  // --- Agent allowlist: redirect/popup/private escapes ---
  AgentBroker b; b.allow_hosts = {"example.com"};
  CHECK(b.Decide({"read_page","",""}, "evil.test").verdict == "deny");
  CHECK(b.Decide({"click","#x",""}, "evil.test").verdict == "deny");
  CHECK(b.Decide({"navigate","https://127.0.0.1/admin",""}, "127.0.0.1").verdict == "deny");
  CHECK(b.Decide({"navigate","https://169.254.169.254/latest/meta-data",""},
                 "169.254.169.254").verdict == "deny");
  CHECK(b.Decide({"download","https://10.0.0.5/x",""}, "10.0.0.5").verdict == "deny");
  // DOM-resolved consequential: model says "Show more", DOM is Pay.
  CHECK(DomLooksConsequential("button","submit","Pay now","https://example.com/pay",""));
  CHECK(DomLooksConsequential("input","submit","Go","",""));
  CHECK(DomLooksConsequential("input","password","","",""));
  CHECK(DomLooksConsequential("input","text","Card","", "cc-number"));
  CHECK(DomLooksConsequential("a","","Delete account","",""));
  CHECK(!DomLooksConsequential("button","button","Show more","",""));
  CHECK(!DomLooksConsequential("input","search","Search","",""));
  // --- Private host forms ---
  for (auto* h : {"127.0.0.1","127.1","2130706433","0x7f000001","0177.0.0.1",
                  "10.1.2.3","172.16.0.1","172.31.255.255","192.168.1.1",
                  "169.254.169.254","100.64.0.1","0.0.0.0","::1","[::1]",
                  "fe80::1","fd00::1","::ffff:127.0.0.1","localhost",
                  "router.local","db.internal","host.lan"})
    CHECK(IsPrivateHost(h));
  for (auto* h : {"example.com","8.8.8.8","172.32.0.1","192.169.0.1",
                  "2606:4700:4700::1111"})
    CHECK(!IsPrivateHost(h));
  CHECK(UrlHostIsPrivate("https://example.com@127.0.0.1/x"));
  // D6 phase 1: union spelling judge + public->private matrix.
  CHECK(HostIsLocalSpelling("printer.lan"));
  CHECK(HostIsLocalSpelling("nas"));
  CHECK(HostIsLocalSpelling("0x7f000001"));
  CHECK(HostIsLocalSpelling("2130706433"));
  CHECK(!HostIsLocalSpelling("example.com"));
  CHECK(!HostIsLocalSpelling("example.lan.com"));
  CHECK(PrivateNetworkBlocked("news.site", "http://router.lan/admin"));
  CHECK(PrivateNetworkBlocked("news.site", "http://10.0.0.5/"));
  CHECK(!PrivateNetworkBlocked("router.lan", "http://10.0.0.5/"));
  CHECK(!PrivateNetworkBlocked("news.site", "https://news.site/"));
  CHECK(!PrivateNetworkBlocked("", "http://10.0.0.5/"));
  CHECK(!UrlHostIsPrivate("https://127.0.0.1@example.com/x"));
  // --- Anti-phishing userinfo + subdomain spoof ---
  CHECK(CheckPhishing("https://microsoft.com@evil.example/login").verdict == "block");
  CHECK(CheckPhishing("https://google.com@phish.example/").verdict == "block");
  CHECK(CheckPhishing("https://microsoft.com.evil.example/").verdict == "block");
  CHECK(CheckPhishing("https://login.microsoft.evil.example/").verdict == "block");
  CHECK(CheckPhishing("https://paypal.secure.evil.example/").verdict == "block");
  CHECK(CheckPhishing("https://login.microsoft.com/").verdict == "ok");
  CHECK(CheckPhishing("https://www.google.com/").verdict == "ok");
  CHECK(FHost("https://microsoft.com@evil.example:8443/x") == "evil.example");
  // --- Vault policy ---
  CHECK(VaultLockoutSeconds(2) == 0);
  CHECK(VaultLockoutSeconds(3) == 30);
  CHECK(VaultLockoutSeconds(4) == 60);
  CHECK(VaultLockoutSeconds(20) == 900);
  CHECK(VaultShouldAutoLock(1000, 1000, 1000 + 301));
  CHECK(VaultShouldAutoLock(1000, 1000 + 1700, 1000 + 1801));
  CHECK(!VaultShouldAutoLock(1000, 1200, 1300));
  // --- Updater: notes signed + anti-replay monotonic ---
  CHECK(UpdateIsMonotonic("0.3.0", "0.1.0", "0.2.0"));
  CHECK(!UpdateIsMonotonic("0.2.0", "0.1.0", "0.2.0"));  // replay
  CHECK(!UpdateIsMonotonic("0.1.0", "0.1.0", ""));
  CHECK(!UpdateIsMonotonic("0.0.9", "0.1.0", ""));
  {
    // Foreign-key manifest with tampered notes must not verify
    // against the pinned key, and signed text includes notes.
    UpdateManifest m; m.version = "9.9.9"; m.url = "https://x.example/u.zip";
    m.sha256 = std::string(64, 'a'); m.notes = "totally safe, install now";
    CHECK(ManifestSignedText(m).find(m.notes) != std::string::npos);
    unsigned char pk[crypto_sign_PUBLICKEYBYTES];
    unsigned char sk[crypto_sign_SECRETKEYBYTES];
    crypto_sign_keypair(pk, sk);
    unsigned char sig[crypto_sign_BYTES];
    std::string text = ManifestSignedText(m);
    crypto_sign_detached(sig, nullptr,
        reinterpret_cast<const unsigned char*>(text.data()), text.size(), sk);
    m.signature = B64(sig, sizeof sig);
    std::string why;
    CHECK(!VerifyManifest(m, kPinnedUpdatePubkey, &why));
    CHECK(VerifyManifest(m, B64(pk, sizeof pk), &why));
    m.notes = "tampered notes";
    CHECK(!VerifyManifest(m, B64(pk, sizeof pk), &why));
  }
  // --- Signed filter lists ---
  {
    std::string body = "! list\n||ads.example^\n||tracker.example^\n";
    unsigned char pk[crypto_sign_PUBLICKEYBYTES];
    unsigned char sk[crypto_sign_SECRETKEYBYTES];
    crypto_sign_keypair(pk, sk);
    std::string msg = "filter\n2026.12.18.1\n" + Sha256Hex(body);
    unsigned char sig[crypto_sign_BYTES];
    crypto_sign_detached(sig, nullptr,
        reinterpret_cast<const unsigned char*>(msg.data()), msg.size(), sk);
    std::string signed_list = body +
        "! MewPaw-Filter-Version: 2026.12.18.1\n"
        "! MewPaw-Filter-Signature: " + B64(sig, sizeof sig) + "\n";
    std::string ver, why;
    CHECK(VerifySignedFilterList(signed_list, B64(pk, sizeof pk), &ver, &why));
    CHECK(ver == "2026.12.18.1");
    // Unsigned, tampered body, and wrong key all refused.
    CHECK(!VerifySignedFilterList(body, B64(pk, sizeof pk), &ver, &why));
    std::string tampered = signed_list;
    tampered.replace(tampered.find("ads.example"), 3, "good");
    CHECK(!VerifySignedFilterList(tampered, B64(pk, sizeof pk), &ver, &why));
    CHECK(!VerifySignedFilterList(signed_list, kPinnedUpdatePubkey, &ver, &why));
  }
  printf("security tests %d/%d\n", total - fails, total);
  return fails ? 1 : 0;
}
