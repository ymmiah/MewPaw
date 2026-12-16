# MewPaw CEF spike report (2026-12-16)

Source in cef-spike/ of ymmiah/MewPaw. Spike run standalone on Linux; Windows build via .github/workflows/windows-build.yml.

## Sandbox
Linux x86_64, Python 3.12.3, Node 24.22.1, gcc/g++ 13.3, CMake 3.28,
no cargo/rustc, 4 CPU, 8 GB RAM (tight), 142 GB disk free, Xvfb present,
libnss3/gtk3/asound present.

## Engine choice
Official CEF C++ was used for the spike: it proves the engine and
the hooks PawShield needs, under a permissive licence with upstream
security builds on a regular train.

## Real build — measured
- Downloaded official minimal linux64 CEF 158: 324 MiB tar.bz2 in 51 s,
  SHA1 verified against cef-builds index (8254a68c...).
- Extracted 1.6 GB (libcef.so 1.4 GB unstripped; stripped 272 MB).
  Windows64 minimal is 173 MiB, macOS arm64 134 MiB per index — the
  ~170 MB optional-download estimate holds for Windows/macOS, Linux bigger.
- Built windowless (OSR) C++ app: wrapper compile ~3 min first build.
- Rendered local demo page: screenshot-demo.png (1280x800, ad banner hidden
  by cosmetic JS). Wall 4.9 s incl. 1.5 s screenshot delay.
- external test site: reached network, engine privacy error page rendered
  (sandbox proxy cert NET::ERR_CERT_AUTHORITY_INVALID — sandbox MITM, not
  CEF fault). Wall 3.2 s, child max RSS 210 MB.
- Gotcha found: rpath must be $ORIGIN or libcef loads from distribution
  dir and icudtl.dat lookup fails (ICU crash). Fixed and documented in CMake.

## Hooks — verified in code (run logs)
- Request interception: BLOCKED tracker + ad-network test hosts (3),
  ALLOWED main page. OnBeforeResourceLoad RV_CANCEL works.
- Per-site PawShield toggle: PAWSHIELD_TRACKING=off -> blocked=0 allowed=3.
  Per-domain remembered toggles (tracking/ads/fingerprinting/cookies/
  scripts) are shell-side state consulted in this handler + content
  settings; brief panel from address-bar badge is UI work, hooks support it.
  Scripts/cookies/fingerprinting toggles: content settings + JS injection
  + cookie manager (documented, not all exercised).
- JS injection/cosmetic: CONSOLE COSMETIC_HIDDEN + JS_INJECT_OK.
- Cookie partitioning primitive: separate CefRequestContext created,
  cookie manager present. Full container isolation documented-only.
- CDP: ExecuteDevToolsMethod sent with remote_debugging_port=0 (no open
  port). Response handling not yet wired — documented + send verified.
- Download handler + permission handler: compiled and registered;
  not triggered in spike (documented-only).
- Sandbox: no_sandbox=1 in spike (setuid helper not configured);
  production must ship the sandbox helper correctly — open item.

## Kill criteria verdict
- Agent CDP: PASS (method send verified, no open port).
- Extensions: UNPROVEN — MVP must not promise extension-store
  parity; built-in tools first.
- Passkeys/codecs/DRM: UNPROVEN in sandbox; needs desktop-platform test
  + licensing decisions. Honest MVP claims must exclude until verified.
- Update train within days: PLAUSIBLE (official builds 2-weekly, minimal
  download measured) but our packaging/signing pipeline unbuilt.
- Size: PASS Windows/macOS (~134-173 MiB), Linux heavier (324 MiB).
Overall: CEF route PROVEN for rendering/blocking/injection/CDP/partition
primitives. Not killed. Next: windowed desktop build (sandbox helper,
passkey/codec/DRM checks), then product integration.
