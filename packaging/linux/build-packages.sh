#!/bin/sh
# MewPaw Linux packages: .deb + tar.gz from a staged tree containing
# mewpaw, engine libs/resources, shell pages, logo, sounds, lists.
# Usage: build-packages.sh <stage-dir> <out-dir> [arch]
set -eu
STAGE="$1"; OUT="$2"; ARCH="${3:-amd64}"; VERSION="0.2.2"
HERE="$(cd "$(dirname "$0")" && pwd)"
test -x "$STAGE/mewpaw"
mkdir -p "$OUT"
# Strip debug symbols: unstripped engine library is ~1.4 GB,
# stripped ~272 MB. Never ship the unstripped payload.
strip "$STAGE/mewpaw" "$STAGE/libcef.so" 2>/dev/null || true

# tar.gz (universal): mewpaw-0.2.2/ tree, run ./mewpaw inside it.
rm -rf tar-root; mkdir -p "tar-root/mewpaw-$VERSION"
cp -R "$STAGE"/. "tar-root/mewpaw-$VERSION/"
cp "$HERE/mewpaw.desktop" "tar-root/mewpaw-$VERSION/"
cp "$HERE/uninstall-mewpaw.sh" "tar-root/mewpaw-$VERSION/"
tar -czf "$OUT/MewPaw-$VERSION-Linux-$ARCH.tar.gz" -C tar-root "mewpaw-$VERSION"
rm -rf tar-root

# .deb: /opt/mewpaw payload (engine files stay beside the exe),
# desktop entry + icon, clean uninstall via dpkg.
rm -rf deb-root
mkdir -p deb-root/DEBIAN deb-root/opt/mewpaw \
  deb-root/usr/share/applications deb-root/usr/share/icons/hicolor/512x512/apps
cp -R "$STAGE"/. deb-root/opt/mewpaw/
cp "$HERE/uninstall-mewpaw.sh" deb-root/opt/mewpaw/
cp "$HERE/mewpaw.desktop" deb-root/usr/share/applications/
cp "$HERE/mewpaw.png" deb-root/usr/share/icons/hicolor/512x512/apps/mewpaw.png
SIZE_KB="$(du -sk deb-root/opt | cut -f1)"
cat > deb-root/DEBIAN/control <<EOF
Package: mewpaw
Version: $VERSION
Section: web
Priority: optional
Architecture: $ARCH
Installed-Size: $SIZE_KB
Maintainer: Mewlith <hello@mewlith.com>
Description: MewPaw - privacy-first browser by Mewlith
 PawShield security, anti-phishing, encrypted vault, download
 manager and a local-first AI agent tunnel. Browse safe. Stay private.
EOF
chmod 755 deb-root deb-root/DEBIAN
dpkg-deb -Zgzip --build --root-owner-group deb-root \
  "$OUT/MewPaw-$VERSION-Linux-$ARCH.deb"
rm -rf deb-root
ls -l "$OUT"
