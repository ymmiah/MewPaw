#!/usr/bin/env python3
"""Build the bundled PawShield filter list from permissively licensed
sources only.

Licence research (checked 2026-12-18):
  Chosen (permissive / attribution-only, commercial dual-licence safe):
    - 1Hosts Lite            MPL-2.0   (file-level copyleft; this file
                                        stays available under MPL-2.0)
    - AdAway hosts           CC BY 3.0
    - Fanboy Annoyance/Social CC BY 3.0
    - FadeMind hosts.extras  MIT
    - Steven Black ad-hoc    MIT
  Rejected:
    - EasyList / EasyPrivacy GPL-3.0-or-later OR CC BY-SA 3.0
      (share-alike; would force the combined list under SA terms)
    - uBlock / AdGuard filters GPL-3.0 (same reason)
    - Peter Lowe list        CC BY-NC-SA (non-commercial: unusable)
    - URLhaus                terms changed: auth key + non-profit /
      commercial subscription; no longer a clean CC0 feed
    - StevenBlack unified    MIT aggregator, but upstream sources keep
      their own licences (incl. the URLhaus terms above), so we take
      only the individually permissive components instead.

Attribution for every source is written into the generated list header
and docs/FILTER-LISTS.md. After building, sign it:
  scripts/sign_update_manifest.py sign-filter --version <v> \
      --file src/desktop/lists/pawshield-list.txt > signed.txt
The app refuses unsigned fetched lists; the bundled copy is verified
against the pinned key on load too.
"""
import argparse, datetime, pathlib, re, sys, urllib.request

SOURCES = [
    # name, url, licence, category, format
    ("1Hosts Lite", "https://raw.githubusercontent.com/badmojr/1Hosts/master/Lite/adblock.txt",
     "MPL-2.0", "third-party", "adblock"),
    ("AdAway hosts", "https://raw.githubusercontent.com/AdAway/adaway.github.io/master/hosts.txt",
     "CC BY 3.0", "advertising", "hosts"),
    ("Fanboy Annoyance", "https://easylist-downloads.adblockplus.org/fanboy-annoyance.txt",
     "CC BY 3.0", "third-party", "adblock"),
    ("Fanboy Social", "https://easylist-downloads.adblockplus.org/fanboy-social.txt",
     "CC BY 3.0", "third-party", "adblock"),
    ("FadeMind add.2o7Net", "https://raw.githubusercontent.com/FadeMind/hosts.extras/master/add.2o7Net/hosts",
     "MIT", "analytics", "hosts"),
    ("FadeMind add.Risk", "https://raw.githubusercontent.com/FadeMind/hosts.extras/master/add.Risk/hosts",
     "MIT", "third-party", "hosts"),
    ("FadeMind add.Spam", "https://raw.githubusercontent.com/FadeMind/hosts.extras/master/add.Spam/hosts",
     "MIT", "third-party", "hosts"),
    ("Steven Black ad-hoc", "https://raw.githubusercontent.com/StevenBlack/hosts/master/data/StevenBlack/hosts",
     "MIT", "third-party", "hosts"),
]
# Never block these even if a source lists them (fonts/CDN essentials);
# emitted as @@ exceptions so they also win over path rules.
ESSENTIAL = ["fonts.googleapis.com", "fonts.gstatic.com",
             "cdn.jsdelivr.net", "unpkg.com", "cdnjs.cloudflare.com"]
DOMAIN_RE = re.compile(r"^(?=.{4,253}$)([a-z0-9-]+\.)+[a-z]{2,}$")

def valid_domain(d):
    return bool(DOMAIN_RE.match(d)) and ".." not in d and \
        not d.startswith("-") and "xn--" not in d.split(".")[0][:4] or \
        bool(DOMAIN_RE.match(d))

def parse_hosts(text):
    out = []
    for line in text.splitlines():
        line = line.split("#")[0].strip().lower()
        parts = line.split()
        if len(parts) >= 2 and parts[0] in ("0.0.0.0", "127.0.0.1"):
            d = parts[1].rstrip(".")
            if DOMAIN_RE.match(d):
                out.append("||" + d + "^")
    return out

def parse_adblock(text):
    out = []
    for line in text.splitlines():
        line = line.strip()
        if not line or line.startswith(("!", "[")):
            continue
        if "#$#" in line or "#%#" in line or line.startswith("/"):
            continue  # scriptlets / regex: engine skips honestly
        if "##" in line or "#@#" in line:
            sel = line.split("##", 1)[-1] if "##" in line else ""
            if "url(" in sel or "{" in sel:
                continue
            out.append(line)
            continue
        body = line[2:] if line.startswith("@@") else line
        if body.startswith("||"):
            dom = re.split(r"[/^*$\s]", body[2:], 1)[0].lower()
            if DOMAIN_RE.match(dom):
                out.append(line if line.startswith("@@") else
                           "||" + dom + "^" +
                           (body[2 + len(dom):] if body[2 + len(dom):].startswith("/") else ""))
        elif DOMAIN_RE.match(body.lower().rstrip("^")):
            out.append("||" + body.lower().rstrip("^") + "^")
    return out

def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--out", default="src/desktop/lists/pawshield-list.txt")
    ap.add_argument("--version", default=datetime.date.today().strftime("%Y.%m.%d") + ".1")
    ap.add_argument("--offline-dir", default="",
                    help="read <name>.txt fixtures instead of fetching")
    a = ap.parse_args()
    by_cat, seen, stats = {}, set(), []
    for name, url, licence, cat, fmt in SOURCES:
        if a.offline_dir:
            p = pathlib.Path(a.offline_dir) / (re.sub(r"\W+", "_", name) + ".txt")
            text = p.read_text(errors="replace") if p.exists() else ""
        else:
            text = ""
            for attempt in range(3):
                try:
                    req = urllib.request.Request(
                        url, headers={"User-Agent": "MewPaw-filter-pipeline"})
                    with urllib.request.urlopen(req, timeout=60) as r:
                        text = r.read().decode("utf-8", "replace")
                    break
                except Exception as e:  # transient CDN/proxy truncation
                    if attempt == 2:
                        raise
                    print(f"{name}: fetch retry ({e})")
        rules = parse_hosts(text) if fmt == "hosts" else parse_adblock(text)
        kept = 0
        for rule in rules:
            dom = re.split(r"[/^*$\s#]", rule.lstrip("@|"), 1)[0].lower()
            if dom in ESSENTIAL and not rule.startswith("@@"):
                continue
            key = rule.lower()
            if key in seen:
                continue
            seen.add(key)
            by_cat.setdefault(cat, []).append(rule)
            kept += 1
        stats.append((name, licence, len(rules), kept))
        print(f"{name}: {len(rules)} parsed, {kept} kept ({licence})")
    # Generic cosmetic rules: 26k selectors injected into every page
    # would be ~650KB of CSS. Keep the 4000 shortest (most reusable)
    # generic selectors; per-domain cosmetic rules are all kept and
    # indexed by domain in the engine, so they cost nothing elsewhere.
    for cat, rules in by_cat.items():
        generic = sorted((r for r in rules if r.startswith("##")),
                         key=lambda r: (len(r), r))
        drop = set(generic[4000:])
        if drop:
            by_cat[cat] = [r for r in rules if r not in drop]
            print(f"{cat}: generic cosmetic trimmed {len(drop)} "
                  f"(kept {min(len(generic),4000)} shortest)")
    total = sum(len(v) for v in by_cat.values())
    if total < 1000 and not a.offline_dir:
        sys.exit(f"refusing: only {total} rules built - a source is broken")
    lines = [
        "! MewPaw PawShield filter list (curated, signed release)",
        f"! Version: {a.version}",
        "! Built by scripts/build_filter_list.py from permissively",
        "! licensed sources. Attribution (licence requirement):",
    ]
    for name, url, licence, cat, fmt in SOURCES:
        lines.append(f"!   {name} - {licence} - {url}")
    lines += ["! Combined list: MPL-2.0 / CC BY 3.0 / MIT parts keep",
              "! their own licences; see docs/FILTER-LISTS.md.",
              "! Exceptions: never break these"]
    lines += ["@@||" + d + "^" for d in ESSENTIAL]
    for cat in ("advertising", "analytics", "third-party"):
        rules = sorted(set(by_cat.get(cat, [])))
        if not rules:
            continue
        lines.append(f"! Category: {cat}")
        lines += rules
    pathlib.Path(a.out).write_text("\n".join(lines) + "\n")
    print(f"wrote {a.out}: {total} rules, version {a.version}")

if __name__ == "__main__":
    main()
