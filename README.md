# MewPaw

**The browser by [Mewlith](https://mewlith.com).** Security and privacy
first, with **PawShield** protection built in — and an AI that works
locally, in a sandbox, with receipts.

> Build. Automate. Evolve.

## Honest status (16 December 2026)

MewPaw is **in development — there is no downloadable release yet.**

What is real today:

- **Shell v1** (`app/`) — a runnable prototype of the desktop concept:
  tabs, address bar, PawShield report panel with per-site toggles,
  anti-phishing engine (lookalike domains such as `rnicrosoft.com`,
  typos, combosquats, domain-age warnings), download-manager UI with
  quarantine verdicts, video-download popup, fingerprint test page,
  three Mewlith themes (Midnight / Cloud / Electric Violet), launch
  animation and branded sounds. Tests: 38/38 node + 49/49 python.
  Demo/mock data is labelled as such in the UI and in
  [`app/FEATURES.md`](app/FEATURES.md). The shell loads pages in an
  iframe; the real engine is CEF (below).
- **CEF spike proven** (`cef-spike/`, see
  [`cef-spike/SPIKE-REPORT.md`](cef-spike/SPIKE-REPORT.md)) — real
  Chromium (CEF 158) rendered a page, blocked tracker/ad-network
  requests, hid an ad banner with cosmetic filtering, honoured the
  per-site PawShield tracking toggle (off → blocked = 0), and sent a
  CDP method with **no open debugging port**.
- **MVP in progress** — next step is the desktop build in CI
  (`.github/workflows/windows-build.yml`), then wiring the
  shell to the CEF engine.

What is **not** done yet: production sandbox, download/permission
handlers triggered end-to-end, passkeys, codecs, DRM,
extensions, sync, mobile. Nothing is marketed as working until it is
verified — see the feature matrix in `app/FEATURES.md`.

## What MewPaw will be

- **PawShield** — ad/tracker blocking (including video sites), cross-site
  cookie blocking and partitioning, HTTPS-first, fingerprint
  reduction, per-site brief panel: turn tracking off for one website,
  remembered per domain. Standard / Strong / Maximum levels.
- **Anti-phishing** — lookalike-domain detection for major login
  platforms worldwide (major login, banking, government and
  delivery services), newly-registered-domain warnings in plain
  English, suspicious-download quarantine before anything runs.
- **Advanced download manager** — segmented downloads, pause/resume,
  queue, scheduler, checksum verify, and a "Download video" popup
  on supported media. Supported streams only: no circumventing
  copyright protection or DRM.
- **AutoMoto built in** — ask the Mewlith agent about the page over
  local IPC, offline with local models; agent browsing runs in a
  separate sandbox profile behind a permission broker. Your saved
  data is never exposed to the model.
- **No telemetry, no account required**, encrypted backup/import,
  signed auto-updates with a 72-hour Chromium security train.

**Deliberately not included:** no VPN, no crypto wallet, no Rewards.
MewPaw focuses on security and privacy only.

## Run the shell prototype

```
python3 app/server.py
# open http://127.0.0.1:8765
```

## Test

```
node app/tests/v1.test.js
python3 app/tests/smoke_test.py
```

## Licence

AGPL-3.0-only (see [`LICENSE`](LICENSE)), with commercial licensing
available from Mewlith. CEF/Chromium components are BSD-licensed;
their notices ship with builds.
