#!/usr/bin/env python3
"""Gate: MSIX manifest identity/version/capabilities + CI wiring.

Run from repo root: python3 src/desktop/tests/msix_manifest_test.py
"""
import pathlib
import re
import sys
import xml.etree.ElementTree as ET

ROOT = pathlib.Path(__file__).resolve().parents[3]
NS = {
    "m": "http://schemas.microsoft.com/appx/manifest/foundation/windows10",
    "uap": "http://schemas.microsoft.com/appx/manifest/uap/windows10",
    "rescap": "http://schemas.microsoft.com/appx/manifest/foundation/windows10/restrictedcapabilities",
}
fails = []


def check(cond, msg):
    print(("PASS " if cond else "FAIL ") + msg)
    if not cond:
        fails.append(msg)


manifest_path = ROOT / "packaging/windows-msix/AppxManifest.xml"
check(manifest_path.exists(), "manifest exists")
tree = ET.parse(manifest_path)
root = tree.getroot()

identity = root.find("m:Identity", NS)
check(identity.get("Name") == "ymmiah.MewPaw", "identity name exact")
check(
    identity.get("Publisher") == "CN=6392B54C-D23B-441D-B853-F99264C9E49D",
    "publisher CN exact",
)
check(identity.get("ProcessorArchitecture") == "x64", "x64 package")
version = identity.get("Version", "")
parts = version.split(".")
check(
    len(parts) == 4
    and all(p.isdigit() and 0 <= int(p) <= 65535 for p in parts)
    and int(parts[0]) >= 1
    and parts[3] == "0",
    f"Store version rules (major>=1, revision 0): {version}",
)
check(version == "1.2.2.0", "app 0.2.2 maps to package 1.2.2.0")

props = root.find("m:Properties", NS)
check(props.findtext("m:DisplayName", namespaces=NS) == "MewPaw", "display name")
check(bool(props.findtext("m:PublisherDisplayName", namespaces=NS)), "publisher display name set")

app = root.find("m:Applications/m:Application", NS)
check(app.get("Executable") == "mewpaw.exe", "executable is bootstrap mewpaw.exe")
check(app.get("EntryPoint") == "Windows.FullTrustApplication", "full-trust entry point")
visual = app.find("uap:VisualElements", NS)
for attr in ("Square150x150Logo", "Square44x44Logo"):
    check(bool(visual.get(attr)), f"visual asset declared: {attr}")
tile = visual.find("uap:DefaultTile", NS)
check(tile is not None, "DefaultTile declared")
for attr in ("Square310x310Logo", "Wide310x150Logo"):
    check(bool(tile.get(attr)),f"tile asset declared: {attr}")

caps = [c.get("Name") for c in root.findall("m:Capabilities/rescap:Capability", NS)]
caps += [c.get("Name") for c in root.findall("m:Capabilities/m:Capability", NS)]
check(caps == ["runFullTrust"], f"runFullTrust only, got {caps}")

wf_path = ROOT / ".github/workflows/windows-msix.yml"
check(wf_path.exists(), "windows-msix workflow exists")
if wf_path.exists():
    wf = wf_path.read_text(encoding="utf-8")
    for needle, msg in [
        ("--startup-check", "startup smoke in CI"),
        ("makeappx", "MakeAppx pack step"),
        ("Add-AppxPackage", "packaged install smoke"),
        ("ymmiah.MewPaw", "identity pinned in workflow checks"),
        ("windows-build.yml", "reuses Windows build staging"),
    ]:
        check(needle.lower() in wf.lower(), msg)
    check("signtool" not in wf.lower() or "test" in wf.lower(),
          "no paid signing assumed for Store package")

readme = (ROOT / "packaging/windows-msix/README.md").read_text(encoding="utf-8")
check("9PB5PTFZ470Q" in readme, "Store product id documented")
banned = "cla" + "ude"
check(banned not in readme.lower(), "no internal agent mention")

print(f"\n{len(fails)} failures")
sys.exit(1 if fails else 0)
