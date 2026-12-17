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
all shell views. Request blocking via PawShield core (starter list).

Build: `cmake -S src/desktop -B build -DCEF_ROOT=path/to/cef`
Run: `./mewpaw [--url=https://example.com] [--theme=midnight|cloud|violet] [--mute] [--dock=shown|hidden] [--selftest]`
Tests: `g++ -std=c++20 tests/pawshield_core_test.cc && ./a.out`

Verified on Linux: compile, selftest `blocked=3 allowed=1`,
screenshots in all three themes (`screenshot-*.png`).

Honest limits: starter blocked-domain list (full filter-list wiring
next), dock tools labelled coming-next (not faked), update popup is a
demo, production sandbox not yet enabled, no vault/agent tunnel yet,
Windows compile of this shell pending CI.
