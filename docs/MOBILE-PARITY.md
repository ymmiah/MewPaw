# MewPaw mobile parity

Browse safe. Stay private.

Android and iOS now carry the same feature set as desktop main,
within what each platform honestly allows. Same design, same logo,
same three themes (Midnight / Cloud / Electric Violet), theme-tinted
icons and the silk scroller on both.

## Parity table

| Feature | Android | iOS | Desktop |
|---|---|---|---|
| Bookmarks (folders, search, star, HTML import/export) | ✅ | ✅ | ✅ |
| History (search, clear with tombstones) | ✅ | ✅ | ✅ |
| Private tabs (never in history/session) | ✅ labelled limits | ✅ memory-only store | ✅ |
| Session restore | ✅ | ✅ | ✅ |
| Encrypted sync file (desktop-compatible format) | ✅ | ✅ | ✅ |
| Containers + shred | ✅ labelled isolation limit | ✅ data stores (iOS 17+; reduced on 16, labelled) | ✅ |
| Fingerprint Standard/Strong/Maximum | ✅ injected, detectable, labelled | ✅ document-start, detectable, labelled | ✅ |
| Extensions | ✅ own host subset | ⚠️ user content scripts only — platform cannot install extensions, labelled | ✅ own host |
| Backup export + optional PIN + erase | ✅ PIN cannot block OS uninstall, labelled | ✅ PIN cannot block OS uninstall, labelled | ✅ advanced uninstaller |
| Report problem (preview/edit, consent) | ✅ | ✅ | ✅ |

## Sync compatibility (measured, not claimed)

The mobile sync file is byte-compatible with desktop: same
`MEWPAW-SYNC-1` envelope, Argon2id key derivation (lanes = 1),
XChaCha20-Poly1305 with the same associated data, same library
record format, vault never included. Mobile seals with ops = 2,
64 MiB so desktop opens it easily; desktop seals with 256 MiB,
which a phone attempts and labels if it is too heavy.

Crypto route comparison (2026-12-18):

| Route | Verdict |
|---|---|
| Platform stdlib only (PBKDF2/AES-GCM, ChaChaPoly/HKDF) | Rejected — not desktop-compatible, two formats to maintain |
| Native crypto library bindings (AAR / Swift package) | Rejected for now — supply-chain + API risk, binary size, cannot verify in this sandbox |
| **Pure Kotlin/Swift Argon2id + XChaCha20-Poly1305 from the public specifications** | **Chosen** — verified against desktop-generated test vectors in unit tests (Argon2id vectors + a real desktop sync blob that must open on mobile; wrong passphrase must fail) |

Honest note: a pure-language implementation is not constant-time
audited like the desktop library. It is used only for the sync
envelope and PIN hashing, with hostile-parameter refusal
(ops > 10 or memory > 1 GiB refused) exactly like desktop.

## Platform limits, labelled in-app

- **Android containers:** the system web view shares cookies/storage
  engine-wide without a profile API, so container isolation is
  organisational (assignment, tab grouping, shred) rather than a
  hard cookie boundary. The panel says so. Shred still clears
  storage, cache and history; per-host cookie deletion has no
  platform API, so cookie clearing is all-or-nothing and labelled.
- **iOS containers:** per-container data stores need iOS 17+;
  on iOS 16 containers share the default store and the panel labels
  reduced isolation. Private tabs are always memory-only.
- **iOS extensions:** the platform cannot install browser
  extensions. MewPaw offers user content scripts instead (import,
  consent prompt, per-site match, private off by default) and
  labels the difference. No background workers, no extension APIs.
- **Android extensions:** own host subset like desktop — content
  scripts, popup/options, permission prompt, isolated storage,
  private off by default; background workers declared but not run.
- **Fingerprint injection** is detectable by probing on every
  platform; true farbling needs an engine fork (future gate).
- **PIN:** stops casual in-app erase; it cannot block the operating
  system's own uninstall on Android or iOS. Labelled in-app.
- Real-device verification is still pending for both shells;
  CI builds the APK and the unsigned simulator app.
