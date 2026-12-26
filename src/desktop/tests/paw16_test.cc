// PAW-16 Phase 4A: mewpaw://settings routing, exact settings.html
// allowlisting, and bundled locale file containment.
#include "../shell_url.h"

#include <cstdio>
#include <fstream>
#include <string>

static int fails = 0, checks = 0;
#define CHECK(cond) do { checks++; if (!(cond)) { fails++; \
  printf("FAIL %s:%d %s\n", __FILE__, __LINE__, #cond); } } while (0)
#define EQ(a, b) CHECK((a) == (b))

int main() {
  using namespace mewpaw::shell;

  CHECK(IsMewpawSettingsUrl("mewpaw://settings"));
  CHECK(IsMewpawSettingsUrl("mewpaw://settings/"));
  CHECK(IsMewpawSettingsUrl("mewpaw://settings?section=privacy"));
  CHECK(IsMewpawSettingsUrl("MEWPAW://SETTINGS"));
  CHECK(!IsMewpawSettingsUrl("mewpaw://settings.evil"));
  CHECK(!IsMewpawSettingsUrl("mewpaw://settings/../x"));
  CHECK(!IsMewpawSettingsUrl("mewpaw://doctor"));
  CHECK(!IsMewpawSettingsUrl("https://example.com/settings"));
  CHECK(!IsMewpawSettingsUrl("mewpaw://settings-extra"));

  EQ(SettingsSectionFromUrl("mewpaw://settings?section=security"), "security");
  EQ(SettingsSectionFromUrl("mewpaw://settings?section=privacy"), "privacy");
  EQ(SettingsSectionFromUrl("mewpaw://settings?section=../etc"), "appearance");
  EQ(SettingsSectionFromUrl("mewpaw://settings"), "appearance");
  CHECK(IsSafeSettingsSection("downloads"));
  CHECK(!IsSafeSettingsSection("hack"));

  const std::string settings = "/opt/mewpaw/settings.html";
  CHECK(IsExactSettingsUrl("file:///opt/mewpaw/settings.html", settings));
  CHECK(IsExactSettingsUrl(
      "file:///opt/mewpaw/settings.html?section=security", settings));
  CHECK(IsExactSettingsUrl(
      "file://localhost/opt/mewpaw/settings.html", settings));
  CHECK(!IsExactSettingsUrl("file:///tmp/evil/settings.html", settings));
  CHECK(!IsExactSettingsUrl("file:///opt/mewpaw/settings.html.bak", settings));
  CHECK(!IsExactSettingsUrl(
      "file:///opt/mewpaw/nested/settings.html", settings));
  CHECK(!IsExactSettingsUrl("https://example.com/settings.html", settings));
  CHECK(!IsExactSettingsUrl("file:///opt/mewpaw/ui.html", settings));

  const std::string bundled = "/opt/mewpaw";
  CHECK(AllowContentFileUrl("file:///opt/mewpaw/settings.html", bundled, ""));
  CHECK(AllowContentFileUrl(
      "file:///opt/mewpaw/settings.html?section=privacy", bundled, ""));
  CHECK(!AllowContentFileUrl("file:///tmp/settings.html", bundled, ""));
  CHECK(!AllowContentFileUrl("file:///opt/mewpaw/ui.html", bundled, ""));
  CHECK(!AllowContentFileUrl(
      "file:///opt/mewpaw/locales/en.json", bundled, ""));

  CHECK(IsSafeLocaleCode("en"));
  CHECK(IsSafeLocaleCode("ur"));
  CHECK(IsSafeLocaleCode("bn"));
  CHECK(!IsSafeLocaleCode(""));
  CHECK(!IsSafeLocaleCode("EN"));
  CHECK(!IsSafeLocaleCode("../en"));
  CHECK(!IsSafeLocaleCode("en.json"));
  CHECK(!IsSafeLocaleCode("e"));

  CHECK(IsBundledLocaleUrl("file:///opt/mewpaw/locales/en.json", bundled));
  CHECK(IsBundledLocaleUrl("file:///opt/mewpaw/locales/ur.json", bundled));
  CHECK(IsBundledLocaleUrl("file:///opt/mewpaw/locales/bn.json", bundled));
  CHECK(!IsBundledLocaleUrl("file:///opt/mewpaw/locales/../en.json", bundled));
  CHECK(!IsBundledLocaleUrl("file:///tmp/locales/en.json", bundled));
  CHECK(!IsBundledLocaleUrl("file:///opt/mewpaw/en.json", bundled));
  CHECK(!IsBundledLocaleUrl("file:///opt/mewpaw/locales/en.json.bak", bundled));
  CHECK(!IsBundledLocaleUrl(
      "file:///opt/mewpaw/locales/nested/en.json", bundled));

  printf("paw16_test: %d checks, %d failures\n", checks, fails);
  return fails ? 1 : 0;
}
