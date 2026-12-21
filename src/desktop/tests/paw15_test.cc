// PAW-15 Phase 3: strict DoH mode, exact fingerprint-test path,
// extracted shell codec and asset-path helpers.
#include "../asset_path.h"
#include "../shell_codec.h"
#include "../shell_url.h"
#include "../../core/security/security_core.h"

#include <cstdio>
#include <fstream>
#include <string>

static int fails = 0, checks = 0;
#define CHECK(cond) do { checks++; if (!(cond)) { fails++; \
  printf("FAIL %s:%d %s\n", __FILE__, __LINE__, #cond); } } while (0)
#define EQ(a, b) CHECK((a) == (b))

int main() {
  using namespace mewpaw;

  // --- S5 strict DoH: no silent plaintext fallback ---
  EQ(sec::ResolveDoh("cloudflare", "").mode, "automatic");
  EQ(sec::ResolveDoh("cloudflare", "", "automatic").mode, "automatic");
  EQ(sec::ResolveDoh("cloudflare", "", "strict").mode, "secure");
  EQ(sec::ResolveDoh("quad9", "", "secure").mode, "secure");
  EQ(sec::ResolveDoh("nextdns", "", "strict").templates,
     "https://dns.nextdns.io/dns-query{?dns}");
  EQ(sec::ResolveDoh("system", "", "strict").mode, "off");
  EQ(sec::ResolveDoh("custom", "https://dns.example/dns-query{?dns}",
                     "strict").mode,
     "secure");
  EQ(sec::ResolveDoh("custom", "http://insecure.example/dns-query",
                     "strict").mode,
     "off");
  EQ(sec::NormalizeDohMode("strict"), "secure");
  EQ(sec::NormalizeDohMode("automatic"), "automatic");
  CHECK(!sec::DohModeIsStrict("automatic"));
  CHECK(sec::DohModeIsStrict("strict"));

  // --- S8 exact canonical fingerprint-test.html path ---
  const std::string fp = "/opt/mewpaw/fingerprint-test.html";
  CHECK(shell::IsExactFingerprintTestUrl(
      "file:///opt/mewpaw/fingerprint-test.html", fp));
  CHECK(shell::IsExactFingerprintTestUrl(
      "file:///opt/mewpaw/fingerprint-test.html?level=standard", fp));
  CHECK(shell::IsExactFingerprintTestUrl(
      "file://localhost/opt/mewpaw/fingerprint-test.html", fp));
  CHECK(!shell::IsExactFingerprintTestUrl(
      "file:///tmp/evil/fingerprint-test.html", fp));
  CHECK(!shell::IsExactFingerprintTestUrl(
      "file:///opt/mewpaw/fingerprint-test.html.bak", fp));
  CHECK(!shell::IsExactFingerprintTestUrl(
      "file:///opt/mewpaw/nested/fingerprint-test.html", fp));
  CHECK(!shell::IsExactFingerprintTestUrl(
      "https://example.com/fingerprint-test.html", fp));
  CHECK(!shell::IsExactFingerprintTestUrl(
      "file:///opt/mewpaw/ui.html", fp));
  CHECK(!shell::IsExactFingerprintTestUrl(
      "file:///opt/mewpaw/../mewpaw/other/fingerprint-test.html", fp));

  // --- M1 extracted codec helpers ---
  EQ(codec::EncodeBlob("a%b\tc\nd\re"), "a%25b%09c%0Ad%0De");
  EQ(codec::DecodeBlob("a%25b%09c%0Ad%0De"), "a%b\tc\nd\re");
  EQ(codec::DecodeBlob(codec::EncodeBlob("keep spaces")), "keep spaces");
  EQ(codec::JsonEscape("a\"b\\c\n"), "a\\\"b\\\\c\\n");
  CHECK(codec::JsString("a\"b").find("\\\"") != std::string::npos);
  CHECK(codec::JsString("<script>").find("\\u003c") != std::string::npos);
  CHECK(codec::JsString("ok").front() == '"' && codec::JsString("ok").back() == '"');

  // --- M1 extracted asset-path helpers ---
  auto dirs = asset::SearchDirs("/opt/mewpaw");
  CHECK(dirs.size() >= 4);
  EQ(dirs[0], "/opt/mewpaw");
  CHECK(dirs[1].find("/assets") != std::string::npos);
  EQ(asset::FileUrl("/opt/mewpaw/ui.html"), "file:///opt/mewpaw/ui.html");
  EQ(asset::FileUrl("C:\\MewPaw\\ui.html"), "file://C:/MewPaw/ui.html");
  CHECK(asset::IsAbsolutePath("/opt/mewpaw/ui.html"));
  CHECK(!asset::IsAbsolutePath("ui.html"));
  EQ(asset::SiblingFile("/opt/mewpaw/ui.html", "fingerprint-test.html"),
     "/opt/mewpaw/fingerprint-test.html");
  EQ(asset::Absolutize("/opt/mewpaw/ui.html", "/exe", "/cwd"),
     "/opt/mewpaw/ui.html");
#ifndef _WIN32
  EQ(asset::Absolutize("ui.html", "/exe", "/cwd"), "/cwd/ui.html");
#endif

  const std::string tmp = "paw15-asset-probe.txt";
  {
    std::ofstream f(tmp);
    f << "ok";
  }
  CHECK(asset::FileExists(tmp));
  EQ(asset::FindInDirs({"missing-paw15-dir", "."}, tmp), "./" + tmp);
  EQ(asset::FindInDirs({"missing-paw15-dir"}, "no-such-paw15-asset"),
     "no-such-paw15-asset");
  std::remove(tmp.c_str());

  printf("paw15_test: %d checks, %d failures\n", checks, fails);
  return fails ? 1 : 0;
}
