# MewPaw 0.1.0 — first desktop release

*Browse safe. Stay private.*

MewPaw is the privacy-first browser by Mewlith: security and privacy
only — no VPN, no crypto wallet, no Rewards.

## What's in 0.1.0

- Branded shell in three themes (Midnight / Cloud / Electric Violet),
  same paw-shield logo and sounds on every desktop OS, hideable
  bottom tool dock.
- PawShield: filter-list ad/tracker blocking with signed list
  updates, per-site tracking toggle, score/breakdown panel.
- Anti-phishing: lookalike-domain interstitial with alert sound,
  domain-age warnings (demo data in this release, labelled in-app).
- Real dock tools: screenshot, magnifier, reader, network log,
  site-technology panel, eyedropper.
- Encrypted vault (Argon2id + XChaCha20-Poly1305), auto-lock,
  unlock rate-limit, origin-bound autofill, passkey probe
  (real-device ceremony unverified).
- Download manager: segmented downloads, pause/resume, queue,
  scheduler, quarantine verdict before release, "Download video"
  popup on supported streams; protected/DRM streams refused.
- AutoMoto agent tunnel: typed tools only, sandbox profile,
  approval before submit/pay/send/delete/upload, audit replay.
- Agent language (MAP v1 + live session/pairing): typed, encrypted
  serious payloads, owner audit key, forward secrecy.
- Production process sandbox, fail-closed; signed update manifest
  verified against a pinned key, never silent install.
- Security audit rounds 1–2 fixes included (native-bridge exposure,
  shell XSS, agent allowlist/redirect enforcement, deny-by-default
  permissions/TLS, supply-chain hash pinning).

## Downloads

| Platform | File |
|---|---|
| Windows x64 | `MewPaw-Setup-0.1.0-Windows-x64.exe` (installer) + portable zip |
| macOS arm64 / x64 | `MewPaw-0.1.0-macOS-arm64.dmg` / `-x64.dmg` |
| Linux amd64 | `MewPaw-0.1.0-Linux-amd64.deb` + `.tar.gz` |

Verify downloads against `SHA256SUMS.txt`.

## Honest limits — read before installing

- **Windows build is unsigned**: SmartScreen will say "Unknown
  publisher". **macOS build is ad-hoc signed, not notarised**:
  Gatekeeper warning expected (right-click → Open). Code signing
  activates when signing secrets are configured; nothing here
  claims otherwise.
- Sandbox-on runtime still needs verification on a real Windows PC
  and Mac (pages loading sandboxed).
- Android/iOS native apps are not in this release.
- Starter filter list is small; domain ages are demo data.
- Update manifest is Ed25519-signed offline; install step is manual.

Licence: AGPL-3.0-only (commercial licensing available from Mewlith).
