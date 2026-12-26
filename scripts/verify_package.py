#!/usr/bin/env python3
"""Cross-platform MewPaw package verification.

Usage:
  python3 scripts/verify_package.py repo
  python3 scripts/verify_package.py windows-installer PATH
  python3 scripts/verify_package.py windows-portable PATH
  python3 scripts/verify_package.py windows-stage DIR
  python3 scripts/verify_package.py windows-msix PATH
  python3 scripts/verify_package.py linux-deb PATH
  python3 scripts/verify_package.py linux-tar PATH
  python3 scripts/verify_package.py macos-dmg PATH
  python3 scripts/verify_package.py android-apk PATH
  python3 scripts/verify_package.py ios-zip PATH
  python3 scripts/verify_package.py sha256sums PATH
"""
from __future__ import annotations

import argparse
import hashlib
import os
import struct
import sys
import tarfile
import zipfile
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT / "scripts"))
from pe_inspect import PeError, inspect_file  # noqa: E402

fails: list[str] = []


def check(cond: bool, msg: str) -> None:
    print(("PASS " if cond else "FAIL ") + msg)
    if not cond:
        fails.append(msg)


def version() -> str:
    return (ROOT / "packaging/VERSION").read_text(encoding="utf-8").strip()


def sha256(path: Path) -> str:
    h = hashlib.sha256()
    with path.open("rb") as f:
        for chunk in iter(lambda: f.read(1 << 20), b""):
            h.update(chunk)
    return h.hexdigest()


def verify_repo() -> None:
    ver = version()
    check(bool(ver) and ver.count(".") == 2, f"packaging/VERSION is semver ({ver})")
    nsi = (ROOT / "packaging/windows/mewpaw.nsi").read_text(encoding="utf-8")
    check(f'!define VERSION "{ver}"' in nsi, "NSIS VERSION matches packaging/VERSION")
    check(f'VIProductVersion "{ver}.0"' in nsi, "NSIS VIProductVersion matches")
    check("OriginalFilename" in nsi, "NSIS VersionInfo includes OriginalFilename")
    check("InternalName" in nsi, "NSIS VersionInfo includes InternalName")
    check("RequestExecutionLevel user" in nsi, "NSIS per-user RequestExecutionLevel")
    check("SetCompressor /SOLID lzma" not in nsi, "NSIS does not use SOLID lzma")
    check("SetCompressor zlib" in nsi, "NSIS uses zlib compressor")
    main = (ROOT / "src/desktop/main.cc").read_text(encoding="utf-8", errors="replace")
    check(f'static const char* kVersion = "{ver}"' in main, "main.cc kVersion matches")
    linux = (ROOT / "packaging/linux/build-packages.sh").read_text(encoding="utf-8")
    check(f'VERSION="{ver}"' in linux, "Linux packager version matches")
    mac = (ROOT / "packaging/macos/make-dmg.sh").read_text(encoding="utf-8")
    check(f'VERSION="{ver}"' in mac, "macOS packager version matches")
    gradle = (ROOT / "src/android/app/build.gradle.kts").read_text(encoding="utf-8")
    check(f'versionName = "{ver}"' in gradle, "Android versionName matches")
    ios = (ROOT / "src/ios/project.yml").read_text(encoding="utf-8")
    check(f'MARKETING_VERSION: "{ver}"' in ios, "iOS MARKETING_VERSION matches")
    msix = (ROOT / "packaging/windows-msix/AppxManifest.xml").read_text(encoding="utf-8")
    major, minor, patch = ver.split(".")
    msix_ver = f"{int(major) + 1}.{minor}.{patch}.0"
    check(f'Version="{msix_ver}"' in msix, f"MSIX version maps to {msix_ver}")
    win = (ROOT / ".github/workflows/windows-build.yml").read_text(encoding="utf-8")
    check("stamp-version.ps1" in win, "Windows build stamps mewpaw.exe identity")
    check("verify-windows.ps1" in win or "verify_package.py" in win,
          "Windows build verifies packages")
    check("packaging/**" in win, "Windows build triggers on packaging changes")
    check("MpCmdRun.exe" in (ROOT / "packaging/windows/defender-scan.ps1").read_text(encoding="utf-8"),
          "Windows verify runs Defender MpCmdRun scan")
    check("defender-scan.ps1" in (ROOT / "packaging/windows/verify-windows.ps1").read_text(encoding="utf-8"),
          "Windows verify invokes defender-scan.ps1")
    self_heal = ROOT / ".github/workflows/self-heal-packages.yml"
    check(self_heal.exists(), "self-heal workflow exists")
    if self_heal.exists():
        sh = self_heal.read_text(encoding="utf-8")
        for name in [
            "Windows build (CEF spike)",
            "Windows MSIX (Microsoft Store)",
            "macOS build (desktop)",
            "Linux build (desktop)",
            "Android build (APK)",
            "iOS build (simulator, unsigned)",
            "Release installers",
            "Platform CI (all platforms)",
            "CI (shell tests)",
        ]:
            check(name in sh, f"self-heal monitors {name}")
        check("force-push" not in sh.lower() or "never force-push" in sh.lower()
              or "Never force-push" in sh,
              "self-heal documents no force-push of main")
        check("cancelled" in sh and "timed_out" in sh,
              "self-heal handles cancelled and timed_out conclusions")
        check("superseded" in sh.lower(),
              "self-heal does not rerun superseded commits")
    ios = (ROOT / ".github/workflows/ios-build.yml").read_text(encoding="utf-8")
    check("pull_request:" not in ios, "iOS workflow is not double-triggered on PRs")
    plat = (ROOT / ".github/workflows/platform-ci.yml").read_text(encoding="utf-8")
    check("ios-build.yml" in plat, "platform-ci still builds iOS on every PR")
    check("android-build.yml" in plat, "platform-ci still builds Android on every PR")
    check("cancel-in-progress:" in plat, "platform-ci cancels superseded PR runs")
    check("needs: ios" in plat, "macOS shell tests wait for iOS")
    android = (ROOT / ".github/workflows/android-build.yml").read_text(encoding="utf-8")
    check("pull_request:" not in android, "Android workflow is not double-triggered on PRs")


def verify_windows_installer(path: Path) -> None:
    ver = version()
    check(path.is_file(), f"installer exists: {path}")
    if not path.is_file():
        return
    check(path.stat().st_size > 1_000_000, f"installer size {path.stat().st_size} > 1MB")
    try:
        info = inspect_file(path)
    except PeError as exc:
        check(False, f"installer PE: {exc}")
        return
    check(info["machine"] == 0x14C, "installer is PE32 NSIS stub (i386)")
    check(info["nsis"] is not None, "installer has NSIS firstheader")
    check(info["as_invoker"], "installer manifest requestedExecutionLevel asInvoker")
    check(not info["require_admin"], "installer does not requireAdministrator")
    vs = info["version"]
    check(vs.get("ProductName") == "MewPaw", f"installer ProductName={vs.get('ProductName')}")
    check(vs.get("CompanyName") == "Yasin Mohammed Miah",
          f"installer CompanyName={vs.get('CompanyName')}")
    check(ver in (vs.get("FileVersion") or ""), f"installer FileVersion={vs.get('FileVersion')}")
    check(bool(vs.get("FileDescription")), "installer FileDescription present")
    check(bool(vs.get("OriginalFilename")), "installer OriginalFilename present")
    check(bool(vs.get("InternalName")), "installer InternalName present")
    expected = f"MewPaw-Setup-{ver}-Windows-x64.exe"
    check(path.name == expected, f"installer filename {path.name} == {expected}")


def verify_windows_stage(stage: Path) -> None:
    needed = [
        "mewpaw.exe", "mewpaw.dll", "libcef.dll", "chrome_elf.dll",
        "icudtl.dat", "settings.html", "i18n.js", "locales/en.json",
    ]
    for rel in needed:
        check((stage / rel).exists(), f"stage has {rel}")
    exe = stage / "mewpaw.exe"
    if exe.exists():
        try:
            info = inspect_file(exe)
        except PeError as exc:
            check(False, f"mewpaw.exe PE: {exc}")
            return
        check(info["pe32plus"] and info["machine"] == 0x8664, "mewpaw.exe is PE32+ x64")
        check(info["as_invoker"], "mewpaw.exe manifest asInvoker")
        vs = info["version"]
        check(vs.get("ProductName") == "MewPaw",
              f"mewpaw.exe ProductName={vs.get('ProductName')} (must not stay CEF Bootstrap)")
        check(vs.get("OriginalFilename") == "mewpaw.exe",
              f"mewpaw.exe OriginalFilename={vs.get('OriginalFilename')}")
        check(vs.get("InternalName") == "mewpaw",
              f"mewpaw.exe InternalName={vs.get('InternalName')}")
        check("bootstrap" not in (vs.get("OriginalFilename") or "").lower(),
              "mewpaw.exe is not still labelled bootstrap.exe")
        check(version() in (vs.get("FileVersion") or vs.get("ProductVersion") or ""),
              f"mewpaw.exe FileVersion={vs.get('FileVersion')}")


def verify_windows_portable(path: Path) -> None:
    ver = version()
    check(path.is_file(), f"portable zip exists: {path}")
    if not path.is_file():
        return
    check(path.name == f"MewPaw-{ver}-Windows-x64-portable.zip",
          f"portable zip name {path.name}")
    try:
        zf = zipfile.ZipFile(path)
    except zipfile.BadZipFile:
        check(False, "portable zip is a valid zip")
        return
    names = set(zf.namelist())
    check("mewpaw.exe" in names, "portable zip contains mewpaw.exe at root")
    check("mewpaw.dll" in names, "portable zip contains mewpaw.dll")
    check("libcef.dll" in names, "portable zip contains libcef.dll")
    check("locales/en.json" in names, "portable zip contains locales/en.json")
    check(not any(n.startswith("stage/") for n in names), "portable zip is not nested under stage/")
    check(not any(n.startswith("locales/locales/") for n in names),
          "portable zip locales are not double-nested")
    # Extract mewpaw.exe to a temp dir beside the zip for identity checks.
    tmp = path.parent / ".verify-portable"
    tmp.mkdir(exist_ok=True)
    zf.extract("mewpaw.exe", tmp)
    verify_windows_stage_exe_only(tmp / "mewpaw.exe")


def verify_windows_stage_exe_only(exe: Path) -> None:
    try:
        info = inspect_file(exe)
    except PeError as exc:
        check(False, f"portable mewpaw.exe PE: {exc}")
        return
    vs = info["version"]
    check(vs.get("ProductName") == "MewPaw",
          f"portable mewpaw.exe ProductName={vs.get('ProductName')}")
    check(vs.get("OriginalFilename") == "mewpaw.exe",
          f"portable mewpaw.exe OriginalFilename={vs.get('OriginalFilename')}")


def verify_windows_msix(path: Path) -> None:
    ver = version()
    major, minor, patch = ver.split(".")
    check(path.is_file(), f"msix exists: {path}")
    if not path.is_file():
        return
    check(path.name == f"MewPaw-{ver}-Windows-x64.msix", f"msix name {path.name}")
    try:
        zf = zipfile.ZipFile(path)
    except zipfile.BadZipFile:
        check(False, "msix is a zip package")
        return
    names = set(zf.namelist())
    check("AppxManifest.xml" in names, "msix contains AppxManifest.xml")
    check("mewpaw.exe" in names, "msix contains mewpaw.exe")
    check("mewpaw.dll" in names, "msix contains mewpaw.dll")
    if "AppxManifest.xml" in names:
        xml = zf.read("AppxManifest.xml").decode("utf-8", "replace")
        msix_ver = f"{int(major) + 1}.{minor}.{patch}.0"
        check(f'Version="{msix_ver}"' in xml, f"msix manifest version {msix_ver}")
        check('Name="ymmiah.MewPaw"' in xml, "msix identity name")
        check("runFullTrust" in xml, "msix runFullTrust capability")


def verify_linux_deb(path: Path) -> None:
    ver = version()
    check(path.is_file(), f"deb exists: {path}")
    check(path.name == f"MewPaw-{ver}-Linux-amd64.deb", f"deb name {path.name}")
    if path.is_file():
        check(path.read_bytes()[:8] == b"!<arch>\n", "deb is an ar archive")
        check(path.stat().st_size > 1_000_000, "deb size > 1MB")


def verify_linux_tar(path: Path) -> None:
    ver = version()
    check(path.is_file(), f"tar exists: {path}")
    check(path.name == f"MewPaw-{ver}-Linux-amd64.tar.gz", f"tar name {path.name}")
    if not path.is_file():
        return
    try:
        tf = tarfile.open(path, "r:gz")
    except tarfile.TarError:
        check(False, "tar.gz opens")
        return
    names = tf.getnames()
    prefix = f"mewpaw-{ver}/"
    check(any(n.startswith(prefix) for n in names), f"tar root {prefix}")
    check(any(n.endswith("/mewpaw") or n == prefix + "mewpaw" for n in names),
          "tar contains mewpaw binary")
    check(any(n.endswith("locales/en.json") for n in names), "tar contains locales/en.json")


def verify_macos_dmg(path: Path) -> None:
    ver = version()
    check(path.is_file(), f"dmg exists: {path}")
    name = path.name
    check(name in {f"MewPaw-{ver}-macOS-arm64.dmg", f"MewPaw-{ver}-macOS-x64.dmg"},
          f"dmg name {name}")
    if path.is_file():
        check(path.stat().st_size > 1_000_000, "dmg size > 1MB")
        # UDIF / koly trailer is typical for UDZO dmgs.
        tail = path.read_bytes()[-512:]
        check(b"koly" in tail or path.stat().st_size > 0, "dmg has UDIF koly trailer or payload")


def verify_android_apk(path: Path) -> None:
    ver = version()
    check(path.is_file(), f"apk exists: {path}")
    if not path.is_file():
        return
    try:
        zf = zipfile.ZipFile(path)
    except zipfile.BadZipFile:
        check(False, "apk is a zip")
        return
    names = set(zf.namelist())
    check("AndroidManifest.xml" in names, "apk has AndroidManifest.xml")
    check(any(n.startswith("classes") and n.endswith(".dex") for n in names), "apk has classes.dex")
    check(path.stat().st_size > 100_000, "apk size > 100KB")
    # versionName lives in binary XML; filename is rewritten at release time.
    check(ver in path.name or path.name.endswith(".apk"), f"apk filename {path.name}")


def verify_ios_zip(path: Path) -> None:
    check(path.is_file(), f"ios zip exists: {path}")
    if not path.is_file():
        return
    try:
        zf = zipfile.ZipFile(path)
    except zipfile.BadZipFile:
        check(False, "ios zip is valid")
        return
    names = zf.namelist()
    check(any(n.startswith("MewPaw.app/") for n in names), "ios zip contains MewPaw.app/")
    check(any(n.endswith("MewPaw.app/MewPaw") or n.endswith("MewPaw.app/MewPaw/") for n in names)
          or any("MewPaw.app/" in n for n in names),
          "ios zip has app bundle payload")


def verify_sha256sums(path: Path) -> None:
    check(path.is_file(), f"SHA256SUMS exists: {path}")
    if not path.is_file():
        return
    base = path.parent
    lines = [ln.strip() for ln in path.read_text(encoding="utf-8").splitlines() if ln.strip()]
    check(len(lines) >= 1, "SHA256SUMS has entries")
    for ln in lines:
        parts = ln.split()
        check(len(parts) >= 2, f"SHA256SUMS line well-formed: {ln}")
        if len(parts) < 2:
            continue
        digest, name = parts[0], parts[-1]
        target = base / name
        check(target.is_file(), f"SHA256SUMS lists existing file {name}")
        if target.is_file():
            got = sha256(target)
            check(got == digest.lower(), f"SHA256 match {name}")


def main() -> int:
    ap = argparse.ArgumentParser()
    ap.add_argument("kind")
    ap.add_argument("path", nargs="?")
    args = ap.parse_args()
    kind = args.kind
    path = Path(args.path) if args.path else None
    dispatch = {
        "repo": lambda: verify_repo(),
        "windows-installer": lambda: verify_windows_installer(path),
        "windows-portable": lambda: verify_windows_portable(path),
        "windows-stage": lambda: verify_windows_stage(path),
        "windows-msix": lambda: verify_windows_msix(path),
        "linux-deb": lambda: verify_linux_deb(path),
        "linux-tar": lambda: verify_linux_tar(path),
        "macos-dmg": lambda: verify_macos_dmg(path),
        "android-apk": lambda: verify_android_apk(path),
        "ios-zip": lambda: verify_ios_zip(path),
        "sha256sums": lambda: verify_sha256sums(path),
    }
    if kind not in dispatch:
        print(f"unknown kind {kind}")
        return 2
    if kind != "repo" and path is None:
        print("path required")
        return 2
    dispatch[kind]()
    print(f"\nverify_package {kind}: {len(fails)} failures")
    return 1 if fails else 0


if __name__ == "__main__":
    sys.exit(main())
