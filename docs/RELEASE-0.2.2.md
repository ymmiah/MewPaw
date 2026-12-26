# MewPaw 0.2.2 — security hardening and shell fixes

Prepared release notes. Assets appear when v0.2.2 is published.

Publisher: Yasin Mohammed Miah (@ymmiah on GitHub). Windows: install
from the Microsoft Store for a Microsoft-signed install with no
SmartScreen warning:
https://apps.microsoft.com/detail/9PB5PTFZ470Q

The direct .exe below is unsigned and Windows will show Unknown
publisher until code signing is in place. The installer version info
names the publisher and source repository so the download can be
verified against this project:
https://github.com/ymmiah/MewPaw

Made by Yasin Mohammed Miah (GitHub: @ymmiah). Open source
AGPL-3.0-only: https://github.com/ymmiah/MewPaw

Copyright (c) 2026 Yasin Mohammed Miah

Age ratings for MewPaw are live on the Microsoft Store.

## What changed since 0.2.1

- Address bar fixed: opening the shield or app-menu overlay no longer
  scrolls the tabs and address bar out of view, and the overlay is no
  longer clipped to the top shell height.
- Slide-over panels fixed: document, developer, settings, downloads,
  library and report panels are no longer hidden by mis-nested markup.
- Extension storage, host matching and agent approval hardened.
- Phishing warning, frame checks and private contexts hardened.
- Download cookies scoped to origin; quarantine broadcast protected.
- Hostile vault/sync imports capped; password export requires opt-in.
- Download integrity, overflow handling, limits and bounded retries.
- Quarantine identity, verified-release and download race guards.
- CI de-duplicated so pull-request checks run once, not twice.
- Every platform is the same version: 0.2.2. Microsoft Store package
  version: 1.2.2.0, PublisherDisplayName `ymmiah`.
- Windows packaging: `mewpaw.exe` is stamped with MewPaw VersionInfo
  (the CEF bootstrap was still labelled `bootstrap.exe`). NSIS uses
  zlib instead of SOLID lzma. CI verifies PE identity, silent
  install, `--startup-check`, and a Defender `MpCmdRun` scan before
  artifacts upload. Direct `.exe` builds remain unsigned until
  signing secrets exist; Store MSIX stays the Microsoft-signed path.

## Downloads (when published)

| Platform | Asset |
|---|---|
| Windows x64 | Microsoft Store (signed, recommended), or `MewPaw-Setup-0.2.2-Windows-x64.exe` (installer, unsigned) + `MewPaw-0.2.2-Windows-x64-portable.zip` |
| macOS arm64 / x64 | `MewPaw-0.2.2-macOS-arm64.dmg` / `MewPaw-0.2.2-macOS-x64.dmg` |
| Linux amd64 | `MewPaw-0.2.2-Linux-amd64.deb` + `MewPaw-0.2.2-Linux-amd64.tar.gz` |
| Android | `MewPaw-0.2.2-Android-debug.apk` — **debug test build**, not a store release |
| iOS | `MewPaw-0.2.2-iOS-simulator-unsigned.zip` — **unsigned simulator only**, cannot install on a real iPhone |

Honest limits unchanged: direct Windows download unsigned (Store
install is Microsoft-signed), macOS ad-hoc signed and not notarised,
Android debug, iOS simulator-only. DNS-rebinding protection is a
mitigation, not pinned transport. Browse safe. Stay private.
