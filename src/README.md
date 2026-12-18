# MewPaw MVP source layout

*Browse safe. Stay private.*

This folder is where the real browser grows, piece by piece, each piece
tested before it is wired into the engine. The shell prototype in
[`../app/`](../app) stays the visual reference; the engine spike in
[`../cef-spike/`](../cef-spike) proved the desktop engine primitives.

## Layout

| Folder | What lives there | Status |
|---|---|---|
| `pawshield/` | Filter-list engine (network + cosmetic rules, exceptions, options) and the settings store (global level, per-site toggles, brief-panel data) | ✅ Built + tested |
| `antiphishing/` | Lookalike/domain-age engine — currently in `app/js/`, moves here when list fetching lands | 🔄 In shell |
| `downloads/` | Segmented download engine + quarantine verdicts — UI logic currently in `app/js/` | 🔄 In shell |
| `fingerprint/` | Signal bucketing + fingerprint test — currently in `app/js/` | 🔄 In shell |
| `vault/` | Master-password vault, encrypted backup/import/export | ⏳ Planned |
| `map/` | Agent language MAP v1 + live session/pairing: typed intents, compact JSON + CBOR, plain-English audit/transcript, encrypted serious payloads with owner audit recipient, Noise IK/XX forward secrecy, rekey, QR/short-code pairing, persistent registry, live revoke/rotate | ✅ Built + tested (74/74 + 78/78) |
| `agent/` | Permission broker for agent browsing in a separate sandbox profile | ⏳ Planned |
| `android/` + `ios/` + `mobile/` | Native mobile shells, same design; iOS reduced PawShield labelled | 🧪 Built, CI artifacts, device verification pending |
| `tests/` | Node test suites for everything in `src/` | ✅ Running |

## Rules

- No feature is advertised until it is verified working on that
  platform (feature matrix with evidence).
- Counts the platform cannot report exactly are labelled estimated,
  never invented.
- Demo/mock data is labelled in the UI.
- Security and privacy only: no VPN, no wallet, no Rewards.

## Tests

```bash
node src/tests/pawshield.test.js   # PawShield filter list + settings
node app/tests/v1.test.js          # shell v1
python3 app/tests/smoke_test.py    # shell smoke
```
