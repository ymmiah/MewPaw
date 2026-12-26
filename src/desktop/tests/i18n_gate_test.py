#!/usr/bin/env python3
"""PAW-16: locale JSON validity, key parity, and data-i18n coverage."""
import json
import pathlib
import re
import sys

ROOT = pathlib.Path(__file__).resolve().parents[3]
DESK = ROOT / "src/desktop"
fails = []


def check(cond, msg):
    print(("PASS " if cond else "FAIL ") + msg)
    if not cond:
        fails.append(msg)


locs = {}
for code in ("en", "ur", "bn"):
    path = DESK / f"locales/{code}.json"
    check(path.exists(), f"locale file {code}.json exists")
    try:
        locs[code] = json.loads(path.read_text(encoding="utf-8"))
        check(isinstance(locs[code], dict), f"{code}.json is a JSON object")
    except Exception as exc:
        check(False, f"{code}.json parses ({exc})")
        locs[code] = {}

en_keys = set(locs.get("en", {})) - {"_meta"}
check(len(en_keys) >= 80, f"English locale has broad key coverage ({len(en_keys)})")
for code, data in locs.items():
    keys = set(data) - {"_meta"}
    check(keys == en_keys, f"{code}.json keys match English")
    meta = data.get("_meta") or {}
    check(meta.get("code") == code, f"{code}.json _meta.code")
    check(meta.get("dir") in ("ltr", "rtl"), f"{code}.json _meta.dir")
    for k, v in data.items():
        if k == "_meta":
            continue
        check(isinstance(v, str) and v, f"{code}.json {k} is a non-empty string")

check(locs.get("ur", {}).get("_meta", {}).get("dir") == "rtl", "Urdu locale is RTL")

html_files = [
    DESK / "ui.html",
    DESK / "settings.html",
    DESK / "interstitial.html",
]
used = set()
attr_re = re.compile(
    r'data-i18n(?:-placeholder|-ph|-title|-aria-label)?="([^"]+)"'
)
for path in html_files:
    text = path.read_text(encoding="utf-8")
    found = attr_re.findall(text)
    check(len(found) > 0, f"{path.name} has data-i18n attributes")
    used.update(found)

missing = sorted(k for k in used if k not in en_keys)
check(not missing, f"every data-i18n key exists in en.json (missing: {missing[:12]})")

i18n_js = (DESK / "i18n.js").read_text(encoding="utf-8")
check("locales/" in i18n_js and "locale-load|" in i18n_js, "i18n.js loads bundled JSON and IPC fallback")
check("data-i18n-placeholder" in i18n_js and "data-i18n-title" in i18n_js
      and "data-i18n-aria-label" in i18n_js, "i18n.js applies placeholder/title/aria-label")
check("_locales" not in (DESK / "ui.js").read_text(encoding="utf-8"),
      "ui.js no longer hard-codes locale maps")

print(f"\ni18n_gate: {len(fails)} failures")
sys.exit(1 if fails else 0)
