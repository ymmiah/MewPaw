// PAW-16 Phase 4A: full-tab settings routing/allowlisting and
// bundled locale-code validation (pure helpers, no CEF needed).
#include "../shell_url.h"

#include <cstdio>
#include <string>

static int fails = 0, checks = 0;
#define CHECK(cond) do { checks++; if (!(cond)) { fails++; \
  printf("FAIL %s:%d %s\n", __FILE__, __LINE__, #cond); } } while (0)
#define EQ(a, b) CHECK((a) == (b))

int main() {
  using namespace mewpaw;

  // Exact canonical settings.html only (PAW-13 S2 rule).
  const std::string st = "/opt/mewpaw/settings.html";
  CHECK(shell::IsExactSettingsUrl("file:///opt/mewpaw/settings.html", st));
  CHECK(shell::IsExactSettingsUrl(
      "file:///opt/mewpaw/settings.html?section=security", st));
  CHECK(!shell::IsExactSettingsUrl("file:///tmp/evil/settings.html", st));
  CHECK(!shell::IsExactSettingsUrl(
      "file:///opt/mewpaw/settings.html.bak", st));
  CHECK(!shell::IsExactSettingsUrl(
      "file:///opt/mewpaw/nested/settings.html", st));
  CHECK(!shell::IsExactSettingsUrl(
      "https://example.com/settings.html", st));
  CHECK(!shell::IsExactSettingsUrl("file:///opt/mewpaw/ui.html", st));
  CHECK(shell::IsBundledContentFile("file:///opt/mewpaw/settings.html",
                                    "/opt/mewpaw"));
  CHECK(!shell::IsBundledContentFile(
      "file:///opt/mewpaw/nested/settings.html", "/opt/mewpaw"));
  CHECK(!shell::IsBundledContentFile("file:///etc/settings.html",
                                     "/opt/mewpaw"));

  // mewpaw://settings routing; lookalikes refused.
  std::string section;
  CHECK(shell::IsSettingsRoute("mewpaw://settings", &section));
  EQ(section, "");
  CHECK(shell::IsSettingsRoute("mewpaw://settings/", &section));
  CHECK(shell::IsSettingsRoute("mewpaw://settings/security", &section));
  EQ(section, "security");
  CHECK(shell::IsSettingsRoute("MEWPAW://SETTINGS/Privacy", &section));
  EQ(section, "privacy");
  CHECK(!shell::IsSettingsRoute("mewpaw://settings.evil.com"));
  CHECK(!shell::IsSettingsRoute("mewpaw://settings@evil.com"));
  CHECK(!shell::IsSettingsRoute("mewpaw://settings:8080"));
  CHECK(!shell::IsSettingsRoute("mewpaw://settings/../ui.html"));
  CHECK(!shell::IsSettingsRoute("mewpaw://settings/a/b"));
  CHECK(!shell::IsSettingsRoute("https://settings"));
  CHECK(!shell::IsSettingsRoute("mewpaw://doctor"));

  // Locale codes: bundled allowlist, safe English fallback, no paths.
  CHECK(shell::LocaleCodeAllowed("en"));
  CHECK(shell::LocaleCodeAllowed("ur"));
  CHECK(shell::LocaleCodeAllowed("bn"));
  CHECK(!shell::LocaleCodeAllowed("fr"));
  CHECK(!shell::LocaleCodeAllowed("../en"));
  CHECK(!shell::LocaleCodeAllowed("en.json"));
  CHECK(!shell::LocaleCodeAllowed(""));
  EQ(shell::NormalizeLocaleCode("UR"), "ur");
  EQ(shell::NormalizeLocaleCode("fr"), "en");
  EQ(shell::NormalizeLocaleCode("../../etc/passwd"), "en");

  printf("paw16_test: %d checks, %d failures\n", checks, fails);
  return fails ? 1 : 0;
}
