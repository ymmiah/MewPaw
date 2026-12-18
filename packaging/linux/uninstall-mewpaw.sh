#!/bin/sh
# MewPaw advanced uninstaller (Linux): backup first (imports into
# any Chromium browser), optional uninstall PIN, then removes
# program + data + cache + containers + vault + desktop entry +
# icon + default-browser entries, and verifies nothing is left.
set -u
APP_DIR="$(cd "$(dirname "$0")" && pwd)"
BIN="$APP_DIR/mewpaw"
[ -x "$BIN" ] || BIN="/opt/mewpaw/mewpaw"
DATA="${XDG_DATA_HOME:-$HOME/.local/share}/mewpaw"
ask() { printf '%s' "$1"; read -r REPLY; }
ask_secret() { printf '%s' "$1"; stty -echo 2>/dev/null; read -r REPLY; stty echo 2>/dev/null; echo; }

echo "MewPaw uninstaller - Browse safe. Stay private."
ask "Back up bookmarks/passwords/history first? [Y/n] "
BACKUP=1; case "$REPLY" in n|N) BACKUP=0;; esac
ENC=0; PASS=""; VAULTPW=""
if [ "$BACKUP" = 1 ]; then
  ask "Encrypt the backup with a passphrase? [y/N] "
  case "$REPLY" in y|Y) ENC=1; ask_secret "Backup passphrase (8+ chars): "; PASS="$REPLY";; esac
  ask_secret "Vault password for passwords.csv (blank = skip CSV, encrypted vault copy still included): "
  VAULTPW="$REPLY"
fi
PIN=""
if [ -x "$BIN" ] && [ "$("$BIN" --uninstall-pin-set 2>/dev/null)" = "1" ]; then
  ask_secret "Uninstall PIN is set. Enter PIN: "; PIN="$REPLY"
fi
CFG="$(mktemp)"; chmod 600 "$CFG"
DEST="$HOME/Desktop/MewPaw-backup"
[ -d "$HOME/Desktop" ] || DEST="$HOME/MewPaw-backup"
{
  echo "backup=$BACKUP"; echo "encrypted=$ENC"; echo "dest=$DEST"
  echo "pin=$PIN"; echo "passphrase=$PASS"; echo "vault_password=$VAULTPW"
} > "$CFG"
if [ -x "$BIN" ]; then
  "$BIN" --uninstall-prepare="$CFG"; RC=$?
else
  rm -f "$CFG"; RC=0
  echo "MewPaw binary not found - skipping PIN/backup check."
fi
if [ "$RC" = 3 ]; then echo "Wrong PIN. Uninstall blocked, nothing removed."; exit 3; fi
if [ "$RC" != 0 ]; then
  ask "Backup failed. Uninstall anyway and lose the data? [y/N] "
  case "$REPLY" in y|Y) ;; *) echo "Cancelled. Nothing removed."; exit 4;; esac
fi
[ "$BACKUP" = 1 ] && echo "Backup: $DEST (bookmarks.html imports into any Chromium browser)"

# Remove everything MewPaw owns.
rm -rf "$DATA" "$HOME/.config/mewpaw" "$HOME/.cache/mewpaw" \
  "$HOME/.local/share/applications/mewpaw.desktop" \
  "$HOME/.local/share/icons/hicolor/512x512/apps/mewpaw.png"
for f in "$HOME/.config/mimeapps.list" \
         "$HOME/.local/share/applications/mimeapps.list"; do
  [ -f "$f" ] && sed -i '/mewpaw/d' "$f"
done
if [ -d /opt/mewpaw ]; then
  if [ -w /opt/mewpaw ]; then rm -rf /opt/mewpaw
  else echo "Removing /opt/mewpaw needs admin:"; sudo rm -rf /opt/mewpaw || true; fi
  rm -f "$HOME/.local/share/applications/mewpaw.desktop"
  sudo rm -f /usr/share/applications/mewpaw.desktop \
    /usr/share/icons/hicolor/512x512/apps/mewpaw.png 2>/dev/null || true
fi
# Verify zero left (backup folder is the user's, kept on purpose).
LEFT=""
for p in "$DATA" "$HOME/.config/mewpaw" "$HOME/.cache/mewpaw" /opt/mewpaw; do
  [ -e "$p" ] && LEFT="$LEFT $p"
done
if [ -n "$LEFT" ]; then
  echo "WARNING: still present:$LEFT"; exit 1
fi
echo "MewPaw removed. Verified: no program, data, cache, containers or vault left."
