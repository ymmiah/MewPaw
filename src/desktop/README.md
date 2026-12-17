# MewPaw desktop

Branded HTML shell (`ui.html`) in CEF browser views around real content
browser views — matching the concept design: Midnight `#0D1117` +
Electric Violet `#8B5CF6`, same paw logo everywhere (window icon,
toolbar, sidebar, dock, start page), rounded address bar, PawShield
pill with score, right PawShield sidebar (score ring, trackers /
cookies / fingerprinting, breakdown, Ask AutoMoto), bottom tool dock
(eyedropper, OSINT, network, screenshot, magnifier, reader) —
hide/show with the chevron in the toolbar or **Ctrl+Shift+D**,
smooth slide animation (reduced-motion respected), choice persisted
in settings (`--dock=shown|hidden` overrides for one run).

Three themes inspired by Mewlith AI: **Midnight / Cloud / Electric
Violet** — switch with the dots in the toolbar, persisted to settings.
Launch animation (paw stamp + ring, reduced-motion respected) and
sounds: launch on start, security alert when tracking protection is
turned off for a site, update chime in the update popup (demo).
Sounds are mutable in the sidebar. Long brand sting ships beside the
executable for splash/update use.

Wiring: shell pages talk to native via the CEF message router
(`cefQuery`, shell pages only): navigate, back/forward/reload, tabs,
PawShield counts/toggle, theme, mute, tools, Ask AutoMoto (local
summary from real blocked counts). Native broadcasts state back to
all shell views.

Next layer (built + Linux-verified):

- **Filter lists** — bundled starter list
  (`lists/pawshield-starter.txt`, 50 network rules + cosmetic rules)
  parsed by `filterlist.h` (domain/path rules, exceptions,
  `$third-party`, cosmetic `##`/`#@#`; regex rules counted and
  skipped, not faked). Cosmetic selectors are injected on page load.
  Updates: set `filter_url=` in settings (or `--filter-url=`) and
  MewPaw fetches the list, verifies SHA-256, caches it under the
  user-data `filters/` folder with a `.meta` sidecar, and only then
  swaps it in; a bad hash or tiny list is rejected and the old list
  kept. Sidebar shows rule count + source and a check-for-updates
  button.
- **Anti-phishing** — navigation check (`antiphishing.h`): lookalike
  letter swaps, combosquats, typos, wrong ending, punycode, plus
  domain-age warnings. Blocked navigations land on the branded
  `interstitial.html` with the security-alert sound, one tap to the
  real site, go-back, or proceed-anyway (remembered per host).
  Domain ages are demo data for known lookalikes, labelled in the
  interstitial; live registration lookup is a later layer.
- **Dock tools (real)** — screenshot (saved PNG, path shown),
  magnifier (zoom 100/125/150/200%), reader (basic text extraction
  into the sidebar), network panel (request log with blocked/allowed
  + status; no bodies/timings yet), site-technology panel (response
  headers + source hints; no external lookup), eyedropper (system
  picker where offered, else click-to-sample element colours).
  Partial tools say so in their panel.

Build: `cmake -S src/desktop -B build -DCEF_ROOT=path/to/cef`
Run: `./mewpaw [--url=...] [--theme=midnight|cloud|violet] [--mute] [--dock=shown|hidden] [--filter-url=...] [--selftest] [--tool=screenshot|magnifier|reader|network|osint|eyedropper]`
Tests: `g++ -std=c++20 tests/pawshield_core_test.cc && ./a.out`

Verified on Linux: compile, selftest `blocked=3 allowed=1` with
cosmetic injection, phishing interstitial selftest, filter update
over local HTTP (hash-verified swap + bad-hash rejection), every dock
tool exercised via `--selftest --tool=<name>`, screenshots in all
three themes plus `screenshot-tools.png` / `screenshot-phishing.png`.
Core tests: `tests/pawshield_core_test.cc` 30/30.

Honest limits: bundled starter list is small (50 rules) until a
maintained update URL is configured; domain ages are demo data;
reader/network/site-technology tools are basic versions, labelled;
production process sandbox on by default and fail-closed
(labelled; sandbox-on runtime still needs verification on a normal
machine - the build container blocks namespaces); update public key
pinned in-app, private key offline only, code signing gated on
secrets and labelled unsigned until set (docs/SIGNING.md); macOS
build workflow prepared
(`.github/workflows/macos-build.yml`) but unproven until uploaded
and run, and needs real-Mac runtime verification.
