# MewPaw shell — feature verification matrix

Rule (Yasin, 2026-12-16): no feature ships on claim alone. Status here is
for the standalone shell only; CEF-engine features are unverified until
tested on real platforms. Evidence = test names in `tests/v1.test.js`
(node) and `tests/smoke_test.py` (python).

## Verified in shell (automated tests)
| Feature | Evidence |
|---|---|
| Lookalike: rn→m / vv→w / 1→l / 0→o | v1: rnicrosoft, faceb00k, vvhatsapp, paypa1 |
| Typosquat (edit distance) | v1: typosquat microsft, edit distance |
| Combosquat brand-login / brand+trust word | v1: combosquat tests |
| Wrong TLD | v1: wrong-TLD test |
| Punycode / homograph flag | v1: punycode flagged, homograph mixed script |
| Real/allowed domains not flagged | v1: real/allowed domain tests |
| Domain-age red <7 + login, amber <30, deduction <90 | v1: age red/amber/deduction/old/unknown |
| Plain-English phishing message + real site | v1: new lookalike + age message |
| Download categories | v1: category programs/media |
| Quarantine: double extension, type mismatch | v1: double extension danger, type mismatch danger |
| Quarantine: macro doc, unsigned exe, bad reputation | v1: macro/unsigned/bad reputation |
| Clean file passes quarantine | v1: clean pdf ok |
| Video policy: protected stream refused | v1: video protected refused, supported allowed |
| Segmented sim tick / pause | v1: tick completes to quarantine, paused does not tick |
| Fingerprint Strong/Maximum | Desktop: per-site levels, canvas/WebGL/audio noise or block, generic GPU, font/language/hardware bucketing, battery/sensors off, timer coarsen, WebRTC guard/off, letterbox+UTC+click-to-play Maximum, JS-off per site, measured test page 66→72→77; JS injection detectable, true farbling needs fork (docs/FINGERPRINT.md) |
| Fingerprint score + deductions | v1: assess deductions, minimal signals |
| Three themes + tokens + PawShield levels | smoke: theme/token/level checks |
| Assets (logo, sounds, update video) present | smoke: file checks |
| Shell UI hooks (modals, buttons) present | smoke: feature checks |

## Verified in MVP core (src/, automated tests)
Evidence: `../src/tests/pawshield.test.js` (18/18).
- Filter-list parsing: domain-anchored, wildcard/separator, regex,
  exception and important rules
- Rule options: third-party, resource type, per-source-domain
- Cosmetic rules with per-site exceptions
- Settings store: global level, per-site toggles remembered per domain,
  subdomain inheritance, shields-down + one-tap restore, serialise
  round-trip with junk dropped, brief-panel counts never invented
- Not yet wired into the engine; list fetching/updating not built

## Working in shell, manual/demo only (not automated)
- Tabs, address bar, back/forward, bookmarks, theme switch, launch
  animation, update popup + video, security-alert sound, backup
  export/import JSON, reader/magnifier/eyedropper (browser-dependent),
  phishing interstitial UI, download manager UI + speed graph,
  fingerprint test page (real browser values), video popup on demo page.
  No headless browser in sandbox — visual check needs Yasin's machine.

## Verified in CEF spike only (not in shell, not a product yet)
Evidence: `../cef-spike/SPIKE-REPORT.md`, `run-demo.log`, `run-off.log`,
`screenshot-demo.png` (2026-12-16, Linux sandbox).
- Real Chromium (CEF 158) renders + screenshots a page
- Request blocking: tracker + ad-network requests blocked (3 blocked / 1 allowed)
- Cosmetic hiding + JS injection; separate request context/cookie manager
- Per-site tracking-off toggle: blocked=0 / allowed=3 (brief-panel UI is
  shell work; the engine hook it feeds is proven)
- CDP method sent with no open debugging port (response handling unwired)

## Unverified / not built (never marketed as done)
- CEF integrated into shell, video-site ad blocking, farbling, production
  sandbox helper, download/permission handlers triggered, extensions,
  codecs, DRM (passkey probe built; real-device ceremony unverified)
- CT logs, phishing blocklists, ML classifier
- Reputation service (hash computation + quarantine verdict built in desktop; see README)
- AutoMoto offline tunnel (mock), OSINT data (placeholder), screenshot
- Sync, extensions, anonymous browsing, mobile/tablet apps
- Desktop vault/passkeys/signed updater built in `src/desktop/` (see README honest status); real-device passkey ceremony, production update signing key and install step still to verify

## Desktop download manager + video popup (src/desktop/)
Evidence: `../src/desktop/tests/downloads_test.cc` (44/44) + Linux
selftest against a local range/playlist server.
- Segment planning exact cover, categories, duplicate renaming,
  retry backoff, scheduler windows (incl. overnight)
- Quarantine: double extension, program-disguised-as-document,
  HTML smuggling, macro documents, hash mismatch = danger;
  programs/macros/disk images = caution; clean passes
- HLS master variants (quality/audio/subtitles), media segments,
  encrypted-stream refusal; DASH representations, protected refusal,
  segment-template URLs
- Partial/labelled: publisher signature not verified yet; DASH
  segment forms beyond $Number$ labelled unsupported; live-site
  video detection needs real-site verification

## AutoMoto agent tunnel (desktop, verified 2026-12-17)
- Broker tests `../src/desktop/tests/agent_test.cc` 35/35: typed tools
  only, raw devtools/script/vault refused, allowlist (subdomain ok,
  lookalike denied), approval gates incl. disguised clicks, kill
  switch, injection scan, untrusted wrapping, audit replay.
- Live demo (`--agent-demo`): sandbox tab navigates/reads (hidden
  injection text flagged), clicks, types, scrolls, screenshots; pay
  click stops at approval gate; audit entries written.
- Live local endpoint test: typed calls executed through broker;
  raw-devtools call and off-allowlist navigate refused; pay gated.
- Limits: endpoint protocol is typed-call JSON (model quality is the
  endpoint's); read is DOM/accessibility-style extraction, not full
  accessibility tree.
- Production process sandbox (2026-12-17): on by default per
  platform (restricted renderers / helper apps / setuid-or-namespace
  helper), strict site isolation, fails closed labelled if it cannot
  start; explicit developer override labelled in PawShield panel.
  Decision tests 11/11, fail-closed verified on Linux (root);
  sandbox-on runtime unverified in the build container (namespaces
  blocked there) - needs a normal machine. Update Ed25519 public
  key pinned in-app, private key offline only; code signing gated
  on secrets, artifacts labelled unsigned/not notarised until set
  (docs/SIGNING.md).

## Security round 2 (desktop, 2026-12-17)
- Exploit tests `../src/desktop/tests/security_test.cc` 67/67.
- Agent: allowlist enforced on navigation, redirects, popups and
  in-page actions; click/type judged on the DOM-resolved element.
- Filter updates: signed lists only (pinned key), version anti-replay.
- Title channel: per-process nonce; forged page titles ignored.
- Video/download fetches: private/local addresses refused, isolated
  request context (no human cookies).
- Downloads: re-hash + re-verdict at release, never overwrite.
- Permissions/media/TLS/client-cert: explicit deny-by-default.
- Vault: 5-minute idle / 30-minute absolute auto-lock, persisted
  unlock rate-limit lockout, private files 0600 on POSIX (Windows
  relies on the user-profile ACL - labelled residual).
- Updater: release notes inside the signature, monotonic
  anti-replay against highest version ever seen.
- Anti-phishing: userinfo (`brand@evil`) and subdomain spoofs blocked.
- CEF archives pinned by name/size/SHA-1/SHA-256 in workflows
  (local files; workflow upload still required to take effect).
- Residuals: DNS-rebinding hostnames resolving to private addresses
  are not detectable at URL level; sandbox-on runtime still needs a
  real machine; code signing/notarisation still secret-gated.

## Agent language MAP v1 (verified 2026-12-17)
- Tests `../src/map/tests/map_test.cc` 74/74: schema, every type
  renders to plain English, unknown type/field quarantine, compact
  JSON + deterministic CBOR round-trips, serious payload seal/open
  for recipient and owner audit key, wrong-key/tamper/transplant/
  forged-sender rejection, hash-bound single-use approval, replay
  (id/nonce/seq/expiry), hash-chained audit tamper detection,
  key revoke/rotate.
- Desktop `--map-demo`: local AutoMoto to MewPaw serious exchange
  over CBOR, owner audit decrypt, chain verified.
- Measured sizes (reference message): compact JSON 245 B, CBOR
  179 B, verbose JSON 381 B, English 152 B.
- Live session + pairing (`../src/map/session.h`, tests
  `../src/map/tests/session_test.cc` 78/78): Noise-style IK/XX
  handshake, forward secrecy (recorded frame unopenable with
  compromised static keys), transport rekey, tamper/replay/
  out-of-order rejection, MITM static substitution caught by
  fingerprint, QR pairing payload + transcript short code ceremony
  (wrong code records nothing), registry/identity persistence
  (tampered registry refused, revoked survives restart), live
  revoke closes session, rotate + re-pair, owner audit decrypt
  inside session, plain-English transcript, loopback TCP
  AutoMoto <-> MewPaw demo (`--map-session-demo`).
- Limits: post-quantum hybrid planned, not implemented (classical
  X25519 only, labelled; PQ-requiring peer fails closed); QR
  rendering is a UI layer (payload verified); identity secret
  file ACL on Windows relies on user profile; no external
  adapters yet. Spec: `../src/map/README.md`.

- Icon pack: unified theme-aware SVG icons (Midnight/Cloud/Electric Violet variants), settings gear + downloads badge, no emoji/glyph icons in shell.
- Download manager v2: search/filter/sort, bulk actions, mirrors, import/export, category rules, open file/folder, copy link/hash, ETA, aggregate graph, completion toast.

## Real filter lists + live domain age (desktop, verified 2026-12-18)
- Bundled curated signed list: 137,404 rules (115,627 network +
  21,782 cosmetic) from permissively licensed sources only
  (MPL-2.0 / CC BY 3.0 / MIT; share-alike and non-commercial lists
  rejected - docs/FILTER-LISTS.md). Signature verified on load,
  daily signed auto-update, unsigned/replayed refused.
- Engine domain index: 40,000 lookups vs 60,000 rules in ~40 ms.
- Live RDAP domain age: registrable domain only, cached, red <7d /
  amber <30d / watch <90d, unknown labelled unknown, rdap=off opt-out.
  Verified against the real registry record for a long-lived domain
  (age 11,449 days) via a localhost fixture in the sandbox, where
  external HTTPS is proxy-blocked; on a normal machine the query
  goes direct to the registry bootstrap.
- Tests: pawshield_core 55/55. Screenshot:
  src/desktop/screenshot-filters-rdap.png.


## Library + sync (verified 2026-12-18)
- Bookmarks: folders, search, move/delete, Netscape HTML import/export
  (http/https only on import), star toggle in the address bar.
- History: search, clear last hour/today/all with sync tombstones;
  private tabs (memory-only context) and agent tabs never recorded.
- Omnibox suggestions from bookmarks first, then history, deduped.
- Session restore: human non-private web tabs only.
- Sync: local-first, end-to-end encrypted blob (Argon2id +
  XChaCha20-Poly1305), MAP pairing transport, conflict merge
  (last-writer-wins + tombstones), no account/server required.
  Vault is excluded from sync payloads (separate encrypted backup).
  Limits: live multi-device transport UI and QR rendering pending;
  sealed-file export/import + paired-device demo work today.

## Containers + Shred (verified 2026-12-18)
- Named containers (Personal/Work/Banking/Shopping + custom, max
  12), each its own request context + on-disk profile: cookies,
  storage, cache, HSTS and sign-ins never cross. Colour/icon per
  container, recoloured per theme; tab dot + icon + accent.
- Site assignment (subdomains inherit) opens assigned sites in
  their container; right-click link opens in any container;
  private tabs stay separate and memory-only.
- Shred with confirmation: one site (cookies/storage/cache/
  history), one container (profile directory deleted incl. HSTS),
  New Identity (all containers + private + history + session;
  bookmarks/vault kept).
- Proof: --shred-demo sets cookie+storage in Banking, Work sees
  neither, shred deletes both (cookie count 1 -> 0). Tests 38/38.
  Limits: mobile shells have no containers yet; single-site HSTS
  only goes with container shred; history is shared across
  containers (docs/CONTAINERS.md).
