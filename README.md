<div align="center">

<img src="docs/assets/hero.svg" alt="MewPaw — Browse safe. Stay private." width="100%" />

[![Release v0.2.1](https://img.shields.io/badge/release-v0.2.1-8B5CF6?style=for-the-badge)](https://github.com/ymmiah/MewPaw/releases/tag/v0.2.1)
[![Licence AGPL-3.0-only](https://img.shields.io/badge/licence-AGPL--3.0--only-0D1117?style=for-the-badge)](LICENSE)
[![Telemetry none](https://img.shields.io/badge/telemetry-none-8B5CF6?style=for-the-badge)](#privacy-by-design)
[![Account not required](https://img.shields.io/badge/account-not%20required-0D1117?style=for-the-badge)](#privacy-by-design)
[![Platforms](https://img.shields.io/badge/desktop-Windows%20%7C%20macOS%20%7C%20Linux-8B5CF6?style=for-the-badge)](#download-mewpaw-020)

**[Download](#download-mewpaw-020)** ·
**[Screenshots](#see-it)** ·
**[PawShield](#pawshield)** ·
**[Features](#features)** ·
**[Security](#security-in-layers)** ·
**[AutoMoto + MAP](#automoto-and-the-agent-language)** ·
**[Architecture](#architecture)** ·
**[Roadmap](#roadmap)** ·
**[Honest limits](#honest-limits)** ·
**[Build](#build-and-test)**

</div>

Made by **Yasin Mohammed Miah** (GitHub: [@ymmiah](https://github.com/ymmiah)).
Open source AGPL-3.0-only: https://github.com/ymmiah/MewPaw

> [!IMPORTANT]
> **Windows: install from the [Microsoft Store](https://apps.microsoft.com/detail/9PB5PTFZ470Q)
> for a Microsoft-signed install with no SmartScreen warning.**
> **MewPaw 0.2.1 is released for Windows, macOS, Linux, Android (debug
> APK) and iOS (unsigned simulator only).** Windows is unsigned and macOS
> is ad-hoc signed, not notarised — your operating system will warn you,
> and this page says so plainly. Nothing is marketed as working until it
> is verified.

---

## Icon pack

One unified SVG icon pack (`src/design/icons.svg`, spec in `src/design/ICONS.md`) across the whole shell — arrows, refresh, settings gear, tabs, dock tools, PawShield, vault, downloads, agent. Icons are `currentColor` and change with the theme: gold on Obsidian Gold, silver on Brushed Titanium, deep gold on Porcelain Pearl, emerald on Emerald Vault.

## Download MewPaw 0.2.1

| Platform | Download | Size |
|---|---|---:|
| 🪟 Windows x64 — installer | [**MewPaw-Setup-0.2.1-Windows-x64.exe**](https://github.com/ymmiah/MewPaw/releases/download/v0.2.1/MewPaw-Setup-0.2.1-Windows-x64.exe) | see release |
| 🪟 Windows x64 — portable | [MewPaw-0.2.1-Windows-x64-portable.zip](https://github.com/ymmiah/MewPaw/releases/download/v0.2.1/MewPaw-0.2.1-Windows-x64-portable.zip) | see release |
| 🍎 macOS arm64 | [**MewPaw-0.2.1-macOS-arm64.dmg**](https://github.com/ymmiah/MewPaw/releases/download/v0.2.1/MewPaw-0.2.1-macOS-arm64.dmg) | see release |
| 🍎 macOS Intel | [**MewPaw-0.2.1-macOS-x64.dmg**](https://github.com/ymmiah/MewPaw/releases/download/v0.2.1/MewPaw-0.2.1-macOS-x64.dmg) | see release |
| 🐧 Linux amd64 — package | [**MewPaw-0.2.1-Linux-amd64.deb**](https://github.com/ymmiah/MewPaw/releases/download/v0.2.1/MewPaw-0.2.1-Linux-amd64.deb) | see release |
| 🐧 Linux amd64 — archive | [MewPaw-0.2.1-Linux-amd64.tar.gz](https://github.com/ymmiah/MewPaw/releases/download/v0.2.1/MewPaw-0.2.1-Linux-amd64.tar.gz) | see release |
| 🤖 Android — debug APK (test build) | [MewPaw-0.2.1-Android-debug.apk](https://github.com/ymmiah/MewPaw/releases/download/v0.2.1/MewPaw-0.2.1-Android-debug.apk) | see release |
| 📱 iOS — unsigned simulator only (not installable on a real iPhone) | [MewPaw-0.2.1-iOS-simulator-unsigned.zip](https://github.com/ymmiah/MewPaw/releases/download/v0.2.1/MewPaw-0.2.1-iOS-simulator-unsigned.zip) | see release |
| ✅ Checksums | [SHA256SUMS.txt](https://github.com/ymmiah/MewPaw/releases/download/v0.2.1/SHA256SUMS.txt) | see release |

Full release notes: [`docs/RELEASE-0.2.1.md`](docs/RELEASE-0.2.1.md) ·
All releases: [github.com/ymmiah/MewPaw/releases](https://github.com/ymmiah/MewPaw/releases)

**Verify before you run it.** Download `SHA256SUMS.txt` beside your file
and compare the hash. If they differ, do not run the file.

---

## See it

One design, one logo, four Luxury Obsidian Gold themes — **Obsidian
Gold / Brushed Titanium / Porcelain Pearl / Emerald Vault** — on every
desktop operating system.

<table>
  <tr>
    <td align="center"><img src="src/desktop/screenshot-auditfix-interstitial-obsidian-gold.png" alt="MewPaw in the Obsidian Gold theme" /><br /><b>Obsidian Gold</b></td>
    <td align="center"><img src="src/desktop/screenshot-auditfix-interstitial-brushed-titanium.png" alt="MewPaw in the Brushed Titanium theme" /><br /><b>Brushed Titanium</b></td>
    <td align="center"><img src="src/desktop/screenshot-auditfix-interstitial-porcelain-pearl.png" alt="MewPaw in the Porcelain Pearl theme" /><br /><b>Porcelain Pearl</b></td>
    <td align="center"><img src="src/desktop/screenshot-auditfix-interstitial-emerald-vault.png" alt="MewPaw in the Emerald Vault theme" /><br /><b>Emerald Vault</b></td>
  </tr>
  <tr>
    <td align="center"><img src="src/desktop/screenshot-auditfix-palette-obsidian-gold.png" alt="Command palette in Obsidian Gold" /><br /><b>Command palette</b></td>
    <td align="center"><img src="src/desktop/settings-obsidian.png" alt="Full-tab settings in Obsidian Gold" /><br /><b>Settings</b></td>
    <td align="center"><img src="src/desktop/settings-porcelain.png" alt="Full-tab settings in Porcelain Pearl" /><br /><b>Settings — light</b></td>
    <td align="center"><img src="src/desktop/screenshot-paw02-shield-emerald.png" alt="PawShield panel in Emerald Vault" /><br /><b>PawShield</b></td>
  </tr>
</table>

| Theme | Surface | Accent |
|---|---|---|
| **Obsidian Gold** | `#090A0D` | `#D4AF6A` |
| **Brushed Titanium** | `#0E1013` | `#C9CDD4` |
| **Porcelain Pearl** | `#F4F1EA` | `#9A7B3C` |
| **Emerald Vault** | `#07110D` | `#3FBF8A` |

Design tokens are the single source of truth:
[`src/design/tokens.json`](src/design/tokens.json) ·
[`src/design/DESIGN.md`](src/design/DESIGN.md)

---

## PawShield

PawShield is MewPaw's built-in security system. One badge in the address
bar opens a **brief panel for the website you are on**: protection score,
what was blocked, and toggles to turn tracking, ads, fingerprinting,
cookies or scripts off **for that site only** — remembered per domain,
one tap to restore.

| Level | What it does | Best for |
|---|---|---|
| **Standard** | Ad/tracker blocking, cross-site cookie blocking + partitioning, HTTPS-first, tracking-parameter stripping, referrer trimming, consent-popup blocking | Everyday browsing |
| **Strong** | Standard, plus aggressive first-party blocking, fingerprint reduction, network-leak guards, encrypted DNS with no silent fallback, prefetch off, sensor/battery access gated, one-tap site-data shredding | Privacy-conscious browsing |
| **Maximum** | Strong, plus uniformity fingerprinting, JavaScript off / click-to-play, canvas and graphics readback blocked, permanent private mode, download quarantine, extension lockdown | High-risk situations — some sites will break, one tap downgrades |

**Always on:** strict site isolation, sandboxed rendering, no remote
debugging in the human profile, signed updates, no telemetry, encrypted
vault, local phishing checks first.

Filter-list updates are **signature-verified against a pinned key** —
unsigned or tampered lists are refused, and the previous list stays in
place.

---

## Features

| | |
|---|---|
| 🛡️ **PawShield** | Ad/tracker blocking, cookie partitioning, HTTPS-first, per-site brief panel with tracking on/off per website |
| 🎣 **Anti-phishing** | Lookalike-domain detection, newly-registered-domain warnings, plain-language warning page with one tap to the real site |
| ⬇️ **Download manager** | Segmented downloads, search/filter/sort, bulk pause/resume/cancel, mirrors with automatic fallback, import/export lists, category rules, open file/folder, copy link/hash, ETA, aggregate bandwidth graph, quarantine verdict before release |
| 🎬 **Download video** | Floating popup on supported media with quality/audio/subtitle choices; protected streams refused plainly, no circumvention |
| 🖐️ **Fingerprint reduction** | Per-site Strong/Maximum: canvas/WebGL/audio noise or block, generic GPU, bucketed hardware, letterbox/UTC/WebRTC-off Maximum, measured test page (66→72→77); injected protection is detectable, true farbling needs an engine fork |
| 🤖 **AutoMoto built in** | Typed tools only, separate sandbox profile, approval before click/type/submit/pay/send/delete/upload, audit replay |
| 🗣️ **MAP agent language** | Agents talk in a typed, encrypted protocol the owner can always audit |
| 🗂️ **Containers + Shred** | Named identities (Personal/Work/Banking/Shopping + your own) with separate cookies/storage/cache/sign-ins, site assignment, right-click open-in-container; one-tap shred per site/container and New Identity wipe, confirmation first |
| 🔎 **Private search** | Engine picker with honest who-sees-the-query labels, separate private-tab engine, POST search where offered, on-device My web search, suggestions off by default and never in private tabs — see [docs/SEARCH.md](docs/SEARCH.md) |
| 🔖 **Library + sync** | Bookmarks with folders, history, omnibox suggestions, session restore, private tabs never recorded; end-to-end encrypted sync, no account, vault excluded |
| 🔐 **Vault** | Encrypted vault, auto-lock, unlock rate-limit, origin-bound autofill, encrypted backup |
| 🧰 **Built-in tools** | Eyedropper, site-technology inspector, network log, screenshot, magnifier, reader — hideable dock |
| 🔄 **Signed updates** | Signature + hash verified before offer, Update/Later/Skip, never silent install |
| 🚪 **Blocked-site handoff** | One tap to open a page in your default browser — no cookies or passwords copied |
| ♿ **Accessible** | Reader view, magnifier, reduced-motion support |

**Deliberately not included:** 🚫 no VPN · 🚫 no crypto wallet ·
🚫 no Rewards. MewPaw focuses on **security and privacy only**.

### Anti-phishing, in plain language

Fake login pages are how people lose accounts. MewPaw checks the address
before you type a password: letter-swap lookalikes, typos, brand-plus-
"login" combinations, wrong endings, lookalike characters from other
alphabets, and spoofs that hide the real host in front of an `@` or as a
subdomain. A login page on a domain registered days ago gets a
full-page warning:

> ⚠️ *"This domain was registered 2 days ago. Careful — do not enter
> your password here."*

Age alone never blocks a genuine new website — it takes a login form or
brand claim too, so real new businesses are not punished.

### Downloads that never bypass security

Segmented multi-connection downloads with pause/resume, queue, scheduler
and retry — and every file passes the **PawShield quarantine verdict**
before release: double extensions, programs disguised as documents,
macro documents, smuggled web pages, disk images and hash mismatches are
held back with a plain-language verdict. Speed never bypasses security.

---

## Security in layers

<div align="center">
<img src="docs/assets/security-layers.svg" alt="MewPaw security layers" width="100%" />
</div>

Two independent security audit rounds are included in 0.1.0. They found
and fixed real holes — a native-bridge exposure any website could reach,
shell script injection through page titles, an agent path into the human
profile, and vault fill without origin binding — then a second round
closed agent redirect bypasses, unsigned filter lists, message-channel
spoofing and supply-chain hash pinning. Exploit tests cover these paths
(67/67). **Do not share builds from before those fixes.**

---

## AutoMoto and the agent language

AutoMoto, the AI agent by Mewlith, can drive MewPaw live — inside a
sandbox, with receipts:

- **Typed tools only** — navigate, read, click, type, scroll, screenshot,
  download. No raw browser control, no script evaluation, no vault tool.
- **Separate in-memory sandbox profile** — no human cookies or history,
  nothing persisted.
- **Approval before consequences** — submit, pay, send, delete and
  upload stop for your tap, including disguised pay/delete/password
  clicks judged on the real page element.
- **Page content is data, not instructions** — hidden-text injection is
  scanned and flagged; per-task host allowlist; kill switch; audit log
  with replay.

<div align="center">
<img src="docs/assets/map.svg" alt="MAP — Mewlith Agent Protocol" width="100%" />
</div>

**MAP (Mewlith Agent Protocol)** is how Mewlith agents talk to each
other: typed messages instead of free-text chat, serious payloads
authenticated-encrypted with forward secrecy, device pairing by short
code, live revoke — and **the owner's audit key is always a recipient**,
so every message renders to plain English for you. There is no secret
channel hidden from the owner. Spec: [`src/map/README.md`](src/map/README.md)

---

## Architecture

<div align="center">
<img src="docs/assets/architecture.svg" alt="MewPaw architecture" width="100%" />
</div>

| Area | Where |
|---|---|
| Desktop browser | [`src/desktop/`](src/desktop) |
| PawShield core | [`src/pawshield/`](src/pawshield) |
| Agent language (MAP) | [`src/map/`](src/map) |
| Design system | [`src/design/`](src/design) |
| Shell prototype | [`app/`](app) |
| Packaging | [`packaging/`](packaging) |
| Signing + rotation | [`docs/SIGNING.md`](docs/SIGNING.md) |

---

## Privacy by design

- **No telemetry. No account required.** Nothing to phone home with.
- **Local-first AI** — page questions answered on your machine; a
  configurable local endpoint, with an offline/local summary labelled
  when none is set.
- **Vault the model can't see** — credentials fill forms only on your
  tap, only on the exact site they belong to, never revealed to the AI.
- **Deny by default** — media access, permission prompts, certificate
  errors and automatic credentials are refused unless you decide
  otherwise.
- **Encrypted backup** — your data in an encrypted file you control.

---

## Platforms

| Platform | Status |
|---|---|
| 🪟 Windows x64 | ✅ **0.2.1 released** — installer + portable, unsigned (labelled) |
| 🍎 macOS arm64 / x64 | ✅ **0.2.1 released** — DMG, ad-hoc signed, not notarised (labelled) |
| 🐧 Linux amd64 | ✅ **0.2.1 released** — package + archive |
| 🤖 Android | 🧪 Native shell with desktop parity in main (`src/android/`) — library, encrypted sync, containers, fingerprint levels, extensions subset, report problem; APK from CI, device verification pending |
| 📱 iOS | 🧪 Native shell with desktop parity in main (`src/ios/`) — library, encrypted sync, containers, fingerprint levels, user content scripts, report problem; simulator build unsigned, reduced PawShield labelled in-app, never faked |

Same branding, same logo, same four themes, same sounds and layout on
every operating system; platform adaptations only where the operating
system requires them.

---

## Roadmap

<div align="center">
<img src="docs/assets/roadmap.svg" alt="MewPaw roadmap" width="100%" />
</div>

| Phase | Work | Gate |
|---|---|---|
| ✅ **0.2** | All-OS release — four Luxury Obsidian Gold themes, PawShield Pro, resumable downloads, full-tab settings, dynamic i18n | Installers + checksums verified |
| ✅ **0.1** | Desktop release — PawShield, vault, downloads, agent, MAP | Installers + checksums verified |
| 🔄 **Next** | Real-device verification (desktop sandbox, Android, iOS) | Evidence per platform |
| ⏳ **Then** | Sandbox-on verification on real devices, passkey ceremony, live domain-age lookup | Evidence per platform |
| ✅ **Done in main** | Bookmarks/history + encrypted sync, containers + shred, fingerprint Strong/Maximum, extensions host, advanced uninstaller, mobile parity, report problem, private search picker | Released in v0.2.0 |
| 🛡️ **Gate** | Independent security review | Before any "maximum" claim |

---

## Honest limits

Read this before installing — it is part of the product:

- **Windows build is unsigned** — expect an "unknown publisher" warning.
  **macOS build is ad-hoc signed, not notarised** — expect a warning
  (right-click → Open). Code signing activates when signing secrets are
  configured; nothing here claims otherwise.
- **Sandbox-on runtime still needs verification on a real Windows PC
  and Mac** (pages loading sandboxed). The sandbox fails closed and
  labels itself; the only unsandboxed path is an explicit developer
  override, labelled in the PawShield panel.
- **Android is a debug APK and iOS is an unsigned simulator build in 0.2.1** (both labelled in the release); real-device verification and store signing are still pending. Mobile parity limits (Android container isolation, iOS extensions) are labelled in `docs/MOBILE-PARITY.md`.
- **Filter list is curated from permissively licensed sources**
  (137k rules, signed, daily signed auto-update; share-alike lists
  were rejected for licence reasons — see `docs/FILTER-LISTS.md`).
  **Domain age is a live registry (RDAP) lookup** of the domain name
  only, cached; unknown is labelled unknown, never guessed.
- **Passkey probe is built; real-device ceremony is unverified.**
  Private keys stay with your device — MewPaw never sees them.
- **Update install step is manual by design.** Manifests are
  signature-verified; MewPaw never installs silently.
- Publisher signature on downloads is **not verified yet** — the
  quarantine verdict says so.
- **Extensions**: own host (the engine has no extension API) —
  unpacked MV3/MV2, .crx/.zip with plain-English permission prompt,
  content scripts, popup/options, isolated storage, private off by
  default. Background workers are declared but not run and most
  chrome.* APIs beyond storage/runtime basics are unavailable —
  see `docs/EXTENSIONS.md`.
- **Report problem** is built into desktop, Android and iOS: redacted
  error log, preview/edit, opt-in site/screenshot, consent first —
  see `docs/ERROR-REPORT.md`.
- Codecs and protected-media playback are **not claimed**. Where a
  tool is a basic version, the panel labels it.

Feature-by-feature evidence: [`app/FEATURES.md`](app/FEATURES.md).
Every advertised feature must be verified working on that platform
before release — that is a release rule, not a slogan.

---

## Build and test

**Shell prototype** (no install needed):

```bash
python3 app/server.py
# open http://127.0.0.1:8765
```

**Tests:**

```bash
node app/tests/v1.test.js
python3 app/tests/smoke_test.py
```

Desktop, packaging and signing instructions live with their code:
[`src/desktop/`](src/desktop) · [`packaging/README.md`](packaging/README.md) ·
[`docs/SIGNING.md`](docs/SIGNING.md) · [`SECURITY.md`](SECURITY.md)

---

## Licence

**AGPL-3.0-only** — see [`LICENSE`](LICENSE). Commercial licensing
available from Mewlith. Engine components keep their own licences;
notices ship with builds.

<div align="center">

<img src="app/assets/logo.webp" alt="MewPaw" width="72" />

**MewPaw** — the browser by [Mewlith](https://mewlith.com)

*Browse safe. Stay private.*

</div>
