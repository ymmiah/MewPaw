<div align="center">

<img src="app/assets/logo.webp" alt="MewPaw logo — violet paw pads over a shield" width="190" />

# 🐾 MewPaw

### The privacy-first browser by [Mewlith](https://mewlith.com)

**Security and privacy first. PawShield protection built in.
An AI that works locally, in a sandbox, with receipts.**

*Browse safe. Stay private.*

[![Licence: AGPL-3.0-only](https://img.shields.io/badge/licence-AGPL--3.0--only-8B5CF6?style=for-the-badge)](LICENSE)
[![Status: MVP in progress](https://img.shields.io/badge/status-MVP%20in%20progress-8B5CF6?style=for-the-badge)](#-honest-status)
[![Platforms](https://img.shields.io/badge/platforms-Windows%20%7C%20macOS%20%7C%20Linux%20%7C%20Android%20%7C%20iOS-0D1117?style=for-the-badge)](#-roadmap)
[![Telemetry: none](https://img.shields.io/badge/telemetry-none-8B5CF6?style=for-the-badge)](#-privacy-by-design)
[![Account: not required](https://img.shields.io/badge/account-not%20required-0D1117?style=for-the-badge)](#-privacy-by-design)

[**PawShield**](#-pawshield) · [**Features**](#-features) · [**Anti-phishing**](#-anti-phishing) · [**Downloads**](#-download-manager) · [**Fingerprint**](#-fingerprint-reduction) · [**Platforms**](#-platforms) · [**Status**](#-honest-status) · [**Roadmap**](#-roadmap) · [**Build**](#-build--run)

</div>

---

> [!IMPORTANT]
> **MewPaw 0.1.0 desktop installers are prepared** (Windows NSIS +
> portable zip, macOS DMG arm64/x64, Linux deb + tar.gz) — see
> [`docs/RELEASE-0.1.0.md`](docs/RELEASE-0.1.0.md). Windows build is
> unsigned and macOS is not notarised yet; both are labelled plainly.
> Nothing is marketed as working until it is verified.

## 🎨 Brand

| | Colour | Hex | Used for |
|---|---|---|---|
| 🌑 | **Midnight** | `#0D1117` | Dark theme, logo background |
| 💜 | **Electric Violet** | `#8B5CF6` | Accent, PawShield, highlights |
| ☁️ | **Cloud** | `#F3F4F6` | Light theme |

Three themes — **Midnight / Cloud / Electric Violet** (+ System) — through
one central set of design tokens. Launch animation, branded sounds and an
update video ship with the shell prototype in [`app/assets/`](app/assets).

---

## 🛡️ PawShield

PawShield is MewPaw's built-in security system. One badge in the address
bar opens a **brief panel for the website you are on**: protection level,
what was blocked, and toggles to turn tracking, ads, fingerprinting,
cookies or scripts off **for that site only** — remembered per domain, one
tap to restore.

| Level | What it does | Best for |
|---|---|---|
| **Standard** | Ad/tracker blocking, cross-site cookie blocking + partitioning, HTTPS-first, tracking-parameter stripping, referrer trimming, consent-popup blocking | Everyday browsing |
| **Strong** | Everything in Standard, plus aggressive first-party blocking, fingerprint reduction, network-leak guards, encrypted DNS with no silent fallback, prefetch off, sensor/battery access gated, one-tap site-data shredding | Privacy-conscious browsing |
| **Maximum** | Everything in Strong, plus uniformity fingerprinting, JavaScript off / click-to-play, canvas & graphics readback blocked, permanent private mode, download quarantine, extension lockdown | High-risk situations — some sites will break, one tap downgrades |

**Always on, at every level:** strict site isolation, sandboxed rendering,
no remote debugging in the human profile, signed updates, no telemetry,
encrypted vault, containers, passkeys, local phishing lists first.

---

## ✨ Features

| | |
|---|---|
| 🛡️ **PawShield** | Ad/tracker blocking (including video sites), cookie partitioning, HTTPS-first, per-site brief panel with tracking on/off per website |
| 🎣 **Anti-phishing** | Lookalike-domain detection, newly-registered-domain warnings, suspicious-download quarantine |
| ⬇️ **Download manager** | Segmented downloads, pause/resume, queue, scheduler, checksum verify, "Download video" popup on supported media |
| 🖐️ **Fingerprint reduction** | Bucketed hardware signals, trimmed identity signals, built-in fingerprint test that shows what sites see |
| 🤖 **AutoMoto built in** | Agent tunnel live: typed tools only (navigate/read/click/type/scroll/screenshot/download), separate sandbox profile, approval before submit/pay/send/delete/upload, per-task allowlist, kill switch, audit log with replay, prompt-injection warnings; local Mewlith endpoint configurable, offline/local summary labelled |
| 🔐 **Vault & backup** | Master-password vault, encrypted backup/import/export, your saved data never exposed to the model |
| 🧰 **Built-in tools** | Colour eyedropper, site technology inspector, network inspector, screenshot, magnifier, reader view, split view |
| 🔄 **Signed auto-updates** | Update popup with what's new, hash-verified downloads, rollback kept, 72-hour engine security train |
| 🚪 **Blocked-site handoff** | One tap to open a page in your default browser — no cookies or passwords copied |
| ♿ **Accessible** | Reader view, large print, magnifier, reduced-motion support |

**Deliberately not included:** 🚫 no VPN · 🚫 no crypto wallet · 🚫 no
Rewards. MewPaw focuses on **security and privacy only**.

---

## 🎣 Anti-phishing

Fake login pages are the number-one way people lose accounts. MewPaw
checks every site before you type a password:

- **Lookalike detection** — domains that swap letters to imitate a real
  login page, typos, brand-plus-"login" combinations, wrong endings,
  and lookalike characters from other alphabets. Real sites never flag.
- **Worldwide coverage** — major login, banking, government, delivery
  and telecom services, per region and language. Add your own bank,
  work or school.
- **Newly-registered-domain warnings** — a login page on a domain
  registered days ago gets a full-page warning in plain language,
  with one tap to the real site:

  > ⚠️ *"This domain was registered 2 days ago. Careful — do not
  > enter your password here."*

- **Suspicious downloads quarantined** — hash, signature, publisher and
  file-type checks before anything is released to open or run.

Age alone never blocks a genuine new website — it takes a login form or
brand claim too, so real new businesses are not punished.

---

## ⬇️ Download manager

An advanced download manager, built in — not bolted on:

- **Segmented multi-connection** downloads with dynamic rebalancing
- **Pause/resume** across restarts, queue, scheduler, speed limits
- Categories with auto-sort folders, duplicate detection
- **SHA-256 checksum verify**, mirror fallback, retry with backoff
- Bandwidth graph, completion notification, import/export list
- Floating **"Download video"** popup on supported media, with quality
  picker, audio-only option and subtitles where offered

> Speed never bypasses security: every download passes the PawShield
> quarantine verdict first. Supported streams only — no circumventing
> copyright protection or DRM, and protected streams are refused with a
> clear message.

---

## 🖐️ Fingerprint reduction

Sites identify you without cookies. MewPaw shrinks that fingerprint:

- Identity signals trimmed — reduced user-agent, minimised client
  hints, language list cut to one, no device-model leak
- Hardware signals bucketed — cores, memory, screen, pixel ratio
- Canvas / graphics / audio readback noised or blocked by level
- Font list capped, timers coarsened, battery access off
- Network leaks closed — IP-leak guard, prefetch and speculative
  connections off, strict referrer
- Respawn tracking killed — partitioned caches, supercookie clearing,
  bounce-tracking purge
- **Built-in fingerprint test** — see your own score and exactly what
  sites see. PawShield doesn't just protect; it proves it.

---

## 🔒 Privacy by design

- **No telemetry. No account required.** Nothing to phone home with.
- **Local-first AI** — page questions answered on your machine, offline
  with local models, with a redaction preview before anything is sent.
- **Agent sandbox** — AI browsing runs in a separate profile behind a
  permission broker: typed tools only, approval before submit / pay /
  send / delete, audit log with replay.
- **Vault the model can't see** — credentials fill forms without ever
  being revealed to the AI.
- **Private windows** — AI hard-off, nothing stored, clearly labelled.
- **Encrypted backup** — bookmarks, passwords, settings and rules in an
  encrypted file you control.

---

## 📱 Platforms

MewPaw is being built for **Windows, macOS, Linux, Android and iOS**.
Protection differs by platform because the available browser engine
differs — stated plainly, never hidden:

| Platform | Engine | PawShield | Status |
|---|---|---|---|
| 🪟 **Windows** | CEF (Chromium Embedded Framework) | Full — Standard / Strong / Maximum as designed | 🔄 Desktop build in CI |
| 🍎 **macOS** | CEF (Chromium Embedded Framework) | Full — Standard / Strong / Maximum as designed | ⏳ After Windows MVP |
| 🐧 **Linux** | CEF (Chromium Embedded Framework) | Full — Standard / Strong / Maximum as designed | ✅ Engine spike proven on Linux |
| 🤖 **Android** | Chromium-based engine | Full where the engine allows; any gap labelled in-app | ⏳ Planned after desktop MVP |
| 📱 **iOS** | System web engine (platform limit — no alternative engine permitted) | **Best-possible PawShield for the platform** — see below; engine-level fingerprint uniformity and some network controls are not possible and are labelled as such in-app | ⏳ Planned after desktop MVP |

Same branding, same three themes, same vault and backup format on every
platform. A feature is only advertised on a platform once it is verified
working there.

### 📱 iOS: best of the best, within platform limits

The system engine sets a ceiling — so everything that *can* be maximum
on iOS, is:

- **Content blocking at maximum rules** — multiple compiled rule lists
  (ads, trackers, consent popups, cryptominers, regional lists),
  updated daily, cosmetic hiding included
- **Per-site brief panel** — protection level and toggles to turn
  tracking, ads, fingerprinting, cookies or scripts off for that
  website only, remembered per domain
- **Full anti-phishing** — lookalike-domain detection and
  newly-registered-domain warnings at full strength; this protection
  is ours, not engine-bound
- **Vault & passkeys** — master-password vault with biometric unlock,
  passkeys first, system AutoFill integration
- **Private mode** — memory-only data store, destroyed when closed,
  AI hard-off, clearly labelled; per-profile containers and one-tap
  site-data shredding
- **Fingerprint reduction where possible** — trimmed identity signals
  and bucketed hardware signals, honestly labelled as reduction
- **Download quarantine** — hash and file-type verdict before anything
  opens; protected streams refused with a clear message
- **Encrypted DNS** option, no VPN, no telemetry, no account

What the platform does not allow — engine-level fingerprint uniformity,
network-layer request control, exact blocked counts — is stated in-app,
never hidden or faked.

---

## 📍 Honest status

*17 December 2026 — verified, not promised.*

| Piece | Status | Evidence |
|---|---|---|
| Shell prototype (`app/`) | ✅ Runnable | Tabs, PawShield panel with per-site toggles, anti-phishing engine, download-manager UI, fingerprint test, three themes, launch animation, sounds — **38/38 + 49/49 tests pass** |
| Engine spike (`cef-spike/`) | ✅ Proven | Real engine rendered a page, blocked tracker/ad requests, hid an ad banner, honoured the per-site tracking toggle, agent control with **no open debugging port** — see [`cef-spike/SPIKE-REPORT.md`](cef-spike/SPIKE-REPORT.md) |
| Desktop build in CI | ✅ Windows green | [`.github/workflows/windows-build.yml`](.github/workflows/windows-build.yml) — branded desktop artifact; macOS workflow prepared, unproven until uploaded + run |
| MVP browser (`src/desktop/`) | 🔄 Built, verifying | Branded shell matching concept (three themes, same logo, sounds, hideable dock); tabs, per-site toggle; **filter lists wired** (bundled starter list, cosmetic injection, hash-verified update fetch + cache); **anti-phishing interstitial** (lookalike + domain-age demo data, labelled); **dock tools real** (screenshot, magnifier, reader, network log, site-technology hints, eyedropper — partial ones labelled); Linux compile/selftests/screenshots verified, Windows CI green, macOS unproven |
| PawShield core (`src/`) | ✅ Built + tested | Filter-list engine + settings store — **18/18 tests**; desktop core (`filterlist.h`/`antiphishing.h`) **30/30 tests** |
| Android / iOS apps | ⏳ Not yet | Planned after desktop MVP; iOS reduced PawShield labelled (see Platforms) |
| Download manager + video popup (`src/desktop/`) | 🔄 Built, verifying | Own segmented engine over the browser network stack (Range requests, up to 8 segments, dynamic small-file fallback): pause/resume across restarts, queue of 2, scheduler window, speed limit + graph, categories, duplicate renaming, retry with backoff, SHA-256, quarantine verdict before release (double extension, type mismatch, macro documents, HTML smuggling, disk images; publisher signature not verified yet - labelled), completion chime / danger alert. Floating "Download video" button + sidebar popup on supported HTML5/HLS/DASH streams with quality/audio/subtitle choices, per-site and global off; encrypted/protected streams refused plainly, no circumvention. Engine choice researched: strong-copyleft segmented libraries rejected (dual-licensing conflict), second TLS stack rejected as needless weight |
| Vault, passkeys, signed updater (`src/desktop/`) | 🔄 Built, verifying | Encrypted vault (Argon2id + XChaCha20-Poly1305, audited ISC-licensed crypto library built static from pinned source): create/unlock/lock, add/search/delete, generator, approval-tap autofill, encrypted backup export/import; secrets never in page JS, shell state or AI. Passkey support probe in-engine (platform authenticator detection; private keys stay with the device, MewPaw cannot list/delete them - labelled in-app). Signed updater: manifest signature + SHA-256 verified before offer, popup with video/logo/chime, Update/Later/Skip, download verified and staged, never silent install; public key pinned in-app (private key held offline, never in repo); signature that does not verify is refused |
| AutoMoto agent tunnel (`src/desktop/`) | 🔄 Built, verifying | Permission broker with typed tools only - no raw devtools/script access for the model, vault never exposed; agent runs in a separate in-memory sandbox profile (no human cookies/history); submit/pay/send/delete/upload (and disguised pay/delete/password clicks) stop for human approval; per-task host allowlist; kill switch; append-only audit log with sequence-checked replay; hidden-text/instruction prompt-injection scan, page content wrapped as data; Ask AutoMoto panel posts typed-call requests to a configurable local Mewlith endpoint, offline/local deterministic planner + summary labelled when no endpoint is set. Verified live on the demo page (read/click/type/scroll/screenshot, injection flagged, pay stopped at approval) and against a local test endpoint (raw-devtools and off-allowlist calls refused, pay gated). Broker tests 35/35 |
| Production sandbox + signing keys (`src/desktop/`) | 🔄 Built, verifying | Process sandbox on by default (restricted renderer processes on Windows, helper apps on macOS, setuid/user-namespace helper on Linux) with strict site isolation; **fails closed, labelled**, if the sandbox cannot start - the only unsandboxed path is an explicit developer override, labelled in the PawShield panel. Update signing key generated offline: public key pinned in-app, private key never in repo/CI, manifest signing tool + rotation doc ([`docs/SIGNING.md`](docs/SIGNING.md)). Code-signing/notarisation workflow steps gated on secrets; artifacts labelled **unsigned / not notarised** until secrets are set. Sandbox decision tests 11/11; fail-closed verified on Linux; sandbox-on runtime needs a normal (non-root, namespace-capable) machine to verify |
| Agent language MAP v1 (`src/map/`) | 🔄 Built, verifying | Typed agent-to-agent protocol: 14 message types, sensitivity levels, compact JSON + deterministic CBOR, plain-English audit rendering for every type, serious/secret payloads authenticated-encrypted (ephemeral X25519 + XChaCha20-Poly1305 + Ed25519 signature) with owner audit key always a recipient, hash-bound single-use approval, replay guard, hash-chained audit, key revoke/rotate; unknown type/field quarantined. Measured reference message: compact 245 B, CBOR 179 B, verbose JSON 381 B, English 152 B (English can be smaller one-off - stated honestly). Tests 74/74; desktop `--map-demo` local exchange verified. Live Noise IK/XX session with forward secrecy + rekey, QR/short-code pairing, persistent registry, live revoke/rotate, owner audit transcript (session tests 78/78, `--map-session-demo` loopback TCP verified); post-quantum hybrid and external adapters planned, not claimed |
| Release packaging (`packaging/`) | 🔄 Prepared | NSIS installer + portable zip, macOS DMG, Linux deb + tar.gz (comparison in [`packaging/README.md`](packaging/README.md)); release workflow builds all installers and drafts the release with SHA256SUMS — publishing only after artifact verification |
| Codecs, DRM, extensions, sync | ⏳ Not yet | Labelled, never marketed as done |

Demo/mock data in the prototype is labelled as such in the UI and in the
feature matrix: [`app/FEATURES.md`](app/FEATURES.md). Every advertised
feature must be verified working on that platform before release — that
is a release rule, not a slogan.

---

## 🗺️ Roadmap

| Phase | Windows | macOS | Linux | Android | iOS |
|---|---|---|---|---|---|
| **0 — Engine spike** | Build in CI | — | ✅ Proven | — | — |
| **1 — MVP** | Shell on CEF, PawShield Standard, vault, updater | CEF build + shell | CEF build + shell | — | — |
| **2 — PawShield Strong** | Fingerprint reduction, containers, anti-phishing lists, download manager | Same | Same | Chromium-based app, PawShield Standard | System-engine app, reduced PawShield labelled |
| **3 — Maximum + mobile** | Uniformity mode | Uniformity mode | Uniformity mode | PawShield Strong, download manager | Anti-phishing, vault, content blocking |
| **4 — Hardening** | Passkeys, extensions decision, sync, independent security review — all platforms, verified per platform before release | | | | |

---

## 🔨 Build & run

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

**Engine spike:** see [`cef-spike/SPIKE-REPORT.md`](cef-spike/SPIKE-REPORT.md)
and the CI workflow for the desktop build.

---

## 📄 Licence

**AGPL-3.0-only** — see [`LICENSE`](LICENSE). Commercial licensing
available from Mewlith. Engine components are BSD-licensed; their notices
ship with builds.

<div align="center">

<img src="app/assets/logo.webp" alt="MewPaw" width="72" />

**MewPaw** — the browser by [Mewlith](https://mewlith.com)

*Browse safe. Stay private.*

</div>
