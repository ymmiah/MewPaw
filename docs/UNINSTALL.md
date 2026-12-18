# Advanced uninstaller

Your right to leave, with nothing left behind.

## Backup first (asked every time)

Every uninstaller asks **"Back up first?"** before removing
anything. The backup imports into **any Chromium browser**:

| File | Import |
|---|---|
| `bookmarks.html` | Netscape bookmark format — bookmark manager → Import (every Chromium browser, also Firefox/Safari) |
| `passwords.csv` | Standard Chromium password format `name,url,username,password,note` — password manager → Import. **Plain text: import, then delete it.** Only exported when the vault password is given / vault unlocked; passkeys stay on your device and cannot be exported |
| `history.json`, `bookmarks.json`, `settings.json` | Portable records |
| `vault.mewpawvault` | Your encrypted MewPaw vault copy, still protected by your vault password |
| `README.txt` | Import steps + what was/wasn't exported |

Or one **encrypted backup file** (`.mewpawbackup`, Argon2id +
XChaCha20-Poly1305) with a passphrase you choose.

You can also export any time from **Settings → Backup & uninstall**.

## Optional uninstall PIN (off by default)

Settings → Backup & uninstall → set a 4–16 digit PIN. Stored only
as an Argon2id hash, never in plain text. If set, every
uninstaller asks for it; a wrong PIN blocks uninstall and removes
nothing. Change/remove needs the current PIN.

Honest limit: the PIN stops casual uninstall through the
uninstaller. An OS admin can always delete files manually — no
app can lock the owner out of their own computer, and MewPaw does
not pretend otherwise. Forgotten PIN = manual deletion by an
admin, or remove the `uninstall_pin=` line from
`mewpaw-settings.txt` in the data folder below.

## Third-party components (asked, per component)

Progress: inventory 10% → CLI/UI 20% → macOS/Linux prompts 40% →
Windows page 60% → tests/docs 80% → build/push/CI 100%.

| Component | Kind | Default | If kept |
|---|---|---|---|
| Chromium engine (CEF) | bundled by MewPaw | remove | copied to `Desktop/MewPaw-kept-components` |
| libsodium crypto | statically linked | — | no separate files exist |
| Downloaded filter lists | bundled data | remove | copied to kept-components |
| System shared libraries / OS frameworks | shared, pre-existing | **keep** | never removed by MewPaw, even if you choose remove — other apps need them, stated plainly |
| Visual C++ runtime (Windows, if present) | shared, pre-existing | **keep** | never removed |

`mewpaw --list-components` prints the same inventory.

## What is removed (verified zero left)

- **Windows** (`Uninstall.exe`, NSIS): program folder, user data
  (`%LOCALAPPDATA%\MewPaw` — settings, library, containers, vault,
  cache, filters), `%APPDATA%\MewPaw`, Start-menu/desktop/
  quick-launch shortcuts, uninstall registry entry, app registry
  keys, default-browser handler (`MewPawHTML`, RegisteredApplications,
  StartMenuInternet, UserChoice if it was MewPaw), Run/App Paths
  entries. Then it checks the folders are gone and warns if not.
- **macOS** (`uninstall-mewpaw.sh` in the DMG): `MewPaw.app`,
  `~/Library/Application Support/MewPaw`, caches, preferences,
  saved state, HTTP storage, LaunchAgent; unregisters from
  LaunchServices; verifies zero left.
- **Linux** (`uninstall-mewpaw.sh` in tar/deb payload): program
  (`/opt/mewpaw` for deb), `~/.local/share/mewpaw` (or
  `$XDG_DATA_HOME/mewpaw`), `~/.config/mewpaw`, `~/.cache/mewpaw`,
  desktop entry, icon, default-browser mime entries; verifies
  zero left.

The backup folder you chose is yours and is kept. Downloads you
saved outside MewPaw's data folder are your files and are not
touched.

## How it works

Uninstallers call `mewpaw --uninstall-prepare=<config>` before
deleting: the app verifies the PIN hash and writes the backup
(secrets travel in a temp config file the helper deletes after
reading — never on the command line). Exit codes: `0` ok,
`3` wrong PIN (blocked), `4` backup failed (uninstaller asks
before continuing).
