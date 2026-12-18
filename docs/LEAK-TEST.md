# Live leak test — 18 Dec 2026

Method: MewPaw (CEF/Chromium 158) run live against a local page
replicating the checks used by public leak-test suites
(JavaScript, WebRTC, canvas, fonts, client hints, DNT/GPC,
features), with a local server capturing real request headers,
at Standard / Strong / Maximum. Bundled copy: `leak-test.html`
next to the executable.

External sites could not be loaded from the test sandbox: its
egress proxy intercepts TLS (certificate error -202) and MewPaw
correctly refuses to bypass certificate errors. WebGL returned
null (no GPU in sandbox) and WebRTC server-reflexive candidates
could not be observed (UDP blocked), so those two need a check
on a real machine. Everything below was measured, not assumed.

## Leaks found and fixed in this pass
| Leak | Before | After |
|---|---|---|
| Maximum canvas | Real canvas hash, identical to Standard | Blank canvas |
| Maximum letterbox | innerWidth reported 200x100 (captured before window sized) | Live getter, 800x700 for a 972x736 window; outer/visualViewport/screenX/Y also letterboxed |
| GPC / DNT | Absent everywhere | `Sec-GPC: 1` + `DNT: 1` headers and JS flags, all levels |
| Client hints JS | Standard exposed engine version + platform via uaData | Generic brands, empty platform, all levels |
| Accept-Language | `en-US,en;q=0.9`; per-request trimming overwritten by engine | Single `en` via engine + request-context settings |
| Network info | connection downlink/rtt visible Strong/Maximum | Hidden |
| Memory | performance.memory heap figures visible | Hidden |
| Storage quota | Exact 10 GB quota | Bucketed 2 GB estimate |
| Keyboard layout | Layout map readable | Empty map |
| Audio fingerprint | Strong offline-audio value identical to Standard | Per-site noise; Maximum silent |
| WebRTC Strong | Only host candidates stripped; public-IP (srflx) would pass on a real network | Host + srflx + prflx stripped, relay only |
| DNS | Plain resolver sees every hostname | Encrypted DNS automatic mode |
| Intl locale | `en-US` while language said `en` | Locale follows trimmed language |
| Maximum extras | Voices, WebGPU, USB/serial/HID, precise rects exposed | Voices empty, GPU/device APIs undefined, rects rounded |

## Measured after fixes (local replica)
- Headers: reduced UA, no client hints (Strong/Maximum),
  `Accept-Language: en`, `Sec-GPC: 1`, `DNT: 1`.
- Canvas hash differs per level; Maximum is the blank-canvas hash.
- WebRTC: Standard shows mDNS `.local` host candidates only
  (no LAN IP); Strong shows none in sandbox; Maximum throws.
- Fonts: check-API list trimmed in Strong/Maximum; canvas
  measurement still reveals installed fonts (inherent, see below).
- Plugins: the standard Chromium PDF list (same for all
  Chromium browsers — uniformity, not a leak).
- webdriver false, geolocation/camera/mic prompt-gated,
  media device labels empty before permission.

## Honest remaining exposure
- **IP address is visible** — MewPaw has no VPN by design.
- **TLS/HTTP2/QUIC fingerprints** are Chromium-158-shaped and
  the MewPaw UA token makes the combination distinctive;
  changing that needs engine patches (fork gate).
- **Injected JS is detectable** by probing patched functions;
  battery/sensor/device API names still exist with undefined
  values. True farbling needs the fork.
- **Font measurement** via canvas widths still reveals installed
  fonts; **client rects** are only rounded in Maximum.
- **Screen/window size** is real in Standard/Strong;
  letterboxed only in Maximum. Timezone real outside Maximum.
- Encrypted DNS automatic mode falls back to plain DNS on
  networks that block it, and the DoH provider sees queries.
- WebGL limits/extensions and srflx behaviour unverified in
  sandbox (no GPU, UDP blocked) — verify on a real PC/Mac.

## PrivacyTestLab areas (added 18 Dec 2026)
Their suite covers IPv4/IPv6 exposure, fingerprint entropy,
DNS + WebRTC leaks, canvas, media devices and storage.
Measured in MewPaw Strong against the local replica:
- Timer resolution coarsened to 1 ms (latency/jitter checks
  cannot get sub-ms timing); Maximum 5 ms.
- Storage APIs present (local/session/IndexedDB/cache/service
  worker) but partitioned per container and wiped by Shred;
  private tabs memory-only.
- Media device labels empty before permission.
- IPv6: no IPv6 WebRTC candidates observed in sandbox;
  public IPv4/IPv6 remain visible to sites (no VPN by design),
  DNS now encrypted-automatic, WebRTC srflx stripped in Strong
  and disabled in Maximum.

## PrivacyTests browser-comparison categories (added 18 Dec 2026)
Categories: state partitioning, navigation, HTTPS, misc,
device + settings fingerprinting, tracking query parameters,
tracker content blocking, tracking cookies, cross-session
first/third-party tracking, DNS privacy.
Gaps found against those categories and fixed in this pass:
- Tracking query parameters were not stripped. Now utm_*,
  fbclid, gclid and 40+ known parameters are removed on
  navigation (live-verified: server received only `?id=3`).
- No HTTPS-first. Public http navigations now upgrade to
  https; localhost/private addresses unchanged.
- Referrer was full cross-site. Now trimmed to origin
  cross-site, unchanged same-site.
- Third-party cookies now blocked via engine preference in
  every container/agent/isolated context.
Already covered: GPC (misc), encrypted DNS, tracker content
blocking (137k signed rules), state partitioning per container
plus engine cache/storage partitioning, fingerprint levels.
Not claimed: bounce-tracking purge, favicon/HSTS/Alt-Svc
partitioning beyond engine defaults, cross-session first-party
tag expiry — engine-default behaviour, unverified here.
