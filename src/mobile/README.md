# MewPaw mobile shells

Same design, same logo, same three themes (Midnight / Cloud / Electric
Violet), same icon language and silk scroller as desktop. Layout follows
the mobile concept: top MewPaw + address + PawShield bar, Ask AutoMoto
pill, bottom Tabs / Share / PawShield / More bar.

## Research comparison (done before building)

### Android engine

| Option | Cost / licence | Verdict |
|---|---|---|
| System Chromium-based WebView | Free, platform-updated, request interception (`shouldInterceptRequest`), safe-browsing hook | **Chosen** — real Chromium engine, patched by the platform, no fork burden |
| Alternative embeddable engine (non-Chromium) | Free, large binary, own update train | Rejected — second engine to maintain, weaker interception |
| Full Chromium fork | Free licence, permanent rebase/security team | Rejected — same verdict as desktop |
| Custom Tabs only | Free | Rejected — no PawShield control, not a browser |

Honest Android limits: blocking is request-level (no cosmetic scriptlets
beyond injected CSS, no farbling), WebView version depends on the
device, containers have no engine-profile cookie isolation (labelled).

### iOS engine

| Option | Cost / licence | Verdict |
|---|---|---|
| System web view + content rule lists | Free, platform-patched, 150,000 rules per list (chunked, compile-once, hash-keyed) | **Chosen** — the only general route on the platform |
| Alternative engine entitlement (one region only) | Separate app, heavy conformance programme | Rejected for v1 — fork-scale commitment |
| Full fork | Not permitted generally | Rejected |

Honest iOS limits, labelled in-app as **reduced PawShield**: no
per-request callback (so no exact blocked counts — never faked), no
CNAME uncloaking, no farbling, no installable extensions (user
content scripts instead, labelled), no agent devtools on human tabs. Private tabs use a memory-only data store destroyed with
the tab.

## What is in each shell

- **Android** (`src/android/`): Kotlin, tabs, address pill, PawShield
  request blocking + cosmetic hiding, anti-phishing interstitial,
  downloads quarantine with verdict + SHA-256, vault behind biometric
  unlock (key in hardware-backed keystore where available), Ask
  AutoMoto local summary, theme-cycling icons and silk scrollbar.
- **iOS** (`src/ios/`): Swift, tabs, address pill, content rule lists
  (chunked under the 150,000 cap), private memory-only tabs,
  anti-phishing interstitial, download quarantine, vault + passkey
  hooks behind biometric unlock, Ask AutoMoto local summary,
  theme-tinted icons and silk scroll indicator.

## Build

CI workflows `android-build.yml` (APK artifact) and `ios-build.yml`
(simulator build, unsigned) build both shells. The logo binary is
copied from the existing repo asset at build time so the same logo
ships everywhere without a second copy in source control.


## Parity (in main)

Library (bookmarks/history/private/session), desktop-compatible
encrypted sync file, containers + shred, fingerprint
Standard/Strong/Maximum, backup + optional PIN + erase, and
Report problem on both platforms; extensions host subset on
Android, user content scripts on iOS. Full table and honest
limits: `docs/MOBILE-PARITY.md`. Error reporting:
`docs/ERROR-REPORT.md`.
