#!/bin/sh
# MewPaw macOS DMG from a staged MewPaw.app (ad-hoc signed, NOT
# notarised until signing secrets exist — labelled in README.txt).
# Usage: make-dmg.sh <stage-dir-with-MewPaw.app> <arch> <out-dir>
set -eu
STAGE="$1"; ARCH="$2"; OUT="$3"; VERSION="0.1.0"
test -d "$STAGE/MewPaw.app"
mkdir -p "$OUT" dmg-root
cp -R "$STAGE/MewPaw.app" dmg-root/
ln -s /Applications dmg-root/Applications
[ -f "$STAGE/README.txt" ] && cp "$STAGE/README.txt" dmg-root/
cp "$(dirname "$0")/uninstall-mewpaw.sh" dmg-root/ 2>/dev/null || true
hdiutil create -volname "MewPaw $VERSION" -srcfolder dmg-root \
  -ov -format UDZO "$OUT/MewPaw-$VERSION-macOS-$ARCH.dmg"
rm -rf dmg-root
ls -l "$OUT"
