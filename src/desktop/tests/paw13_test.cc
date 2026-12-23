// PAW-13 Phase 1 regression tests: isolated IPC helpers, exact shell
// URL / file:// containment, and download redirect host validation.
#include "../download_guard.h"
#include "../ipc.h"
#include "../shell_url.h"
#include "../../core/security/security_core.h"

#include <cstdio>
#include <string>

static int fails = 0, checks = 0;
#define CHECK(cond) do { checks++; if (!(cond)) { fails++; \
  printf("FAIL %s:%d %s\n", __FILE__, __LINE__, #cond); } } while (0)

int main() {
  using namespace mewpaw;

  // --- S1 IPC helpers: forged titles never count as commands ---
  CHECK(ipc::IsKind("SLEEP"));
  CHECK(ipc::IsKind("GRAB"));
  CHECK(ipc::IsKind("AGENT"));
  CHECK(!ipc::IsKind("EVAL"));
  CHECK(!ipc::IsKind(""));
  CHECK(ipc::PayloadAllowed("LINK", "https://example.com"));
  CHECK(!ipc::PayloadAllowed("NOPE", "x"));
  CHECK(ipc::IsLegacyTitleCommand("MEWPAW_abcd_SLEEP:{}"));
  CHECK(ipc::IsLegacyTitleCommand("MEWPAW_SLEEP:x"));
  CHECK(!ipc::IsLegacyTitleCommand("MEWPAW_FP_SCORE:12:standard"));
  CHECK(!ipc::IsLegacyTitleCommand("Example Domain"));
  ipc::Sender ok{true, true, false, false};
  CHECK(ipc::AcceptContentIpc(ok, "SLEEP", "{}"));
  CHECK(!ipc::AcceptContentIpc(ok, "AGENT", "{}"));  // agent tab only
  ipc::Sender shell{true, true, true, false};
  CHECK(!ipc::AcceptContentIpc(shell, "SLEEP", "{}"));
  ipc::Sender iframe{true, false, false, false};
  CHECK(!ipc::AcceptContentIpc(iframe, "LINK", "https://x"));
  ipc::Sender forged{false, true, false, false};
  CHECK(!ipc::AcceptContentIpc(forged, "GRAB", "https://evil"));
  ipc::Sender agent{true, true, false, true};
  CHECK(ipc::AcceptContentIpc(agent, "AGENT", "page"));
  CHECK(!ipc::AcceptContentIpc(agent, "VIDEO", "x"));
  CHECK(ipc::GrabJs().find("document.title") == std::string::npos);
  CHECK(ipc::SleepJs().find("document.title") == std::string::npos);
  CHECK(ipc::AgentReadJs().find("document.title=") == std::string::npos);
  CHECK(ipc::PasskeyJs().find("document.title") == std::string::npos);
  CHECK(ipc::VideoDetectJs().find("document.title") == std::string::npos);
  CHECK(ipc::ProtectJs().find("document.title") == std::string::npos);

  // --- S2 exact shell URL, never a /ui.html suffix ---
  const std::string ui = "/opt/mewpaw/ui.html";
  CHECK(shell::IsExactShellUrl("file:///opt/mewpaw/ui.html", ui));
  CHECK(shell::IsExactShellUrl("file:///opt/mewpaw/ui.html?theme=midnight", ui));
  CHECK(shell::IsExactShellUrl("file://localhost/opt/mewpaw/ui.html", ui));
  CHECK(!shell::IsExactShellUrl("file:///tmp/evil/ui.html", ui));
  CHECK(!shell::IsExactShellUrl("file:///opt/mewpaw/ui.html.bak", ui));
  CHECK(!shell::IsExactShellUrl("file:///opt/mewpaw/../mewpaw/other/ui.html", ui));
  CHECK(!shell::IsExactShellUrl("https://example.com/ui.html", ui));
  CHECK(!shell::IsExactShellUrl("file:///opt/mewpaw/start.html", ui));

  // interstitial recognised only at the exact bundled path;
  // forged copies (downloaded/extension/.bak) must not mint a
  // Proceed exemption.
  const std::string inter = "/opt/mewpaw/interstitial.html";
  CHECK(shell::IsExactShellUrl(
      "file:///opt/mewpaw/interstitial.html?token=abc", inter));
  CHECK(!shell::IsExactShellUrl("file:///tmp/evil/interstitial.html", inter));
  CHECK(!shell::IsExactShellUrl(
      "file:///home/user/.mewpaw/extensions/evil/interstitial.html?url=x",
      inter));
  CHECK(!shell::IsExactShellUrl(
      "file:///opt/mewpaw/interstitial.html.bak", inter));
  CHECK(!shell::IsExactShellUrl(
      "file:///opt/mewpaw/sub/interstitial.html", inter));
  CHECK(!shell::IsExactShellUrl(
      "https://example.com/interstitial.html", inter));

  const std::string bundled = "/opt/mewpaw";
  CHECK(shell::AllowContentFileUrl("file:///opt/mewpaw/start.html", bundled, ""));
  CHECK(shell::AllowContentFileUrl(
      "file:///opt/mewpaw/interstitial.html?url=x", bundled, ""));
  CHECK(!shell::AllowContentFileUrl("file:///etc/passwd", bundled, ""));
  CHECK(!shell::AllowContentFileUrl("file:///tmp/ui.html", bundled, ""));
  CHECK(!shell::AllowContentFileUrl("file:///opt/mewpaw/ui.html", bundled, ""));
  CHECK(!shell::AllowContentFileUrl("file:///opt/mewpaw/secrets/start.html",
                                    bundled, ""));
  CHECK(shell::AllowContentFileUrl(
      "file:///home/user/.mewpaw/extensions/paw-note/popup.html", bundled,
      "/home/user/.mewpaw/extensions"));
  CHECK(!shell::AllowContentFileUrl(
      "file:///home/user/.mewpaw/extensions/../vault.txt", bundled,
      "/home/user/.mewpaw/extensions"));

  CHECK(sec::ClassifyNavigationScheme("https://example.com/") ==
        sec::ExternalProtocolDecision::Internal);
  CHECK(sec::ClassifyNavigationScheme("file:///etc/passwd") ==
        sec::ExternalProtocolDecision::Refuse);
  CHECK(sec::ClassifyNavigationScheme("file:///opt/mewpaw/start.html") ==
        sec::ExternalProtocolDecision::Refuse);
  CHECK(!sec::IsInternalBrowseScheme("file"));

  // --- S3 redirect hop validation ---
  CHECK(IsRedirectStatus(301) && IsRedirectStatus(302) &&
        IsRedirectStatus(303) && IsRedirectStatus(307) &&
        IsRedirectStatus(308));
  CHECK(!IsRedirectStatus(200) && !IsRedirectStatus(304));
  CHECK(JoinRedirectUrl("https://cdn.example/a/b", "https://cdn.example/c") ==
        "https://cdn.example/c");
  CHECK(JoinRedirectUrl("https://cdn.example/a/b", "/secret") ==
        "https://cdn.example/secret");
  CHECK(JoinRedirectUrl("https://cdn.example/a/b", "c.zip") ==
        "https://cdn.example/a/c.zip");
  CHECK(DownloadUrlBlocked("https://127.0.0.1/x", false));
  CHECK(DownloadUrlBlocked("http://192.168.0.9/x", false));
  CHECK(DownloadUrlBlocked("https://[::1]/x", false));
  CHECK(DownloadUrlBlocked("https://[::ffff:127.0.0.1]/x", false));
  CHECK(DownloadUrlBlocked("https://[::ffff:c0a8:1]/x", false));  // 192.168.0.1
  CHECK(DownloadUrlBlocked("http://169.254.169.254/latest", false));
  CHECK(DownloadUrlBlocked("https://localhost/x", false));
  CHECK(!DownloadUrlBlocked("https://example.com/file.zip", false));
  CHECK(RedirectHopBlocked("https://cdn.example/file",
                           "http://127.0.0.1/admin", false));
  CHECK(RedirectHopBlocked("https://cdn.example/file",
                           "http://[::ffff:10.0.0.5]/x", false));
  CHECK(!RedirectHopBlocked("https://cdn.example/file",
                            "https://cdn.example/file2", false));
  CHECK(DownloadUrlBlocked("file:///etc/passwd", false));
  // download gate sees intranet spellings too.
  CHECK(DownloadUrlBlocked("http://printer.lan/x", false));
  CHECK(DownloadUrlBlocked("http://nas/x", false));
  CHECK(DownloadUrlBlocked("http://host.home.arpa/x", false));
  CHECK(!DownloadUrlBlocked("https://example.lan.com/x", false));
  // PrivateNetworkBlocked matrix (public initiator, local target).
  CHECK(PrivateNetworkBlocked("example.com", "http://192.168.1.1/"));
  CHECK(PrivateNetworkBlocked("example.com", "http://printer.lan/"));
  CHECK(PrivateNetworkBlocked("example.com", "http://nas/"));
  CHECK(PrivateNetworkBlocked("example.com", "http://0x7f000001/"));
  CHECK(PrivateNetworkBlocked("example.com", "http://2130706433/"));
  CHECK(PrivateNetworkBlocked("example.com", "http://0177.0.0.1/"));
  CHECK(PrivateNetworkBlocked("example.com", "http://[::1]/"));
  CHECK(PrivateNetworkBlocked("app.example.com",
                              "http://192.168.1.1/"));  // no same-site pass
  CHECK(!PrivateNetworkBlocked("192.168.1.1", "http://192.168.1.2/"));
  CHECK(!PrivateNetworkBlocked("printer.lan", "http://nas/"));
  CHECK(!PrivateNetworkBlocked("example.com", "https://example.com/"));
  CHECK(!PrivateNetworkBlocked("example.com", "https://cdn.example.net/"));
  CHECK(!PrivateNetworkBlocked("", "http://192.168.1.1/"));  // typed/file
  // Documented residual: public-spelling same-site name is allowed
  // by spelling; resolved-private needs the phase-2 resolver gate.
  CHECK(!PrivateNetworkBlocked("app.example.com",
                               "http://nas.example.com/"));
  // protocol-relative, userinfo and non-http(s) redirect hops.
  CHECK(RedirectHopBlocked("https://cdn.example/file", "//127.0.0.1/admin", false));
  CHECK(RedirectHopBlocked("https://cdn.example/file",
                           "http://user@192.168.1.1/x", false));
  CHECK(RedirectHopBlocked("https://cdn.example/file", "file:///etc/passwd", false));
  // mixed public+private answers fail closed.
  CHECK(AnyResolvedPrivate({}));                              // no answer: fail closed
  CHECK(AnyResolvedPrivate({"93.184.216.34", "127.0.0.1"}));  // mixed: blocked
  CHECK(AnyResolvedPrivate({"10.0.0.5"}));
  CHECK(AnyResolvedPrivate({"::ffff:192.168.0.1"}));
  CHECK(AnyResolvedPrivate({""}));
  CHECK(!AnyResolvedPrivate({"93.184.216.34", "2606:2800:220:1:248:1893:25c8:1946"}));
  // localhost resolves privately; fail closed even when the name is not a literal.
  CHECK(ResolvedHostIsPrivate("localhost"));
  CHECK(ResolvedHostIsPrivate("127.0.0.1"));

  printf("paw13_test: %d checks, %d failures\n", checks, fails);
  return fails ? 1 : 0;
}
