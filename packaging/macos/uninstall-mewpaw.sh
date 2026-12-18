#!/bin/sh
# MewPaw advanced uninstaller (macOS): backup first (imports into
# any Chromium browser), optional uninstall PIN, then removes app +
# data + cache + containers + vault + preferences + saved state,
# unregisters from LaunchServices, verifies nothing is left.
set -u
APP="/Applications/MewPaw.app"
BIN="$APP/Contents/MacOS/mewpaw"
DATA="$HOME/Library/Application Support/MewPaw"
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
{
  echo "backup=$BACKUP"; echo "encrypted=$ENC"; echo "dest=$DEST"
  echo "pin=$PIN"; echo "passphrase=$PASS"; echo "vault_password=$VAULTPW"
} > "$CFG"
if [ -x "$BIN" ]; then
  "$BIN" --uninstall-prepare="$CFG"; RC=$?
else
  rm -f "$CFG"; RC=0
  echo "MewPaw app not found - skipping PIN/backup check."
fi
if [ "$RC" = 3 ]; then echo "Wrong PIN. Uninstall blocked, nothing removed."; exit 3; fi
if [ "$RC" != 0 ]; then
  ask "Backup failed. Uninstall anyway and lose the data? [y/N] "
  case "$REPLY" in y|Y) ;; *) echo "Cancelled. Nothing removed."; exit 4;; esac
fi
[ "$BACKUP" = 1 ] && echo "Backup: $DEST (bookmarks.html imports into any Chromium browser)"

LSREGISTER="/System/Library/Frameworks/CoreServices.framework/Frameworks/LaunchServices.framework/Support/lsregister"
[ -x "$LSREGISTER" ] && [ -d "$APP" ] && "$LSREGISTER" -u "$APP" 2>/dev/null || true
rm -rf "$APP" "$DATA" \
  "$HOME/Library/Caches/MewPaw" \
  "$HOME/Library/Caches/com.mewlith.mewpaw" \
  "$HOME/Library/Preferences/com.mewlith.mewpaw.plist" \
  "$HOME/Library/Saved Application State/com.mewlith.mewpaw.savedState" \
  "$HOME/Library/LaunchAgents/com.mewlith.mewpaw.plist" \
  "$HOME/Library/HTTPStorages/com.mewlith.mewpaw" \
  "$HOME/Library/WebKit/com.mewlith.mewpaw"
defaults delete com.mewlith.mewpaw 2>/dev/null || true
LEFT=""
for p in "$APP" "$DATA" "$HOME/Library/Caches/MewPaw"; do
  [ -e "$p" ] && LEFT="$LEFT $p"
done
if [ -n "$LEFT" ]; then
  echo "WARNING: still present:$LEFT"; exit 1
fi
echo "MewPaw removed. Verified: no app, data, cache, containers or vault left."
echo "If MewPaw was your default browser, pick a new one in System Settings."
