import pathlib
import re
import sys

R = pathlib.Path(__file__).resolve().parent.parent
ui = (R / "ui.html").read_text(encoding="utf-8")
start = (R / "start.html").read_text(encoding="utf-8")
main_cc = (R / "main.cc").read_text(encoding="utf-8")
cmake = (R / "CMakeLists.txt").read_text(encoding="utf-8")
fails = []


def check_css_balance(label: str, css_text: str) -> None:
    # Strip CSS comments
    clean = re.sub(r"/\*.*?\*/", "", css_text, flags=re.S)
    depth_b = 0
    depth_p = 0
    for ch in clean:
        if ch == "{":
            depth_b += 1
        elif ch == "}":
            depth_b -= 1
            if depth_b < 0:
                fails.append(f"{label} extra '}}' in CSS")
                return
        elif ch == "(":
            depth_p += 1
        elif ch == ")":
            depth_p -= 1
            if depth_p < 0:
                fails.append(f"{label} extra ')' in CSS")
                return
    if depth_b != 0:
        fails.append(f"{label} unbalanced '{{}}' ({depth_b})")
    if depth_p != 0:
        fails.append(f"{label} unbalanced '()' ({depth_p})")
    if re.search(r"background\s*:\s*var\([^)]+\)\s*,", clean):
        fails.append(f"{label} malformed comma-separated background var()")


# 1. Forbidden strings, purple leftovers, and emoji
for name, s in [("ui", ui), ("start", start)]:
    for bad in [
        "silkBar",
        "#splash",
        "radial-gradient",
        "#8B5CF6",
        "#8b5cf6",
        "#7c3aed",
        "#e9d5ff",
        "rgba(139,92,246",
        "Ask AutoMoto",
        "AutoMoto",
        "ChatGPT",
        "logo.webp",
        "'var(--mp-accent)'",
    ]:
        if bad in s:
            fails.append(f"{name} contains forbidden '{bad}'")
    if re.search(r"[\U0001F300-\U0001FAFF\u2600-\u27BF]", s):
        fails.append(f"{name} contains emoji")

# 2. CSS brace & parenthesis balance in ui.html, start.html, and themes/*.css
for name, s in [("ui.html", ui), ("start.html", start)]:
    styles = re.findall(r"<style[^>]*>(.*?)</style>", s, flags=re.S)
    if not styles:
        fails.append(f"{name} missing <style>")
    for idx, st in enumerate(styles):
        check_css_balance(f"{name} style[{idx}]", st)

for theme in ["obsidian-gold", "brushed-titanium", "porcelain-pearl", "emerald-vault"]:
    tf = R / f"themes/{theme}.css"
    if theme not in ui or not tf.exists():
        fails.append(f"theme {theme} missing")
    else:
        check_css_balance(tf.name, tf.read_text(encoding="utf-8"))

# 3. Bespoke 1.5px icon pack + active usage in ui.html + CMakeLists asset copy
icons = list((R / "icons").glob("mp-icon-*.svg"))
if len(icons) < 24:
    fails.append("icon pack has fewer than 24 mp-icon-*.svg files")
for i in icons:
    s = i.read_text(encoding="utf-8")
    if 'stroke-width="1.5"' not in s or "currentColor" not in s:
        fails.append(f"icon {i.name} missing stroke-width=1.5 or currentColor")

mp_refs = set(re.findall(r"#(mp-icon-[a-z-]+)", ui))
if len(mp_refs) < 10:
    fails.append(f"ui.html references too few bespoke mp-icon-* symbols ({len(mp_refs)})")
if "mewpaw-vault-paw" not in ui or "mewpaw-vault-paw" not in start:
    fails.append("mewpaw-vault-paw emblem missing from ui.html or start.html")
if "/icons" not in cmake or "/themes" not in cmake:
    fails.append("CMakeLists.txt does not copy icons/ and themes/ beside executable")

# 4. Real left tab rail, 3-mode layout, Ctrl+B, #statusBar, file:// masking, safe listeners
for req in [
    'id="tabRail"',
    'id="railTabs"',
    'id="railTip"',
    'id="statusBar"',
    'id="internalBadge"',
    "isInternalUrl",
    "data-tab-layout",
    "toggleRail",
    "data-send=",
]:
    if req not in ui:
        fails.append(f"ui.html missing required feature '{req}'")

script_part = ui[ui.find("<script>") :] if "<script>" in ui else ""
if re.search(r'onclick="[^"]*\$\{', script_part):
    fails.append("ui.html <script> still has interpolated inline onclick handlers")

# 5. main.cc theme propagation to start.html
if '?theme=" + NormalizeTheme(g_theme)' not in main_cc:
    fails.append("main.cc missing ?theme= propagation to start.html")
if "window.applyTheme" not in main_cc or "window.applyTheme" not in start:
    fails.append("live window.applyTheme propagation missing between main.cc and start.html")

# 6. PAW-02 panels/menu/popover/settings, dock+sidebar removal
for req in ['id="appMenu"','id="appMenuBtn"','BROWSE','MEWPAW TOOLS','SYSTEM',
            'Ctrl+T','Ctrl+Shift+N','Ctrl+H','Ctrl+B','Ctrl+J','Ctrl+,','Ctrl+Q',
            'id="downloadVault"','Download Vault','data-dl-seg','Range 206 Verified',
            'ETag Locked','SHA-256','zero restart','Copy URL','Copy SHA-256',
            'id="shieldPopover"','width:360px','Protected','Copy Shield Report',
            'Clear Site Data','id="settingsSurface"','Appearance &amp; Theme Sync',
            'Privacy &amp; PawShield','Downloads &amp; Storage','Permissions',
            'Security &amp; Encrypted DNS','Keyboard Shortcuts','Extensions',
            'Containers','themePreview','mp-toggle','mp-seg','data-copy',
            'Copied','panel-close','shell-height']:
    if req not in ui:
        fails.append(f"PAW-02 ui.html missing '{req}'")
for bad in ['id="dock"','dockPill','toggle-dock','p-sidebar','id="sidebar"','230px multi']:
    if bad in ui:
        fails.append(f"PAW-02 ui.html still contains removed '{bad}'")
for bad in ['g_dock_view','g_sidebar_view','ToggleDock','panel=dock','panel=sidebar']:
    if bad in main_cc:
        fails.append(f"PAW-02 main.cc still contains removed '{bad}'")
for req in ['OpenPanel("downloads", 600)','OpenPanel("shield", 360)',
            'OpenPanel("settings", 1100)','?panel=panel','g_panel_width',
            'g_top_height','d->etag','rangeOk']:
    if req not in main_cc:
        fails.append(f"PAW-02 main.cc missing '{req}'")
# every shortcut handler incl. macOS Cmd
for req in ['EVENTFLAG_COMMAND_DOWN','EVENTFLAG_CONTROL_DOWN','EVENTFLAG_ALT_DOWN',
            "key == 'T'","key == 'W'","key == 'N'","key == 'L'","key == 'D'",
            "key == 'R'",'0x74',"key == 'J'",'0xBC',"key == 'F'","key == 'B'",
            '0x09',"'1'","'9'",'0x25','0x27',"key == 'H'","key == 'Q'",
            'g_closed_tabs','AddPrivateTab()','ShredSiteNow']:
    if req not in main_cc:
        fails.append(f"PAW-02 shortcut handler missing '{req}'")
# computed-style-ish: panel widths + tokens in CSS
for req in ['#shieldPopover{width:360px}','var(--mp-accent)','var(--mp-border-accent)']:
    if req not in ui:
        fails.append(f"PAW-02 CSS missing '{req}'")
if 'linear-gradient' in ui or 'radial-gradient' in ui:
    fails.append("PAW-02 ui.html contains gradient")


if fails:
    print("FAIL:", fails)
    sys.exit(1)

print(f"ui_luxury {len(icons)} icons ({len(mp_refs)} wired), 4 themes, CSS/rail/statusBar/masking/theme-sync + PAW-02 panels/menu/shortcuts OK")
sys.exit(0)
