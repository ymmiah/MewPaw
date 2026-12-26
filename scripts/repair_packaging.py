#!/usr/bin/env python3
"""Deterministic packaging drift repair.

Reads packaging/VERSION and rewrites known version/filename/manifest
fields so every platform ships the same identity. Never touches
security gates, signing honesty, or startup checks.

Exit 0 if the tree is already consistent or was repaired.
Prints CHANGED paths, one per line, after the summary.
"""
from __future__ import annotations

import argparse
import re
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
changed: list[str] = []
CHECK_ONLY = False


def version() -> str:
    return (ROOT / "packaging/VERSION").read_text(encoding="utf-8").strip()


def write_if_changed(path: Path, new: str) -> None:
    old = path.read_text(encoding="utf-8")
    if old != new:
        if not CHECK_ONLY:
            path.write_text(new, encoding="utf-8")
        changed.append(str(path.relative_to(ROOT)))
        print(("DRIFT " if CHECK_ONLY else "REPAIRED ") + str(path.relative_to(ROOT)))
    else:
        print(f"OK {path.relative_to(ROOT)}")


def sub_file(rel: str, patterns: list[tuple[str, str]]) -> None:
    path = ROOT / rel
    text = path.read_text(encoding="utf-8")
    new = text
    for pat, repl in patterns:
        new = re.sub(pat, repl, new)
    write_if_changed(path, new)


def main() -> int:
    global CHECK_ONLY
    ap = argparse.ArgumentParser()
    ap.add_argument("--check", action="store_true",
                    help="report drift without writing")
    args = ap.parse_args()
    CHECK_ONLY = args.check
    ver = version()
    if not re.fullmatch(r"\d+\.\d+\.\d+", ver):
        print(f"FAIL packaging/VERSION is not MAJOR.MINOR.PATCH: {ver!r}")
        return 1
    major, minor, patch = ver.split(".")
    msix = f"{int(major) + 1}.{minor}.{patch}.0"
    ver4 = f"{ver}.0"

    sub_file("packaging/windows/mewpaw.nsi", [
        (r'!define VERSION "[0-9.]+"', f'!define VERSION "{ver}"'),
        (r'VIProductVersion "[0-9.]+"', f'VIProductVersion "{ver4}"'),
        (r'VIAddVersionKey "FileVersion" "[0-9.]+"',
         f'VIAddVersionKey "FileVersion" "{ver4}"'),
        (r"; MewPaw v[0-9.]+ Windows installer",
         f"; MewPaw v{ver} Windows installer"),
    ])
    sub_file("src/desktop/main.cc", [
        (r'static const char\* kVersion = "[0-9.]+"',
         f'static const char* kVersion = "{ver}"'),
        (r'g_pending_update\.version = "[0-9.]+"',
         f'g_pending_update.version = "{ver}"'),
    ])
    sub_file("packaging/linux/build-packages.sh", [
        (r'VERSION="[0-9.]+"', f'VERSION="{ver}"'),
        (r"mewpaw-[0-9.]+/", f"mewpaw-{ver}/"),
    ])
    sub_file("packaging/macos/make-dmg.sh", [
        (r'VERSION="[0-9.]+"', f'VERSION="{ver}"'),
    ])
    sub_file("src/android/app/build.gradle.kts", [
        (r'versionName = "[0-9.]+"', f'versionName = "{ver}"'),
    ])
    sub_file("src/ios/project.yml", [
        (r'MARKETING_VERSION: "[0-9.]+"', f'MARKETING_VERSION: "{ver}"'),
    ])
    sub_file("packaging/windows-msix/AppxManifest.xml", [
        # Identity Version only. A bare Version="..." also matches MinVersion.
        (r'(<Identity\b[^>]*\bVersion=")[0-9.]+(")',
         rf'\g<1>{msix}\2'),
    ])
    sub_file(".github/workflows/windows-build.yml", [
        (r"MewPaw-Setup-[0-9.]+-Windows-x64\.exe",
         f"MewPaw-Setup-{ver}-Windows-x64.exe"),
        (r"MewPaw-[0-9.]+-Windows-x64-portable\.zip",
         f"MewPaw-{ver}-Windows-x64-portable.zip"),
    ])
    sub_file(".github/workflows/windows-msix.yml", [
        (r"MewPaw-[0-9.]+-Windows-x64\.msix",
         f"MewPaw-{ver}-Windows-x64.msix"),
    ])
    sub_file(".github/workflows/macos-build.yml", [
        (r"<key>CFBundleVersion</key><string>[0-9.]+</string>",
         f"<key>CFBundleVersion</key><string>{ver}</string>"),
        (r"<key>CFBundleShortVersionString</key><string>[0-9.]+</string>",
         f"<key>CFBundleShortVersionString</key><string>{ver}</string>"),
    ])
    sub_file(".github/workflows/android-build.yml", [
        (r"versionName='[0-9.]+'", f"versionName='{ver}'"),
    ])
    sub_file("src/desktop/ui.html", [
        (r'id="menuVersion">[0-9.]+<', f'id="menuVersion">{ver}<'),
    ])
    sub_file("src/desktop/ui.js", [
        (r"s\.version\|\|'[0-9.]+'", f"s.version||'{ver}'"),
        (r"Version: [0-9.]+", f"Version: {ver}"),
    ])

    print(f"repair_packaging: {len(changed)} file(s) "
          f"{'drifted' if CHECK_ONLY else 'updated'} to {ver}")
    for c in changed:
        print(f"CHANGED {c}")
    if CHECK_ONLY and changed:
        return 1
    return 0


if __name__ == "__main__":
    sys.exit(main())
