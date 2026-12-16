# MewPaw shell v1 (standalone prototype)

Runnable local web app implementing the MewPaw desktop concept: tabs,
address bar, PawShield report sidebar, Ask AutoMoto panel, tool strip,
three Mewlith themes (Midnight / Cloud / Electric Violet + System),
launch animation, update popup, security alert, backup export/import.

## Run
```
python3 server.py
# open http://127.0.0.1:8765
```
Or open `index.html` directly (backup download still works; some browsers
restrict local files in iframes — the server is the reliable route).

## Test
```
python3 tests/smoke_test.py
node tests/v1.test.js
```

## Honest limits — read this
- **Shell only. The CEF Chromium engine is NOT integrated.** Pages load in
  an `<iframe>`; many sites send `X-Frame-Options`/CSP and will refuse to
  load. That limitation is exactly why real MewPaw uses CEF.
- **PawShield data is demo data.** No real tracker blocking, fingerprint
  protection, TLS checking or OSINT lookup happens in this shell. Levels
  (Standard/Strong/Maximum) switch the demo report only.
- **Ask AutoMoto is a mock.** No Mewlith IPC/offline tunnel is connected;
  replies say so. Real build: local IPC to installed Mewlith, offline
  models, redaction on-device.
- **Backup export is unencrypted JSON** (bookmarks/settings/theme/level).
  Real build: Argon2id + XChaCha20-Poly1305 `.mewpaw-backup`, plus
  import from other browsers.
- **Update popup and security alert are demos** (real branded video/sounds,
  no release check, nothing installed).
- Screenshot tool explains the fallback instead of capturing (no
  html2canvas; cross-origin iframes cannot be captured from a shell).
- Logo is the concept render; SVG redraw + trademark check still needed.
- Repo: ymmiah/MewPaw (this repository).

## Files
- `index.html` — whole shell (central CSS theme tokens, no per-surface
  theme code), `pages/` local demo pages, `assets/` logo/sounds/video,
  `server.py` stdlib server, `tests/smoke_test.py`.

## v1 additions
Anti-phishing engine (`js/antiphishing.js`: lookalikes, typos, combosquat,
wrong TLD, homograph/punycode, domain-age warnings) with interstitial UI —
try the 🎣 Phishing demo button or type rnicrosoft.com. Download manager UI
(queue, pause/resume/cancel, categories, speed graph, quarantine verdict;
segmented fetching is a labelled simulation). Video-download popup on the
demo page with protected-stream refusal. Fingerprint test page
(real browser values + PawShield deductions). See FEATURES.md for the
verification matrix — demo/mock data is labelled everywhere.
