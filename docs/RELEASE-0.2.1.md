# MewPaw 0.2.1 — startup fix, all OS

0.2.0 did not open on Windows: the installer and portable builds
blinked and closed. Root cause: the pinned browser engine (CEF 158)
no longer ships the old Windows sandbox library, so MewPaw's
fail-closed sandbox check refused to start. 0.2.1 fixes the launch
path on every platform and adds a packaged startup smoke test to CI
so a build that cannot start cannot ship again.

## What changed

- Windows: MewPaw now ships as the engine's bootstrap executable
  (`mewpaw.exe`) loading the client DLL (`mewpaw.dll`), which is how
  the engine sandbox works from CEF M138. App-local VC++ runtime,
  correct locale staging, visible startup error + log instead of a
  silent blink.
- macOS / Linux: same startup gate verified in CI against the
  packaged app (`--startup-check` must report the sandbox allows
  start); Linux locale staging fixed (was nested).
- Android / iOS: version aligned to 0.2.1; packaged launch checks
  added in CI (Android APK inspection, iOS simulator launch).
- Every platform is the same version: 0.2.1.

## Downloads

| Platform | Asset |
|---|---|
| Windows x64 | `MewPaw-Setup-0.2.1-Windows-x64.exe` (installer) + `MewPaw-0.2.1-Windows-x64-portable.zip` |
| macOS arm64 / x64 | `MewPaw-0.2.1-macOS-arm64.dmg` / `MewPaw-0.2.1-macOS-x64.dmg` |
| Linux amd64 | `MewPaw-0.2.1-Linux-amd64.deb` + `MewPaw-0.2.1-Linux-amd64.tar.gz` |
| Android | `MewPaw-0.2.1-Android-debug.apk` — **debug test build**, not a store release |
| iOS | `MewPaw-0.2.1-iOS-simulator-unsigned.zip` — **unsigned simulator only**, cannot install on a real iPhone |

Honest limits unchanged: Windows unsigned, macOS ad-hoc signed and
not notarised, Android debug, iOS simulator-only. Browse safe. Stay
private.
