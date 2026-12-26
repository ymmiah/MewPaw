# MewPaw 0.2.0 — all-OS release

*Browse safe. Stay private.*

MewPaw is the privacy-first browser by Mewlith: security and privacy
only — no VPN, no crypto wallet, no Rewards.

## What's new since 0.1.0

- Luxury Obsidian Gold design system with four synced themes
  (Obsidian Gold, Brushed Titanium, Porcelain Pearl, Emerald Vault),
  bespoke icons, horizontal/vertical/hybrid tabs, app menu,
  slide-over panels and a Ctrl+K command palette.
- Download Vault: resumable segmented downloads that resume from the
  exact byte offset (stuck at 25% resumes at 25%, not zero), ETag /
  Range verification, SHA-256 quarantine verdict before release.
- PawShield Pro: disposable sandbox tabs, pre-click link inspector,
  clipboard guard, lookalike-domain shield, silent Reject All,
  auto-expiring permissions, container lock, 1-click Burn Site,
  Copy Clean URL, per-container proxy, encrypted DNS (DoH) with
  strict mode.
- Accessibility & Smart Listen, Document & Print Studio, Student
  Suite, and Developer Suite with `mewpaw://doctor`.
- Full-tab `mewpaw://settings` and dynamic language loading
  (English, Urdu with RTL, Bangla) with live switching.
- Security hardening phases: isolated IPC, exact bundled-path
  allowlisting, strict content security policy, per-tab network
  state, interactive permission prompts, HTTPS-Only interstitial.

## Downloads

| Platform | File |
|---|---|
| Windows x64 | `MewPaw-Setup-0.2.0-Windows-x64.exe` (installer) + `MewPaw-0.2.0-Windows-x64-portable.zip` |
| macOS arm64 / x64 | `MewPaw-0.2.0-macOS-arm64.dmg` / `MewPaw-0.2.0-macOS-x64.dmg` |
| Linux amd64 | `MewPaw-0.2.0-Linux-amd64.deb` + `MewPaw-0.2.0-Linux-amd64.tar.gz` |
| Android | `MewPaw-0.2.0-Android-debug.apk` — **debug test build**, not a store release |
| iOS | `MewPaw-0.2.0-iOS-simulator-unsigned.zip` — **unsigned simulator only**, cannot install on a real iPhone |

Verify downloads against `SHA256SUMS.txt`.

## Honest limits — read before installing

- **Windows build is unsigned**: SmartScreen will say "Unknown
  publisher". **macOS build is ad-hoc signed, not notarised**:
  Gatekeeper warning expected (right-click → Open).
- **Android is a debug APK** for testing; it is not Play-ready.
- **iOS is an unsigned simulator build**; a real iPhone needs Apple
  signing / TestFlight, which is not in this release.
- Sandbox-on runtime and mobile real-device verification are still
  pending on real hardware.
- Update manifest is signed offline; install step is manual and
  never silent.

Licence: AGPL-3.0-only (commercial licensing available from Mewlith).
