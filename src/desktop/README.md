# MewPaw desktop MVP

Engine + shell integration using the CEF Views framework (Alloy style):
native tab strip, toolbar, address bar and PawShield brief panel around
real browser views. One codebase for Windows, macOS and Linux.

Approach comparison (2026-12-17):
- CEF Views native toolbar: fastest, one process model, cross-platform,
  panel/tabs are native views; styling is plainer than HTML.
- HTML UI in a separate browser view: prettiest, reuses shell prototype,
  but two-browser focus/IPC complexity and overlay problems.
- Separate shell process + engine helper IPC: most flexible long-term,
  slowest to build, native-view positioning problems.
Chosen: CEF Views for MVP; HTML panel can replace the native panel later
without changing the engine layer.

Build: cmake -S src/desktop -B build -DCEF_ROOT=path/to/cef
Run: ./mewpaw [--url=https://example.com] [--selftest]
Tests: g++ -std=c++20 tests/pawshield_core_test.cc && ./a.out

Honest limits: starter blocked-domain list (full filter-list fetching
next), production sandbox not yet enabled, no vault/updater/agent yet.
