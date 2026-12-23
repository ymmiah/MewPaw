# Desktop shell UI regression tests, including slide-over panel nesting:
# every CSS-whitelisted panel must stay a direct slide-over child.
import pathlib
import re
import sys

R = pathlib.Path(__file__).resolve().parent.parent
ui_html = (R / "ui.html").read_text(encoding="utf-8")
ui_js = (R / "ui.js").read_text(encoding="utf-8") if (R / "ui.js").exists() else ""
ui = ui_html + "\n" + ui_js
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
for name, s in [("ui.html", ui_html), ("start.html", start)]:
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

if "<script>" in ui_html.replace('<script src="ui.js">', ""):
    fails.append("ui.html still has an inline <script> block")
if "script-src 'unsafe-inline'" in ui_html:
    fails.append("ui.html CSP still allows script unsafe-inline")
if 'src="ui.js"' not in ui_html or not ui_js:
    fails.append("ui.html does not load bundled ui.js")
if re.search(r'onclick="[^"]*\$\{', ui_js):
    fails.append("ui.js still has interpolated inline onclick handlers")
if re.search(r"\son(click|input|change|load|error|submit)=", ui_html):
    fails.append("ui.html still has inline event handlers")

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
            # PAW-16: settings is a full tab, not a slide-over panel
            'IsSettingsRoute','IsExactSettingsUrl','settings.html',
            '?panel=panel','g_panel_width',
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

# 7. Review fixes: find bar, panel routing, settings wiring, polish
for req in ['id="findBar"', 'id="findInput"', 'id="findNext"', 'id="findPrev"',
            'id="findClose"', 'id="shellToast"', 'StopFinding', 'find-stop',
            'find-next', 'find-prev', 'openFindBar', 'closeFindBar']:
    blob = ui if req.startswith('id=') or req in ('openFindBar', 'closeFindBar') else main_cc
    if req not in ui and req not in main_cc:
        fails.append(f"find-in-page missing '{req}'")
if 'Find(CefString(), true, false, true)' in main_cc:
    fails.append("Ctrl+F still calls Find with an empty search string")
if 'Find(CefString(g_find.query)' not in main_cc:
    fails.append("find-in-page is not wired to CEF Find with the query")
if 'id="shellToast"' not in ui or 'st.classList.toggle' not in ui:
    fails.append("toast/status feedback is not visible outside the slide-over")

if 'data-send="clear-site-data"' not in ui:
    fails.append("Clear Site Data control missing")
if 'id="siteClearConfirm"' not in ui or 'shred-confirm' not in ui:
    fails.append("Clear Site Data has no confirmation step")
if 'action == "clear-site-data"' in main_cc:
    idx = main_cc.find('action == "clear-site-data"')
    chunk = main_cc[idx:idx+180]
    if 'ShredSiteNow()' in chunk:
        fails.append("Clear Site Data still wipes immediately without confirmation")
    if 'shred-site' not in chunk:
        fails.append("Clear Site Data is not aligned with the shred confirmation flow")

# extensions/search must not be overwritten by tools; downloads open the vault
for label, needle in [
    ('search-open', 'if (action == "search-open")'),
    ('extensions-open', 'if (action == "extensions-open")'),
]:
    i = main_cc.find(needle)
    chunk = main_cc[i:i+220] if i >= 0 else ''
    if 'OpenPanel("tools"' in chunk:
        fails.append(f"{label} still opens tools and overwrites the intended panel")
    if 'OpenSettingsSection' not in chunk:
        fails.append(f"{label} does not open the intended settings section")
dl_i = main_cc.find('bool OnBeforeDownload')
dl_chunk = main_cc[dl_i:dl_i+4000] if dl_i >= 0 else ''
if 'OpenPanel("downloads", 600)' not in dl_chunk:
    fails.append("OnBeforeDownload does not open the Download Vault")
if 'OpenPanel("tools", 560)' in dl_chunk:
    fails.append("OnBeforeDownload still opens tools instead of Download Vault")

for req in ['body[data-mode=tools]', 'id="toolsHead"',
            'body[data-mode=settings] #slideover> :not(#settingsSurface)',
            'legacyDup', 'data-set-section="appearance"',
            'data-set-section="shortcuts"', 'data-set-section="security"',
            'data-set-nav="appearance"', 'data-set-nav="shortcuts"',
            'id="trackingToggle"', 'id="soundsToggle"', 'data-doh-pick',
            'Encrypted DNS', 'showSettingsSection', 'mountSettingsBoxes']:
    if req not in ui:
        fails.append(f"settings/tools surface missing '{req}'")
if "map={privacy:'fingerprintBox'" in ui:
    fails.append("settings nav still uses the old jump map")
if 'aria-checked="true" data-send="toggle-tracking"' in ui and "trackingToggle" in ui:
    # initial markup may be true, but state sync must exist
    pass
if "trackingToggle" not in ui or "s.tracking" not in ui:
    fails.append("tracking protection toggle is not bound to app state")
if "soundsToggle" not in ui or "s.muted" not in ui:
    fails.append("sounds toggle is not bound to app state")
if 'dns-doh' not in main_cc or 'g_doh_enabled' not in main_cc:
    fails.append("Encrypted DNS control is not wired to backend state")

if "_cu2.textContent='Copied'" in ui or '_cu2.textContent="Copied"' in ui:
    fails.append("Copy URL still replaces button text and wipes the icon")
if 'flashCopied' not in ui:
    fails.append("Copy URL icon-preserving copied feedback missing")
if "btn.textContent='Copied'" in ui:
    fails.append("copy helper still replaces button textContent")

if 'data-dl-seg="active"' not in ui:
    fails.append("Download Vault Active filter is not using the active segment")
if "activeStates.includes(d.status)" not in ui and "['downloading','queued','scheduled']" not in ui:
    fails.append("Active download filter does not include queued/scheduled")
if "classList.toggle('on',!!s.updateAvailable)" not in ui:
    fails.append("menu update dot is not gated on update availability")
if 'mp-icon-rail' not in ui:
    fails.append("Toggle tab rail is missing the rail/layout icon")
if 'href="#mp-icon-theme-sync"' in ui[ui.find('Toggle tab rail')-180:ui.find('Toggle tab rail')]:
    fails.append("Toggle tab rail still uses the theme-sync icon")
if '.mp-btn.crimson{background:#8E2434' in ui:
    fails.append("crimson button still hard-codes #8E2434 instead of tokens")
if 'var(--mp-danger-strong)' not in ui:
    fails.append("danger colour is not using a CSS design token")
if '(real, labelled where partial) ---- (real, labelled where partial)' in main_cc:
    fails.append("duplicated panel-tools comment remains in main.cc")
if not (R / "find.h").exists():
    fails.append("find.h helper missing")
if not (R / "icons/mp-icon-rail.svg").exists():
    fails.append("mp-icon-rail.svg missing from icon pack")


# --- PAW-03 download core wiring (live UI + backend, not file-exists) ---
for req in ['data-send="dl-grab-page"', 'id="dlWifiOnly"', 'id="dlParallel"',
            'data-fresh=', 'data-cap=', 'dlRefreshLink', 'dlCap',
            'Grab files from page', 'streams']:
    if req not in ui:
        fails.append(f"PAW-03 download UI missing '{req}'")
for req in ['ValidateAppend', 'If-Range', 'ReconcileDone',
            'AtomicWriteFile', 'SplitSlowest', 'TokenBucket',
            'IsStalled', 'StreamAssemble', 'MagicByteCheck',
            'dl-refresh-link', 'dl-grab-page', 'OnDownloadUpdated',
            'suggested_name', 'ContainerContext(d.container)',
            'AdaptiveStreamCount']:
    if req not in main_cc:
        fails.append(f"PAW-03 backend wiring missing '{req}'")
if 'window_bytes' in main_cc or 'CefPostDelayedTask(TID_UI, new ResumeTask(id), 900)' in main_cc:
    fails.append("old cancel-every-900ms throttle still present")
core = R / "../core/downloader/mewpaw_dl_core.h"
if not core.exists():
    fails.append("shared mewpaw_dl_core.h missing")
else:
    core_text = core.read_text(encoding="utf-8", errors="ignore")
    for req in ['ValidateAppend', 'SplitSlowest', 'TokenBucket',
                'StreamAssemble', 'MagicByteCheck',
                'ExtractDownloadCandidates', 'QueueMayStart']:
        if req not in core_text:
            fails.append(f"shared core missing '{req}'")
cmake = (R / "CMakeLists.txt").read_text(encoding="utf-8", errors="ignore")
if 'mewpaw_dl_core' not in cmake or 'dl_core_test' not in cmake:
    fails.append("CMake does not build/link mewpaw_dl_core + dl_core_test")

# --- PAW-04 download drawer UX (Figma Frame 2) ---
seg_start = ui.find("function renderDownloads")
seg_end = ui.find("// Aggregate bandwidth", seg_start)
dl_seg = ui[seg_start:seg_end] if seg_start >= 0 and seg_end > seg_start else ""
if not dl_seg:
    fails.append("PAW-04 renderDownloads segment not found")
if "onclick" in dl_seg:
    fails.append("PAW-04 download rows still use inline onclick interpolation")
# Mirror management must live inside the Details / Mirrors disclosure, not clutter the row
details_at = dl_seg.find("Details / Mirrors")
mirror_at = dl_seg.find('id="mirror-')
if details_at < 0 or mirror_at < 0 or mirror_at < details_at:
    fails.append("PAW-04 mirror input is not inside Details / Mirrors disclosure")
for req in ["dlCountAll", "dlCountActive", "dlCountPaused", "dlCountDone",
            "Pause all", "Clear completed", "quarantineBox",
            "PawShield quarantine:", "exact resume offset",
            "Resumes from", "zero restart", "Range 206 Verified",
            "ETag Locked", "Copy SHA-256", "Copy URL", "Open folder",
            "dlStatusLabel", "dlSpeedSmooth", "font-variant-numeric:tabular-nums",
            'role="progressbar"', "data-dl-details"]:
    if req not in ui:
        fails.append(f"PAW-04 drawer missing '{req}'")
# Live re-render must preserve typed input, open disclosure and focus (no jank/clobber)
for req in ["_saved", "_open", "_focusId", "setSelectionRange"]:
    if req not in dl_seg:
        fails.append(f"PAW-04 live update does not preserve '{req}'")
# ETA in Figma form, e.g. ETA 4m 56s
if "'ETA '" not in ui or "padStart(2,'0')" not in ui:
    fails.append("PAW-04 ETA is not in 'ETA 4m 56s' form")
# Untrusted name/url/findings must stay escaped in the row template
for req in ["esc(d.name)", "esc(d.url", "esc(d.findings)", "esc(d.error)"]:
    if req not in dl_seg:
        fails.append(f"PAW-04 row does not escape {req}")


# --- PAW-07 speed/RAM ---
for req in ["perfPill","Sleep Idle Tabs","Trim RAM","Lite Mode","perf-sleep","perf-trim","Sleeping"]:
    if req not in ui: fails.append(f"PAW-07 UI missing '{req}'")
for req in ["PerfSwitches","LiteBlock","SleepTabNow","RestoreTab","CloseBrowser(true)","BackForwardCache" ]:
    if req not in main_cc and req!="BackForwardCache": fails.append(f"PAW-07 wiring missing '{req}'")
perf=(R/"perf.h").read_text(encoding="utf-8",errors="ignore") if (R/"perf.h").exists() else ""
for req in ["enable-quic","BackForwardCache","SleepEligible","ProcessCount","BenchBytes"]:
    if req not in perf: fails.append(f"PAW-07 perf core missing '{req}'")
if "single-process" in main_cc: fails.append("PAW-07 single-process forbidden")
# PAW-05 privacy & security hardening wiring
privacy_h = (R / "privacy.h").read_text(encoding="utf-8")
sec_core = (R.parent / "core/security/security_core.h").read_text(encoding="utf-8") \
    if (R.parent / "core/security/security_core.h").exists() else ""
for req in ["permPrompt", "perm-decide|deny", "perm-decide|once",
            "perm-decide|allow", "Allow Once", "httpsPrompt",
            "https-fallback|allow", "https-fallback|dismiss",
            "protoPrompt", "proto-decide|deny", "proto-decide|allow",
            "jitlessBtn",
            "data-doh-pick=\"cloudflare\"", "data-doh-pick=\"quad9\"",
            "data-doh-pick=\"nextdns\"", "data-doh-pick=\"system\"",
            "dohCustom", "dohStrictToggle", "permSavedList", "Ask first",
            "Content-Security-Policy", "default-src 'none'"]:
    if req not in ui:
        fails.append(f"PAW-05 ui missing '{req}'")
if "Content-Security-Policy" not in start:
    fails.append("PAW-05 start.html missing strict CSP")
for req in ["TabNetStore", "g_tab_net", "QueuePermissionPrompt",
            "CEF_PERMISSION_TYPE_CAMERA_STREAM",
            "CEF_MEDIA_PERMISSION_DEVICE_VIDEO_CAPTURE",
            "HttpsFailureEligible", "ResolveDoh",
            "IsForbiddenSwitch",
            "HardenedSwitches", "PrivateNetworkBlocked",
            "perm-decide", "https-fallback", "dns-custom", "dns-doh-mode",
            "OnDismissPermissionPrompt", "PermissionPromptQueue",
            "EraseTabSecurity", "ClassifyNavigationScheme",
            "WantJitless", "proto-decide", "jitless-toggle"]:
    if req not in main_cc:
        fails.append(f"PAW-05 main.cc missing '{req}'")
for bad in ["g_net_log", "g_main_headers", "g_shield.blocked_count",
            "172.2"]:
    if bad in main_cc or bad in privacy_h:
        fails.append(f"PAW-05 leftover global/bug '{bad}'")
for req in ["RegistrableDomain", "TrimReferrerPsl", "IsLocalHostExact",
            "PermissionStore", "HttpsFallbackStore", "TabNetStore",
            "remote-debugging-port", "site-per-process",
            "force-webrtc-ip-handling-policy"]:
    if req not in sec_core:
        fails.append(f"PAW-05 security_core missing '{req}'")
if "security_core_test" not in cmake:
    fails.append("PAW-05 security_core_test not wired in CMake/ctest")
# Permission prompt must not use inline onclick
import re as _re
perm_seg = ui[ui.find('id="permPrompt"'):ui.find('id="httpsPrompt"')]
if "onclick" in perm_seg:
    fails.append("PAW-05 permission prompt uses inline onclick")

# PAW-08 pro security wiring
for req in ["newsandbox","Ctrl+Shift+S","pro-burn","copyCleanUrl","popLink","rejectToggle","data-perm-min","data-proxy-save","data-lock-set","pro-breach","Burn Site"]:
    if req not in ui: fails.append(f"PAW-08 ui missing '{req}'")
for req in ["AddSandboxTab","pro_security.h","CheckLookalike","CleanUrl","InspectLink","CertPins","BreachFetch","ValidProxy","g_reject_all","g_perm_expiry","Open in Sandbox tab"]:
    if req not in main_cc: fails.append(f"PAW-08 main.cc missing '{req}'")
if "pro_security" not in cmake: fails.append("PAW-08 pro_security_test not in CMake")

# PAW-09 accessibility + Smart Listen wiring
for req in ["listenPanel","Smart Listen","Alt+R","data-a11y-toggle","data-a11y-preset",
            "data-listen-excl","listenText","speechSynthesis","captionBar",
            "Accessibility &amp; Smart Listen","copyPreset","copyListen"]:
    if req not in ui: fails.append(f"PAW-09 ui missing '{req}'")
for req in ["accessibility.h","A11yAction","listen-open","a11y-toggle",
            "FilterSections","DetectLang","MissingPackGuidance","g_listen_excl"]:
    if req not in main_cc: fails.append(f"PAW-09 main.cc missing '{req}'")
if "accessibility_test" not in cmake: fails.append("PAW-09 accessibility_test not in CMake")
listen_seg = ui[ui.find('id="listenPanel"'):ui.find('id="settingsSurface"')]
if "onclick" in listen_seg: fails.append("PAW-09 listen panel uses inline onclick")

# PAW-11 student suite + daily-driver wiring
for req in ["studyPanel","Student Suite","Ctrl+K","Ctrl+Shift+A","Ctrl+Shift+X",
            "data-cite-style","citeGrab","copyCitation","copyBib","study-lock|25",
            "Offline Page Vault","PawDrop","Capture &amp; Privacy Redact",
            "10-Second Migration","aiBridgeToggle","boostRange","renderStudy"]:
    if req not in ui: fails.append(f"PAW-11 ui missing '{req}'")
for req in ["student.h","StudyAction","study-cite","study-lock","study-vault-save",
            "FormatCitation","Bibliography","ResearchPack","DraftPack",
            "g_study_lock.Blocks","PawDropPin"]:
    if req not in main_cc: fails.append(f"PAW-11 main.cc missing '{req}'")
if "student_test" not in cmake: fails.append("PAW-11 student_test not in CMake")
study_seg = ui[ui.find('id="studyPanel"'):ui.find('id="settingsSurface"')]
if "onclick" in study_seg: fails.append("PAW-11 study panel uses inline onclick")

if fails:
    print("FAIL:", fails)
    sys.exit(1)

# PAW-10 document + print studio wiring
for req in ["docPanel","Document &amp; Print Studio","Ctrl+P","docFile","printPages","pageThumbs","Ink-Saver","Save searchable PDF","data-print-remove"]:
    if req not in ui: fails.append(f"PAW-10 ui missing '{req}'")
for req in ["document.h","DocAction","doc-open","print-open","PrintToPDF","ParsePages","g_print"]:
    if req not in main_cc: fails.append(f"PAW-10 main.cc missing '{req}'")
if "document_test" not in cmake: fails.append("PAW-10 document_test not in CMake")
doc_seg = ui[ui.find('id="docPanel"'):ui.find('id="settingsSurface"')]
if "onclick" in doc_seg: fails.append("PAW-10 doc panel uses inline onclick")

# PAW-12 developer suite + doctor + zero-trace uninstaller wiring
for req in ["devPanel","Developer Suite","mewpaw://doctor","Ctrl+Shift+I","devOut","devInput",
            "Multi-Viewport","Request Inspector","Copy as curl","Localhost Port Radar",
            "Security Header","Hard Nuke","Zero-Trace","data-dev-port","data-dev-role","data-dev-net","copyDev"]:
    if req not in ui: fails.append(f"PAW-12 ui missing '{req}'")
for req in ["developer.h","DevAction","dev-open","doctor-open","mewpaw://doctor","CopyCurl",
            "AuditHeaders","HardNukePlan","DoctorReport","UninstallPlan","Redact"]:
    if req not in main_cc: fails.append(f"PAW-12 main.cc missing '{req}'")
if "developer_test" not in cmake: fails.append("PAW-12 developer_test not in CMake")
dev_seg = ui[ui.find('id="devPanel"'):ui.find('id="settingsSurface"')]
if "onclick" in dev_seg: fails.append("PAW-12 dev panel uses inline onclick")
if fails:
    print("FAIL:", fails)
    sys.exit(1)

# Audit-fix: interstitial luxury/logo, zero onclick, palette, i18n, themes live, icons wired
inter=(R/"interstitial.html").read_text(encoding="utf-8")
for bad in ["logo.webp","#8B5CF6","gradient","midnight","cloud","violet"]:
    if bad in inter: fails.append(f"interstitial contains '{bad}'")
if "Vault-Paw" not in inter or "themes/themes.css" not in inter: fails.append("interstitial emblem/themes missing")
if "onclick=" in ui_html: fails.append("ui.html inline onclick remains")
if "IsExactFingerprintTestUrl" not in main_cc:
    fails.append("fingerprint-test.html is not matched by exact bundled path")
if "/fingerprint-test.html\") != std::string::npos" in main_cc:
    fails.append("fingerprint-test.html still uses a suffix match")
for req in ['id="palettePanel"','palette-open','Ctrl+Shift+K','localePick','applyLocale','data-i18n','themes/themes.css']:
    if req not in ui: fails.append(f"audit-fix ui missing '{req}'")
if "themes/themes.css" not in start: fails.append("start.html themes.css not live")
for icon in ["mp-icon-folder","mp-icon-home","mp-icon-retry","mp-icon-webrtc","mp-icon-eye"]:
    if ui.count("#"+icon)<1: fails.append(f"icon {icon} unwired")
import json as _json
for code in ["en","ur","bn"]:
    if not (R/f"locales/{code}.json").exists(): fails.append(f"locale {code} missing")
if fails:
    print("FAIL:", fails); sys.exit(1)
# Slide-over panel nesting: every CSS-whitelisted panel must be a direct
# #slideover child. A missing closing tag once nested document/developer/
# settings/downloads/library panels inside #studyPanel, so the mode
# whitelists (#slideover > :not(...)) hid them all. Parse the real DOM tree
# instead of checking substrings.
from html.parser import HTMLParser as _HTMLParser

_VOID = {"area", "base", "br", "col", "embed", "hr", "img", "input",
         "link", "meta", "param", "source", "track", "wbr"}


class _Node:
    def __init__(self, tag, attrs, parent):
        self.tag = tag
        self.attrs = dict(attrs)
        self.parent = parent
        self.children = []


class _Tree(_HTMLParser):
    def __init__(self):
        super().__init__(convert_charrefs=True)
        self.root = _Node("#root", [], None)
        self.stack = [self.root]
        self.errors = []

    def handle_starttag(self, tag, attrs):
        node = _Node(tag, attrs, self.stack[-1])
        self.stack[-1].children.append(node)
        if tag not in _VOID:
            self.stack.append(node)

    def handle_startendtag(self, tag, attrs):
        self.stack[-1].children.append(_Node(tag, attrs, self.stack[-1]))

    def handle_endtag(self, tag):
        if tag in _VOID:
            return
        if len(self.stack) > 1 and self.stack[-1].tag == tag:
            self.stack.pop()
            return
        self.errors.append(f"mismatched </{tag}> at line {self.getpos()[0]}")
        tags = [n.tag for n in self.stack]
        if tag in tags:
            while self.stack[-1].tag != tag:
                self.stack.pop()
            self.stack.pop()


_tree = _Tree()
_tree.feed(ui_html)
_tree.close()
for _err in _tree.errors:
    fails.append(f"ui.html tag balance: {_err}")
for _node in _tree.stack[1:]:
    fails.append(f"ui.html unclosed <{_node.tag}> id={_node.attrs.get('id')}")


def _walk(node):
    yield node
    for child in node.children:
        yield from _walk(child)


_by_id = {n.attrs["id"]: n for n in _walk(_tree.root) if n.attrs.get("id")}
_slideover = _by_id.get("slideover")
if _slideover is None:
    fails.append("ui.html #slideover missing")
else:
    # IDs named by the CSS mode whitelists must be direct children, so the
    # test stays in sync with the stylesheet contract.
    _whitelisted = set()
    for _rule in re.finditer(r"body\[data-mode=[\w-]+\]\s+#slideover>[^{]*\{", ui_html):
        _whitelisted.update(re.findall(r":not\(#([\w-]+)\)", _rule.group(0)))
    for _panel_id in sorted(_whitelisted):
        _panel = _by_id.get(_panel_id)
        if _panel is None:
            fails.append(f"slide-over panel #{_panel_id} in CSS whitelist but missing")
        elif _panel.parent is not _slideover:
            fails.append(
                f"slide-over panel #{_panel_id} parent is "
                f"#{_panel.parent.attrs.get('id')}, not #slideover")
    _study = _by_id.get("studyPanel")
    if _study is not None:
        _inside = {n.attrs.get("id") for n in _walk(_study)}
        for _panel_id in ("docPanel", "devPanel", "settingsSurface",
                          "downloadsBox", "libraryBox"):
            if _panel_id in _inside:
                fails.append(f"#{_panel_id} nested inside #studyPanel")
if fails:
    print("FAIL:", fails); sys.exit(1)

# Shell overlay regression: focusing a popover button must not scroll the
# 92px top shell (tabs/address bar scrolled out, popover slice visible),
# and a shell-height change must invalidate layout before relayout.
if "f.focus({preventScroll:true})" not in ui_js:
    fails.append("openOverlay focus can scroll the top shell")
if "window.scrollTo(0,0)" not in ui_js:
    fails.append("overlay open/close does not reset shell scroll")
if "InvalidateLayout(); g_window->Layout()" not in main_cc:
    fails.append("shell-height does not invalidate layout")
if fails:
    print("FAIL:", fails); sys.exit(1)

print(f"ui_luxury {len(icons)} icons ({len(mp_refs)} wired), 4 themes, CSS/rail/statusBar/masking/theme-sync + PAW-02 panels/menu/shortcuts + PAW-03 download core + PAW-04 download drawer + PAW-05 privacy/security + PAW-07 speed/RAM + PAW-08 pro security + PAW-09 accessibility/Smart Listen + PAW-10 document/print + PAW-11 student/daily-driver + PAW-12 developer/doctor OK")
sys.exit(0)
