# MewPaw packaging — research comparison (v0.2.2)

Chosen per platform after comparing evidence, licences and cost.
All chosen tools are free; no packaging tool adds a licence burden
to MewPaw's AGPL-3.0-only + commercial dual licensing.

| Platform | Options compared | Chosen | Why |
|---|---|---|---|
| Windows | NSIS (zlib licence, small, scriptable, per-user install, no admin), WiX/MSI (MS-RL, enterprise deployment, much heavier authoring + ICE validation), zip only (no shortcuts/uninstaller) | **NSIS installer + portable zip** | Smallest proven route, branded pages, uninstaller, Start-menu/desktop shortcuts. MSI deferred until enterprise demand. |
| macOS | DMG via built-in `hdiutil` (drag-to-Applications, standard), .pkg via `pkgbuild` (installer UI, needs signing for trust), zip | **DMG (arm64 + x64)** | Standard user expectation, zero extra tooling. Ad-hoc signed, NOT notarised until signing secrets exist — labelled. |
| Linux | AppImage (single file, needs pinned appimagetool download + FUSE at runtime), .deb via `dpkg-deb` (built into Ubuntu runners, proper uninstall), tar.gz (universal fallback) | **.deb + tar.gz** | No unverified tool download in the supply chain; deb gives desktop entry + clean removal, tar covers every distro. AppImage deferred until its tool can be hash-pinned. |

## Honest signing state for v0.2.2

- Windows: install from the Microsoft Store for a Microsoft-signed
  install with no SmartScreen warning. The direct GitHub
  installer/exe is **unsigned** (SmartScreen "Unknown publisher"
  expected) until code signing is in place. Publisher metadata
  (Yasin Mohammed Miah, https://github.com/ymmiah/MewPaw) is in the
  installer version info; metadata alone does not remove the warning.
- macOS DMG/app: **ad-hoc signed, not notarised** (Gatekeeper warning
  expected; right-click → Open) until signing/notary secrets exist.
- Linux deb/tar: unsigned packages; integrity via `SHA256SUMS.txt`.
- Update manifest: **Ed25519-signed** with the offline private key;
  the app verifies against its pinned public key before offering an
  update. The private key is never in this repo or in CI.

## Files

- `VERSION` — single source of truth for the app version. Repair
  with `python3 scripts/repair_packaging.py`.
- `windows/mewpaw.nsi` — NSIS script (Midnight/Electric Violet
  branding, logo, sounds ship inside the payload). zlib compressor,
  per-user `asInvoker`, VersionInfo including OriginalFilename.
- `windows/stamp-version.ps1` — writes MewPaw VersionInfo onto the
  renamed CEF bootstrap (`mewpaw.exe`). The stock bootstrap still
  says ProductName `CEF Bootstrap Application` / OriginalFilename
  `bootstrap.exe` until this stamp runs.
- `windows/verify-windows.ps1` — PE/identity/SHA-256, silent install
  + `--startup-check`, and `MpCmdRun.exe` Defender scan.
- `macos/make-dmg.sh` — DMG from the staged `MewPaw.app`.
- `linux/build-packages.sh` — .deb + tar.gz from a staged tree,
  with `mewpaw.desktop` launcher.
- `.github/workflows/release.yml` — builds all desktop installers
  on tag `v*` or manual dispatch, uploads artifacts, and (tag only)
  creates a **draft** release with `SHA256SUMS.txt`. Publishing the
  draft is a human decision after artifact verification.
