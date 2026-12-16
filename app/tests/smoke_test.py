#!/usr/bin/env python3
"""Smoke test: files, themes, PawShield levels, assets exist. No deps."""
import pathlib, sys
root = pathlib.Path(__file__).resolve().parent.parent
html = (root / "index.html").read_text(encoding="utf-8")
checks = []
def check(name, ok): checks.append((name, bool(ok)))
for f in ["index.html","server.py","pages/start.html","pages/demo.html",
          "assets/logo.webp","assets/update.mp4","assets/mewpaw-launch.wav",
          "assets/mewpaw-launch-long.wav","assets/mewpaw-security-alert.wav",
          "assets/mewpaw-update-ready.wav","js/antiphishing.js","js/downloads.js","js/fingerprint.js","tests/v1.test.js","FEATURES.md"]:
    check(f"file {f}", (root/f).exists() and (root/f).stat().st_size > 0)
for theme in ["midnight","cloud","violet","system"]:
    check(f"theme {theme}", f'data-theme="{theme}"' in html or f'value="{theme}"' in html)
for token in ["--bg","--surface","--text","--accent:#8B5CF6"]:
    check(f"token {token}", token in html)
for level in ["standard","strong","maximum"]:
    check(f"PawShield level {level}", f'data-level="{level}"' in html and f"{level}:" in html)
for feat in ["EyeDropper","Reader mode","OSINT","Magnifier","PawShield",
             "Ask AutoMoto","offline tunnel","Export backup","Import backup",
             "localStorage","prefers-reduced-motion","update.mp4",
             "mewpaw-security-alert.wav","newTab","navigate","phishModal","dlModal","fpModal","Download manager","Fingerprint test","Phishing demo","demo simulation","Go to the real site"]:
    check(f"feature {feat}", feat in html)
failed = [n for n, ok in checks if not ok]
for n, ok in checks: print(("PASS " if ok else "FAIL ") + n)
print(f"\n{len(checks)-len(failed)}/{len(checks)} passed")
sys.exit(1 if failed else 0)
