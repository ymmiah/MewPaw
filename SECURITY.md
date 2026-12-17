# Security policy

MewPaw is a security- and privacy-focused browser, so security reports
are taken seriously and handled first.

## Reporting a vulnerability

Please do **not** open a public issue for a security vulnerability.

- Use the private vulnerability reporting on this repository
  (Security tab → "Report a vulnerability"), or
- Contact Mewlith via https://mewlith.com.

Include: affected version/commit, platform, steps to reproduce, and
impact. We will acknowledge, investigate, and credit reporters who
want credit once a fix ships.

## Supported versions

MewPaw is pre-release (MVP in development). Only the latest `main`
and the latest published build, once releases exist, are supported.
Chromium security updates are targeted within 72 hours of upstream
stable via the CEF update train.

## Security design commitments

- No telemetry; published endpoint inventory.
- Human browsing profile: no remote-debugging port, no automation
  signals. Agent browsing: separate sandbox profile, typed tools
  behind a permission broker, approval before submit/pay/send/delete.
- Vault: Argon2id + XChaCha20-Poly1305, OS keychain wrapping; saved
  data is never exposed to the AI model.
- Signed, hash-verified updates; download quarantine with
  hash/reputation/type checks before files are released.
- Anti-phishing lookalike and newly-registered-domain warnings
  worldwide, in plain language.

Process sandbox: on by default per platform, strict site
  isolation, fails closed labelled if it cannot start; unsandboxed
  running requires an explicit developer override, labelled in-app.
- Update signing: public key pinned in-app; private key held
  offline only, never in the repo or CI (docs/SIGNING.md). Code
  signing/notarisation gated on secrets; builds labelled unsigned
  until configured.

Known pre-release limitations (passkeys on real devices, DRM)
are tracked honestly in `app/FEATURES.md` and
`cef-spike/SPIKE-REPORT.md`.
