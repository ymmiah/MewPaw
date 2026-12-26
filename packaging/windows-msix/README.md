# MewPaw Microsoft Store MSIX

Store product: 9PB5PTFZ470Q. Identity `ymmiah.MewPaw`, publisher
`CN=6392B54C-D23B-441D-B853-F99264C9E49D` (Partner Center reserved values,
case-sensitive). The Store re-signs the package free after certification,
so the uploaded `.msix` is unsigned and no code-signing certificate is
bought. This fixes the SmartScreen/Defender block for Store installs only;
the GitHub `.exe` stays unsigned and labelled as such.

## Package version mapping

Store rules: four parts, major >= 1, revision 0. App 0.2.2 therefore
ships as package **1.2.2.0** (package major = app major + 1, minor and
patch unchanged). Keep the mapping monotonic: every Store update must
have a higher package version than the live one.

## Build (CI)

`.github/workflows/windows-msix.yml` reuses the Windows build, runs the
`--startup-check` smoke on the staged payload, generates tile assets from
the shipped `logo.png`, packs a single unsigned x64 `.msix` with
MakeAppx (single package, not a bundle, so later submissions are not
locked into bundles), then signs a throwaway test copy with a self-signed
certificate whose subject matches the publisher, installs it on the
runner, launches the packaged app and checks the process stays up.
The unsigned package is uploaded as the `mewpaw-msix-windows-x64`
artifact with its SHA-256.

The 0.2.1 Store listing is live (publisher `ymmiah`, kept as the
account PublisherDisplayName). Made by Yasin Mohammed Miah
(GitHub: @ymmiah). Age ratings are live; reuse the existing rating
for updates that do not change the questionnaire answers.

## Before submission (not done by this PR)

- Verify `PublisherDisplayName` in the manifest matches Partner Center
  Product identity exactly.
- Privacy policy URL, age rating, listing text and screenshots
  (1920x1080), search terms with no other product titles.
- `runFullTrust` justification: Win32 CEF browser packaged as MSIX;
  full trust is needed for browser engine processes, sandbox helpers
  and the download manager. No telemetry.
- Licence terms: AGPL-3.0-only, with source link in the description.
- Submission itself needs explicit approval for that release.

## Known limits

- Packaged profile/vault persistence under MSIX virtualisation is proven
  only by the CI install/launch smoke until a real Store install is
  tested on a PC.
- Default-browser / http(s) protocol handler declarations are not in
  the manifest; add only when tested.
