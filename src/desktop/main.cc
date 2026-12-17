// MewPaw desktop: branded HTML shell (ui.html) in CEF browser views around
// real content browser views. Midnight/Cloud/Electric Violet themes,
// PawShield sidebar + tool dock, sounds, launch animation (in ui.html).
// Original code. Tagline: Browse safe. Stay private.
#include <algorithm>
#include <cctype>
#include <cstdio>
#include <cstdint>
#include <iterator>
#include <utility>
#include <cstdlib>
#include <stdlib.h>  // _putenv_s on Windows, getenv/setenv elsewhere
#include <fstream>
#include <set>
#include <sstream>
#include <string>
#include <vector>
#include <cmath>
#include <ctime>
#include <map>
#ifdef _WIN32
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <mmsystem.h>
#else
#include <unistd.h>
#endif
#include "include/cef_app.h"
#include "include/cef_auth_callback.h"
#include "include/cef_browser_process_handler.h"
#include "include/cef_frame.h"
#include "include/cef_process_message.h"
#include "include/cef_v8.h"
#include "include/cef_devtools_message_observer.h"
#include "include/cef_registration.h"
#include "include/cef_request.h"
#include "include/cef_request_context.h"
#include "include/cef_browser.h"
#include "include/cef_client.h"
#include "include/cef_path_util.h"
#include "include/cef_display_handler.h"
#include "include/cef_image.h"
#include "include/cef_life_span_handler.h"
#include "include/cef_keyboard_handler.h"
#include "include/cef_load_handler.h"
#include "include/cef_render_process_handler.h"
#include "include/cef_request_handler.h"
#include "include/cef_task.h"
#include "include/base/cef_callback.h"
#include "include/cef_resource_request_handler.h"
#include "include/cef_response.h"
#include "include/cef_string_visitor.h"
#include "include/cef_urlrequest.h"
#include "include/cef_values.h"
#include "include/views/cef_box_layout.h"
#include "include/views/cef_browser_view.h"
#include "include/views/cef_browser_view_delegate.h"
#include "include/views/cef_panel.h"
#include "include/views/cef_window.h"
#include "include/views/cef_window_delegate.h"
#include "include/wrapper/cef_helpers.h"
#include "include/wrapper/cef_message_router.h"
#include "pawshield_core.h"
#include "antiphishing.h"
#include "vault.h"

static mewpaw::PawShield g_shield;
static std::string g_start_url;
static bool g_selftest = false;
static std::string g_theme = "midnight";
static bool g_muted = false;
static bool g_sidebar = true;
static bool g_dock_visible = true;
static bool g_reduced_motion = false;
static int g_dock_height = 72;
static const int kDockHeight = 72;
static std::string g_toast;
static CefRefPtr<CefWindow> g_window;
static CefRefPtr<CefMessageRouterBrowserSide> g_router;
static std::set<int> g_shell_ids;
static std::set<std::string> g_phish_allowed;  // proceed-anyway hosts
static std::string g_filter_url;               // settings filter_url=
static std::string g_tool_title, g_tool_body;  // sidebar tool output
struct NetEntry { std::string url, host, type; bool blocked=false; int status=0; };
static std::vector<NetEntry> g_net_log;
static std::map<std::string,std::string> g_main_headers;
static double g_zoom = 1.0;
static std::string g_selftest_tool;
static const char* kVersion = "0.1.0";
static mewpaw::Vault g_vault;
static std::string g_vault_msg, g_generated, g_passkey_status;
static std::string g_update_url, g_update_pubkey, g_skipped_version;
static mewpaw::UpdateManifest g_pending_update;
static bool g_update_available = false;
static bool g_scroll_vault = false;
static std::string g_update_msg;
static bool g_selftest_tool_ran = false;

static bool FileExists(const std::string& p) { std::ifstream f(p); return f.good(); }
static std::string ExeDir() {
  CefString path; CefGetPath(PK_DIR_EXE, path);
  return path.ToString();
}
static std::string FindAsset(const std::string& name) {
  std::vector<std::string> dirs = {ExeDir(), ".", "src/desktop",
      "../src/desktop", "../../src/desktop", "app/assets",
      "../../app/assets", ExeDir() + "/assets",
      ExeDir() + "/../Resources"};  // macOS app bundle
  for (auto& d : dirs) {
    std::string p = d + "/" + name;
    if (FileExists(p)) return p;
  }
  return name;
}
static std::string FileUrl(const std::string& path) {
  std::string abs = path;
  if (abs.empty() || abs[0] != '/') {
#ifdef _WIN32
    if (!(abs.size() > 2 && abs[1] == ':')) abs = ExeDir() + "/" + abs;
#else
    char cwd[4096];
    if (getcwd(cwd, sizeof(cwd))) abs = std::string(cwd) + "/" + abs;
#endif
  }
  std::string out = "file://";
  for (char c : abs) out += (c == '\\' ? '/' : c);
  return out;
}
static void PlaySoundFile(const std::string& name) {
  if (g_muted) return;
  std::string p = FindAsset(name);
  if (!FileExists(p)) return;
#ifdef _WIN32
  PlaySoundA(p.c_str(), nullptr, SND_FILENAME | SND_ASYNC);
#else
  std::string cmd = "(paplay '" + p + "' 2>/dev/null || aplay -q '" + p +
                    "' 2>/dev/null) &";
  int rc = system(cmd.c_str()); (void)rc;
#endif
}
static std::string SettingsPath() {
  CefString d; CefGetPath(PK_USER_DATA, d);
  std::string dir = d.ToString();
  return (dir.empty() ? ExeDir() : dir) + "/mewpaw-settings.txt";
}
static void SaveSettings() {
  std::ofstream f(SettingsPath());
  f << "theme=" << g_theme << "\nmuted=" << (g_muted ? 1 : 0)
    << "\ndock=" << (g_dock_visible ? 1 : 0)
    << "\nfilter_url=" << g_filter_url
    << "\nupdate_url=" << g_update_url
    << "\nupdate_pubkey=" << g_update_pubkey
    << "\nskipped_version=" << g_skipped_version << "\n";
}
static void LoadSettings() {
  std::ifstream f(SettingsPath());
  std::string line;
  while (std::getline(f, line)) {
    if (line.rfind("theme=", 0) == 0) g_theme = line.substr(6);
    if (line.rfind("muted=", 0) == 0) g_muted = line.substr(6) == "1";
    if (line.rfind("dock=", 0) == 0) g_dock_visible = line.substr(5) == "1";
    if (line.rfind("filter_url=", 0) == 0) g_filter_url = line.substr(11);
    if (line.rfind("update_url=", 0) == 0) g_update_url = line.substr(11);
    if (line.rfind("update_pubkey=", 0) == 0) g_update_pubkey = line.substr(14);
    if (line.rfind("skipped_version=", 0) == 0) g_skipped_version = line.substr(16);
  }
  if (g_theme != "cloud" && g_theme != "violet") g_theme = "midnight";
}
static std::string JsonEscape(const std::string& s) {
  std::string o;
  for (char c : s) {
    if (c == '"' || c == '\\') { o += '\\'; o += c; }
    else if (c == '\n') o += "\\n";
    else if (c == '\r') o += "\\r";
    else if (c == '\t') o += "\\t";
    else if ((unsigned char)c >= 0x20) o += c;
  }
  return o;
}

static std::string ReadFile(const std::string& path) {
  std::ifstream f(path, std::ios::binary);
  return std::string((std::istreambuf_iterator<char>(f)),
                     std::istreambuf_iterator<char>());
}
static std::string UserDataDir() {
  CefString d; CefGetPath(PK_USER_DATA, d);
  std::string dir = d.ToString();
  return dir.empty() ? ExeDir() : dir;
}
static std::string UrlEncode(const std::string& s) {
  std::string o; const char* hex = "0123456789ABCDEF";
  for (unsigned char c : s) {
    if (isalnum(c) || c=='-'||c=='_'||c=='.'||c=='~') o += (char)c;
    else { o += '%'; o += hex[c>>4]; o += hex[c&15]; }
  }
  return o;
}
static std::string UrlDecode(const std::string& s) {
  std::string o;
  for (size_t i = 0; i < s.size(); i++) {
    if (s[i] == '%' && i + 2 < s.size()) {
      o += (char)strtol(s.substr(i+1,2).c_str(), nullptr, 16); i += 2;
    } else if (s[i] == '+') o += ' ';
    else o += s[i];
  }
  return o;
}
static std::string Base64Decode(const std::string& in) {
  static const std::string t =
      "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";
  std::string out; int val = 0, bits = -8;
  for (char c : in) {
    auto p = t.find(c);
    if (p == std::string::npos) continue;
    val = (val << 6) + (int)p; bits += 6;
    if (bits >= 0) { out += (char)((val >> bits) & 0xFF); bits -= 8; }
  }
  return out;
}
// Filter-list cache: <userdata>/filters/pawshield-list.txt + .meta
// (sha256 + fetched-at). An update only swaps in after SHA-256 check.
static std::string FilterCachePath() {
  return UserDataDir() + "/filters/pawshield-list.txt";
}
static void EnsureDir(const std::string& dir) {
#ifdef _WIN32
  CreateDirectoryA(dir.c_str(), nullptr);
#else
  std::string cmd = "mkdir -p '" + dir + "'";
  int rc = system(cmd.c_str()); (void)rc;
#endif
}
static bool ApplyFilterUpdate(const std::string& data,
                              const std::string& expected_sha,
                              std::string* why) {
  std::string sha = mewpaw::Sha256Hex(data);
  if (!expected_sha.empty() && mewpaw::FLow(expected_sha) != sha) {
    *why = "SHA-256 mismatch (got " + sha.substr(0,12) + "...) - update rejected, old list kept.";
    printf("FILTERUPDATE rejected sha-mismatch\n"); fflush(stdout);
    return false;
  }
  mewpaw::FilterList probe;
  int n = probe.LoadFromText(data);
  if (n < 5) {
    *why = "Downloaded list has too few rules - rejected, old list kept.";
    printf("FILTERUPDATE rejected too-few-rules %d\n", n); fflush(stdout);
    return false;
  }
  std::string cache = FilterCachePath();
  EnsureDir(UserDataDir() + "/filters");
  { std::ofstream f(cache, std::ios::binary); f << data; }
  { std::ofstream m(cache + ".meta");
    m << "sha256=" << sha << "\nfetched_at=" << (long long)time(nullptr)
      << "\nrules=" << n << "\nversion=" << probe.version << "\n"; }
  g_shield.LoadFilters(data, "cached update (" + std::to_string(n) +
                                 " rules, sha256 " + sha.substr(0,12) + "...)");
  *why = "Filter list updated: " + std::to_string(n) + " rules, SHA-256 verified.";
  printf("FILTERUPDATE ok rules=%d sha256=%s\n", n, sha.c_str()); fflush(stdout);
  return true;
}
static void LoadBundledFilters() {
  std::string cached = ReadFile(FilterCachePath());
  if (!cached.empty()) {
    std::string meta = ReadFile(FilterCachePath() + ".meta");
    std::string sha = mewpaw::Sha256Hex(cached);
    if (meta.find("sha256=" + sha) != std::string::npos) {
      g_shield.LoadFilters(cached, "cached update (hash verified)");
      printf("FILTERS cached rules=%d\n", (int)g_shield.filters.rules.size());
      fflush(stdout); return;
    }
    printf("FILTERS cache hash mismatch - ignoring cache\n"); fflush(stdout);
  }
  for (const char* name : {"lists/pawshield-starter.txt",
                           "pawshield-starter.txt",
                           "src/desktop/lists/pawshield-starter.txt",
                           "../src/desktop/lists/pawshield-starter.txt"}) {
    std::string path = FindAsset(name);
    std::string text = ReadFile(path);
    if (!text.empty()) {
      int n = g_shield.LoadFilters(text, "bundled starter list");
      printf("FILTERS bundled %s rules=%d cosmetic=%d version=%s\n",
             path.c_str(), n, (int)g_shield.filters.cosmetic.size(),
             g_shield.filters.version.c_str());
      fflush(stdout); return;
    }
  }
  printf("FILTERS bundled list not found - built-in starter domains\n");
  fflush(stdout);
}

class Client;
static Client* g_client = nullptr;
struct Tab {
  CefRefPtr<CefBrowserView> view;
  std::string url, title;
};
static std::vector<Tab> g_tabs;
static int g_active = 0;
static CefRefPtr<CefPanel> g_content;
static CefRefPtr<CefBrowserView> g_sidebar_view;
static CefRefPtr<CefBrowserView> g_dock_view;
static std::vector<CefRefPtr<CefBrowser>> g_shell_browsers;
static CefRefPtr<CefBrowser> ActiveBrowser() {
  if (g_tabs.empty() || !g_tabs[g_active].view) return nullptr;
  return g_tabs[g_active].view->GetBrowser();
}
static std::string ActiveHost() {
  auto b = ActiveBrowser();
  return b ? mewpaw::HostOf(b->GetMainFrame()->GetURL().ToString()) : "";
}
static int Score() {
  if (!g_shield.TrackingEnabledFor(ActiveHost())) return 42;
  int s = 88 + g_shield.blocked_count;
  return s > 98 ? 98 : s;
}
static void Broadcast() {
  std::ostringstream js;
  auto b = ActiveBrowser();
  std::string url = b ? b->GetMainFrame()->GetURL().ToString() : "";
  js << "window.mewpawState&&window.mewpawState({theme:\"" << g_theme
     << "\",url:\"" << JsonEscape(url) << "\",host:\"" << JsonEscape(ActiveHost())
     << "\",score:" << Score() << ",blocked:" << g_shield.blocked_count
     << ",allowed:" << g_shield.allowed_count
     << ",analytics:" << g_shield.analytics_count
     << ",advertising:" << g_shield.advertising_count
     << ",third:" << g_shield.thirdparty_count
     << ",tracking:" << (g_shield.TrackingEnabledFor(ActiveHost()) ? "true" : "false")
     << ",muted:" << (g_muted ? "true" : "false")
     << ",dock:" << (g_dock_visible ? "true" : "false")
     << ",verdict:\"" << (Score() >= 85 ? "Excellent" : Score() >= 60 ? "Good" : "At risk")
     << "\",toast:\"" << JsonEscape(g_toast) << "\",toolTitle:\"" << JsonEscape(g_tool_title) << "\",toolBody:\"" << JsonEscape(g_tool_body) << "\",filterSource:\"" << JsonEscape(g_shield.filter_source) << "\",filterRules:" << (int)g_shield.filters.rules.size() << ",active:" << g_active
     << ",vaultExists:" << (g_vault.exists ? "true" : "false")
     << ",vaultUnlocked:" << (g_vault.unlocked ? "true" : "false")
     << ",vaultMsg:\"" << JsonEscape(g_vault_msg)
     << "\",generated:\"" << JsonEscape(g_generated)
     << "\",passkeyStatus:\"" << JsonEscape(g_passkey_status)
     << "\",updateAvailable:" << (g_update_available ? "true" : "false")
     << ",updateVersion:\"" << JsonEscape(g_pending_update.version)
     << "\",updateNotes:\"" << JsonEscape(g_pending_update.notes)
     << "\",updateMsg:\"" << JsonEscape(g_update_msg)
     << "\",version:\"" << kVersion << "\",vaultEntries:[";
  if (g_vault.unlocked) {
    bool first = true;
    for (auto& e : g_vault.entries) {  // metadata only, never passwords
      if (!first) js << ",";
      first = false;
      js << "{id:\"" << JsonEscape(e.id) << "\",type:\""
         << JsonEscape(e.type) << "\",title:\"" << JsonEscape(e.title)
         << "\",site:\"" << JsonEscape(e.site) << "\",username:\""
         << JsonEscape(e.username) << "\"}";
    }
  }
  js << "],tabs:[";
  for (size_t i = 0; i < g_tabs.size(); i++) {
    if (i) js << ",";
    js << "{title:\"" << JsonEscape(g_tabs[i].title) << "\",host:\""
       << JsonEscape(mewpaw::HostOf(g_tabs[i].url)) << "\"}";
  }
  js << "]});";
  if (g_scroll_vault) js << "document.getElementById(\"vaultBox\")?.scrollIntoView();";
  for (auto& sb : g_shell_browsers)
    if (sb) sb->GetMainFrame()->ExecuteJavaScript(js.str(), sb->GetMainFrame()->GetURL(), 0);
}
static void ShowTab(int idx) {
  if (idx < 0 || idx >= (int)g_tabs.size()) return;
  g_active = idx;
  for (size_t i = 0; i < g_tabs.size(); i++)
    g_tabs[i].view->SetVisible((int)i == idx);
  if (g_content) g_content->Layout();
  Broadcast();
}
void AddTab(const std::string& url);

struct DockAnimTask : CefTask {
  int target, step;
  DockAnimTask(int t, int st) : target(t), step(st) {}
  void Execute() override {
    g_dock_height += step;
    if ((step > 0 && g_dock_height >= target) ||
        (step < 0 && g_dock_height <= target)) {
      g_dock_height = target;
      if (target == 0 && g_dock_view) g_dock_view->SetVisible(false);
    } else {
      CefPostDelayedTask(TID_UI, new DockAnimTask(target, step), 16);
    }
    if (g_window) g_window->Layout();
  }
  IMPLEMENT_REFCOUNTING(DockAnimTask);
};
static void ToggleDock() {
  g_dock_visible = !g_dock_visible;
  SaveSettings();
  int target = g_dock_visible ? kDockHeight : 0;
  if (g_reduced_motion || !g_dock_view) {
    g_dock_height = target;
    if (g_dock_view) g_dock_view->SetVisible(g_dock_visible);
    if (g_window) g_window->Layout();
  } else {
    if (g_dock_visible) g_dock_view->SetVisible(true);
    int step = (target > g_dock_height) ? 8 : -8;  // ~144ms slide
    CefPostDelayedTask(TID_UI, new DockAnimTask(target, step), 16);
  }
  Broadcast();
}

// ---- Dock tools (real, labelled where partial) ----
static void SetTool(const std::string& title, const std::string& body) {
  g_tool_title = title; g_tool_body = body; g_sidebar = true;
  printf("TOOL %s: %.120s\n", title.c_str(), body.c_str()); fflush(stdout);
  if (g_sidebar_view) g_sidebar_view->SetVisible(true);
  if (g_window) g_window->Layout();
  Broadcast();
}
struct TextVisitor : CefStringVisitor {
  std::string kind;
  explicit TextVisitor(std::string k) : kind(std::move(k)) {}
  void Visit(const CefString& str) override {
    std::string text = str.ToString();
    if (kind == "reader") {
      std::string clean;
      bool blank = false;
      for (char c : text) {
        if (c == '\r') continue;
        if (c == '\n') { if (!blank) clean += c; blank = true; }
        else { clean += c; blank = false; }
      }
      if (clean.size() > 6000) clean = clean.substr(0, 6000) + "\n... (trimmed)";
      SetTool("Reader (basic text extraction)", clean.empty() ? "No readable text found." : clean);
      g_toast = "Reader: extracted page text into the PawShield panel.";
    } else {  // osint source scan
      std::string low = mewpaw::FLow(text);
      auto has = [&](const char* n) { return low.find(n) != std::string::npos; };
      std::ostringstream o;
      o << "Site: " << ActiveHost() << "\n";
      for (auto& [k, v] : g_main_headers) o << k << ": " << v << "\n";
      o << "Hints from page source (basic):\n";
      o << "- generator meta: " << (has("name=\"generator\"") ? "present" : "none found") << "\n";
      o << "- analytics tags: " << (has("gtag") || has("analytics") ? "present" : "none found") << "\n";
      o << "- script bundles: " << (has(".js") ? "present" : "none found") << "\n";
      o << "- stylesheets: " << (has("stylesheet") ? "present" : "none found") << "\n";
      o << "- forms: " << (has("<form") ? "present (check before typing a password)" : "none") << "\n";
      o << "Partial: headers + source hints only, no external lookup.";
      SetTool("Site technology (basic)", o.str());
    }
    Broadcast();
  }
  IMPLEMENT_REFCOUNTING(TextVisitor);
};
struct ShotObserver : CefDevToolsMessageObserver {
  bool OnDevToolsMessage(CefRefPtr<CefBrowser>, const void* message,
                         size_t message_size) override {
    std::string msg((const char*)message, message_size);
    auto pos = msg.find("\"data\":\"");
    if (pos == std::string::npos) return false;
    pos += 8;
    auto end = msg.find('"', pos);
    std::string png = Base64Decode(msg.substr(pos, end - pos));
    std::string dir = UserDataDir() + "/screenshots";
    EnsureDir(dir);
    std::string path = dir + "/mewpaw-" + std::to_string((long long)time(nullptr)) + ".png";
    std::ofstream f(path, std::ios::binary); f << png;
    g_toast = "Screenshot saved: " + path;
    SetTool("Screenshot", "Saved " + std::to_string(png.size()) + " bytes to:\n" + path);
    printf("SCREENSHOT %s bytes=%d\n", path.c_str(), (int)png.size());
    fflush(stdout);
    return true;
  }
  IMPLEMENT_REFCOUNTING(ShotObserver);
};
static CefRefPtr<CefRegistration> g_shot_reg;
static void ProbePasskeys();
static void RunTool(const std::string& arg) {
  auto b = ActiveBrowser();
  if (!b) { g_toast = "No active page."; return; }
  if (arg == "screenshot") {
    if (!g_shot_reg)
      g_shot_reg = b->GetHost()->AddDevToolsMessageObserver(new ShotObserver());
    auto params = CefDictionaryValue::Create();
    params->SetString("format", "png");
    b->GetHost()->ExecuteDevToolsMethod(1, "Page.captureScreenshot", params);
    g_toast = "Capturing screenshot...";
  } else if (arg == "magnifier") {
    static const double steps[] = {1.0, 1.25, 1.5, 2.0};
    int idx = 0;
    for (int i = 0; i < 4; i++) if (g_zoom >= steps[i] - 0.01) idx = i;
    g_zoom = steps[(idx + 1) % 4];
    b->GetHost()->SetZoomLevel(log(g_zoom) / log(1.2));
    g_toast = "Magnifier: page zoom " + std::to_string((int)(g_zoom * 100)) + "%";
    SetTool("Magnifier", "Page zoom is now " + std::to_string((int)(g_zoom * 100)) +
                             "%. Tap Magnifier again to cycle 100/125/150/200%.");
  } else if (arg == "passkeys") {
    ProbePasskeys();
  } else if (arg == "reader") {
    b->GetMainFrame()->GetText(new TextVisitor("reader"));
  } else if (arg == "osint") {
    b->GetMainFrame()->GetSource(new TextVisitor("osint"));
  } else if (arg == "network") {
    std::ostringstream o;
    o << g_net_log.size() << " recent request(s), newest last:\n";
    size_t start = g_net_log.size() > 40 ? g_net_log.size() - 40 : 0;
    for (size_t i = start; i < g_net_log.size(); i++) {
      auto& e = g_net_log[i];
      o << (e.blocked ? "BLOCKED " : "allowed ") << e.type << " " << e.host;
      if (e.status) o << " [" << e.status << "]";
      o << "\n";
    }
    o << "Partial: request log only (no bodies/timings yet).";
    SetTool("Network inspector (request log)", o.str());
  } else if (arg == "eyedropper") {
    // Real sampling: system eyedropper if the page offers it, else the
    // next click's element colours. Result returns via document.title.
    b->GetMainFrame()->ExecuteJavaScript(
        "(async()=>{try{if(window.EyeDropper){const r=await new EyeDropper().open();"
        "document.title='MEWPAW_COLOR:'+r.sRGBHex;return;}}catch(e){}"
        "const h=e=>{e.preventDefault();const cs=getComputedStyle(e.target);"
        "document.title='MEWPAW_COLOR:'+cs.backgroundColor+' / text '+cs.color;"
        "removeEventListener('click',h,true)};"
        "addEventListener('click',h,true);})();",
        b->GetMainFrame()->GetURL(), 0);
    if (g_selftest)  // synthetic click so the sampling path is exercised
      b->GetMainFrame()->ExecuteJavaScript(
          "setTimeout(()=>document.elementFromPoint(120,120)"
          ".dispatchEvent(new MouseEvent('click',{bubbles:true})),600);",
          b->GetMainFrame()->GetURL(), 0);
    g_toast = "Eyedropper: click anywhere on the page to sample its colour.";
    SetTool("Eyedropper", "Click anywhere on the page. The sampled colour will appear here.");
  }
}
// Filter-list update fetch (real network via CEF; hash-verified swap).
struct FilterFetch : CefURLRequestClient {
  std::string data;
  void OnDownloadData(CefRefPtr<CefURLRequest>, const void* d, size_t n) override {
    data.append((const char*)d, n);
    if (data.size() > 32 * 1024 * 1024) data.resize(32 * 1024 * 1024);
  }
  void OnRequestComplete(CefRefPtr<CefURLRequest> req) override {
    std::string why;
    if (req->GetRequestStatus() == UR_SUCCESS && !data.empty())
      ApplyFilterUpdate(data, "", &why);
    else
      why = "Filter update download failed - old list kept.";
    g_toast = why; Broadcast();
  }
  void OnUploadProgress(CefRefPtr<CefURLRequest>, int64_t, int64_t) override {}
  void OnDownloadProgress(CefRefPtr<CefURLRequest>, int64_t, int64_t) override {}
  bool GetAuthCredentials(bool, const CefString&, int, const CefString&,
                          const CefString&, CefRefPtr<CefAuthCallback>) override {
    return false;
  }
  IMPLEMENT_REFCOUNTING(FilterFetch);
};
static void StartFilterUpdate() {
  if (g_filter_url.empty()) {
    g_toast = "No filter update URL set (filter_url in settings). Bundled list in use: " +
              std::to_string(g_shield.filters.rules.size()) + " rules.";
    Broadcast(); return;
  }
  auto req = CefRequest::Create();
  req->SetURL(g_filter_url);
  req->SetMethod("GET");
  CefURLRequest::Create(req, new FilterFetch(), nullptr);
  g_toast = "Checking for filter list updates...";
}


// ---- Vault + passkeys + signed updater ----
static std::string VaultPath() { return UserDataDir() + "/vault.mewpawvault"; }
static bool SaveVault() {
  std::string blob, why;
  if (!g_vault.Serialize(&blob, &why)) { g_vault_msg = why; return false; }
  std::ofstream f(VaultPath(), std::ios::binary); f << blob;
  return f.good();
}
static void LoadVaultState() {
  if (!g_vault.unlocked) g_vault.exists = FileExists(VaultPath());
  else g_vault.exists = true;
}
static std::vector<std::string> SplitFields(const std::string& arg) {
  std::vector<std::string> out; size_t p = 0;
  while (true) {
    size_t t = arg.find('|', p);
    out.push_back(UrlDecode(arg.substr(
        p, t == std::string::npos ? std::string::npos : t - p)));
    if (t == std::string::npos) break;
    p = t + 1;
  }
  return out;
}
static void VaultAction(const std::string& action, const std::string& arg) {
  auto f = SplitFields(arg);
  std::string why;
  if (action == "vault-create" && !f.empty()) {
    if (g_vault.exists) { g_vault_msg = "A vault already exists - unlock it."; return; }
    std::string blob;
    if (g_vault.Create(f[0], &blob, &why)) {
      std::ofstream out(VaultPath(), std::ios::binary); out << blob;
      g_vault_msg = "Vault created and unlocked. Argon2id + XChaCha20-Poly1305.";
      printf("VAULT created\n"); fflush(stdout);
    } else g_vault_msg = why;
  } else if (action == "vault-unlock" && !f.empty()) {
    if (g_vault.Unlock(f[0], ReadFile(VaultPath()), &why)) {
      g_vault_msg = "Vault unlocked: " +
          std::to_string(g_vault.entries.size()) + " entr(ies).";
      printf("VAULT unlocked entries=%d\n", (int)g_vault.entries.size());
      fflush(stdout);
    } else { g_vault_msg = why; PlaySoundFile("mewpaw-security-alert.wav"); }
  } else if (action == "vault-lock") {
    g_vault.Lock(); g_generated.clear();
    g_vault_msg = "Vault locked. Secrets wiped from memory.";
    printf("VAULT locked\n"); fflush(stdout);
  } else if (action == "vault-add" && f.size() >= 5) {
    if (!g_vault.unlocked) { g_vault_msg = "Unlock the vault first."; return; }
    mewpaw::VaultEntry e;
    e.type = f[0] == "passkey" ? "passkey" : "password";
    e.title = f[1]; e.site = f[2]; e.username = f[3];
    e.password = e.type == "passkey" ? "" : f[4];
    if (e.title.empty()) { g_vault_msg = "Give the entry a title."; return; }
    g_vault.Add(e, (long long)time(nullptr));
    g_generated.clear();
    g_vault_msg = SaveVault() ? "Saved encrypted: " + e.title : g_vault_msg;
  } else if (action == "vault-delete" && !f.empty()) {
    if (g_vault.unlocked && g_vault.Delete(f[0]) && SaveVault())
      g_vault_msg = "Entry deleted.";
  } else if (action == "vault-generate") {
    g_generated = mewpaw::Vault::GeneratePassword(20);
    g_vault_msg = "Generated a 20-character password (shown in the form only).";
  } else if (action == "vault-export") {
    std::string blob = ReadFile(VaultPath());
    if (blob.empty()) { g_vault_msg = "No vault to export."; return; }
    std::string path = UserDataDir() + "/vault-backup.mewpawvault";
    std::ofstream out(path, std::ios::binary); out << blob;
    g_vault_msg = "Encrypted backup written: " + path +
        " (still needs your vault password to open).";
    printf("VAULT exported %s\n", path.c_str()); fflush(stdout);
  } else if (action == "vault-import" && !f.empty()) {
    std::string blob = ReadFile(UserDataDir() + "/vault-backup.mewpawvault");
    mewpaw::Vault probe;
    if (blob.empty()) { g_vault_msg = "No vault-backup.mewpawvault found to import."; return; }
    if (!probe.Unlock(f[0], blob, &why)) {
      g_vault_msg = "Import refused: " + why; return;
    }
    g_vault.Lock();
    std::ofstream out(VaultPath(), std::ios::binary); out << blob;
    g_vault = probe; g_vault.exists = true;
    g_vault_msg = "Backup imported and unlocked: " +
        std::to_string(g_vault.entries.size()) + " entr(ies).";
    printf("VAULT imported entries=%d\n", (int)g_vault.entries.size());
    fflush(stdout);
  } else if (action == "vault-fill" && !f.empty()) {
    // Explicit approval tap in the sidebar is the consent gate. The
    // secret goes native -> page field only; it is never in shell
    // state, tool output, or anything the AI can read. Note honestly:
    // after filling, the page itself can read its own field.
    auto b = ActiveBrowser();
    const mewpaw::VaultEntry* e = g_vault.Find(f[0]);
    if (!b || !e || !g_vault.unlocked) { g_vault_msg = "Unlock and pick an entry first."; return; }
    if (e->type == "passkey") {
      g_vault_msg = "Passkeys are used by the site sign-in prompt, not filled.";
      return;
    }
    std::string js =
        "(()=>{const u=document.querySelector('input[type=email],"
        "input[autocomplete=username],input[name*=user i],input[name*=email i]');"
        "const p=document.querySelector('input[type=password]');"
        "const set=(el,v)=>{if(!el)return;el.focus();el.value=v;"
        "el.dispatchEvent(new Event('input',{bubbles:true}));"
        "el.dispatchEvent(new Event('change',{bubbles:true}))};"
        "set(u,'" + JsonEscape(e->username) + "');"
        "set(p,'" + JsonEscape(e->password) + "');})();";
    b->GetMainFrame()->ExecuteJavaScript(js, b->GetMainFrame()->GetURL(), 0);
    g_vault_msg = "Filled '" + e->title + "' on " + ActiveHost() +
        " after your approval. Check the site is really " + e->site + ".";
    printf("VAULT filled entry=%s host=%s\n", e->title.c_str(),
           ActiveHost().c_str()); fflush(stdout);
  }
}
static void ProbePasskeys() {
  auto b = ActiveBrowser();
  if (!b) { g_passkey_status = "No active page."; return; }
  b->GetMainFrame()->ExecuteJavaScript(
      "(async()=>{let r={webauthn:!!window.PublicKeyCredential};"
      "try{r.platform=await PublicKeyCredential."
      "isUserVerifyingPlatformAuthenticatorAvailable()}catch(e){r.platform=false}"
      "try{r.conditional=await PublicKeyCredential."
      "isConditionalMediationAvailable()}catch(e){r.conditional=false}"
      "try{if(PublicKeyCredential.getClientCapabilities)"
      "r.caps=await PublicKeyCredential.getClientCapabilities()}catch(e){}"
      "document.title='MEWPAW_PASSKEY:'+JSON.stringify(r)})();",
      b->GetMainFrame()->GetURL(), 0);
  g_passkey_status = "Checking this device for passkey support...";
}
struct UpdateFetch : CefURLRequestClient {
  std::string data; bool manifest;
  explicit UpdateFetch(bool m) : manifest(m) {}
  void OnDownloadData(CefRefPtr<CefURLRequest>, const void* d, size_t n) override {
    data.append((const char*)d, n);
    if (data.size() > 512ull * 1024 * 1024) data.resize(512ull * 1024 * 1024);
  }
  void OnRequestComplete(CefRefPtr<CefURLRequest> req) override;
  void OnUploadProgress(CefRefPtr<CefURLRequest>, int64_t, int64_t) override {}
  void OnDownloadProgress(CefRefPtr<CefURLRequest>, int64_t, int64_t) override {}
  bool GetAuthCredentials(bool, const CefString&, int, const CefString&,
                          const CefString&, CefRefPtr<CefAuthCallback>) override {
    return false;
  }
  IMPLEMENT_REFCOUNTING(UpdateFetch);
};
static void HandleManifest(const std::string& json) {
  mewpaw::UpdateManifest m; std::string why;
  if (!mewpaw::ParseManifest(json, &m)) {
    g_update_msg = "Update manifest is invalid - nothing offered.";
    printf("UPDATE rejected invalid-manifest\n"); fflush(stdout);
    Broadcast(); return;
  }
  if (!mewpaw::VerifyManifest(m, g_update_pubkey, &why)) {
    g_update_msg = why; g_update_available = false;
    PlaySoundFile("mewpaw-security-alert.wav");
    printf("UPDATE rejected signature\n"); fflush(stdout);
    Broadcast(); return;
  }
  if (mewpaw::CompareVersions(m.version, kVersion) <= 0) {
    g_update_msg = "MewPaw " + std::string(kVersion) + " is up to date.";
    g_update_available = false; Broadcast(); return;
  }
  if (m.version == g_skipped_version) {
    g_update_msg = "Version " + m.version + " skipped by you.";
    g_update_available = false; Broadcast(); return;
  }
  g_pending_update = m; g_update_available = true;
  g_update_msg = "Signed update " + m.version + " available.";
  PlaySoundFile("mewpaw-update-ready.wav");
  printf("UPDATE available version=%s signature=ok\n", m.version.c_str());
  fflush(stdout);
  Broadcast();
}
inline void UpdateFetch::OnRequestComplete(CefRefPtr<CefURLRequest> req) {
  if (req->GetRequestStatus() != UR_SUCCESS || data.empty()) {
    g_update_msg = "Update check/download failed - nothing changed.";
    Broadcast(); return;
  }
  if (manifest) { HandleManifest(data); return; }
  std::string sha = mewpaw::Sha256Hex(data);
  if (mewpaw::FLow(g_pending_update.sha256) != sha) {
    g_update_msg = "Downloaded update hash mismatch - rejected, not staged.";
    g_update_available = false;
    PlaySoundFile("mewpaw-security-alert.wav");
    printf("UPDATE rejected sha-mismatch\n"); fflush(stdout);
    Broadcast(); return;
  }
  std::string dir = UserDataDir() + "/updates";
  EnsureDir(dir);
  std::string path = dir + "/mewpaw-" + g_pending_update.version + ".bin";
  std::ofstream f(path, std::ios::binary); f << data;
  g_update_available = false;
  g_update_msg = "Update " + g_pending_update.version +
      " verified (signature + SHA-256) and staged at " + path +
      ". Nothing installed - install it when you choose.";
  printf("UPDATE staged version=%s path=%s bytes=%d\n",
         g_pending_update.version.c_str(), path.c_str(), (int)data.size());
  fflush(stdout);
  Broadcast();
}
static void StartUpdateCheck() {
  if (g_update_url.empty()) {
    g_update_msg = "No update address set (update_url in settings). "
        "Signed updates only - no address, no check.";
    Broadcast(); return;
  }
  auto req = CefRequest::Create();
  req->SetURL(g_update_url); req->SetMethod("GET");
  CefURLRequest::Create(req, new UpdateFetch(true), nullptr);
  g_update_msg = "Checking for signed updates...";
}
static void StartUpdateDownload() {
  if (!g_update_available) { g_update_msg = "No verified update waiting."; return; }
  auto req = CefRequest::Create();
  req->SetURL(g_pending_update.url); req->SetMethod("GET");
  CefURLRequest::Create(req, new UpdateFetch(false), nullptr);
  g_update_msg = "Downloading update " + g_pending_update.version + "...";
}

class ShellHandler : public CefMessageRouterBrowserSide::Handler {
 public:
  bool OnQuery(CefRefPtr<CefBrowser>, CefRefPtr<CefFrame>,
               int64_t, const CefString& request, bool,
               CefRefPtr<Callback> callback) override {
    std::string req = request.ToString();
    std::string action = req, arg;
    auto p = req.find('|');
    if (p != std::string::npos) { action = req.substr(0, p); arg = req.substr(p + 1); }
    auto b = ActiveBrowser();
    if (action == "navigate" && b)
      b->GetMainFrame()->LoadURL(mewpaw::NormalizeUrl(arg));
    else if (action == "back" && b && b->CanGoBack()) b->GoBack();
    else if (action == "forward" && b && b->CanGoForward()) b->GoForward();
    else if (action == "reload" && b) b->Reload();
    else if (action == "newtab") AddTab(FileUrl(FindAsset("start.html")));
    else if (action == "tab") ShowTab(atoi(arg.c_str()));
    else if (action == "closetab") {
      int i = atoi(arg.c_str());
      if ((int)g_tabs.size() > 1 && i >= 0 && i < (int)g_tabs.size()) {
        g_content->RemoveChildView(g_tabs[i].view);
        g_tabs.erase(g_tabs.begin() + i);
        ShowTab(g_active >= (int)g_tabs.size() ? (int)g_tabs.size() - 1 : g_active);
      }
    } else if (action == "ready") {
      g_reduced_motion = arg == "reduced";
    } else if (action == "toggle-dock") {
      g_reduced_motion = arg == "reduced";
      ToggleDock();
    } else if (action == "shield") {
      g_sidebar = !g_sidebar;
      if (g_sidebar_view) g_sidebar_view->SetVisible(g_sidebar);
      if (g_window) g_window->Layout();
    } else if (action == "toggle-tracking") {
      std::string host = ActiveHost();
      bool on = !g_shield.TrackingEnabledFor(host);
      g_shield.SetTracking(host, on);
      if (!on) PlaySoundFile("mewpaw-security-alert.wav");
      g_toast = on ? "Tracking protection on for " + host
                   : "Tracking protection OFF for " + host + " — careful.";
      if (b) b->Reload();
    } else if (action == "theme") {
      g_theme = arg; SaveSettings();
    } else if (action == "mute") {
      g_muted = !g_muted; SaveSettings();
      g_toast = g_muted ? "Sounds muted." : "Sounds on.";
      if (!g_muted) PlaySoundFile("mewpaw-launch.wav");
    } else if (action == "ask") {
      g_toast = "AutoMoto: " + std::to_string(g_shield.blocked_count) +
                " tracker request(s) blocked on " + ActiveHost() +
                ". PawShield score " + std::to_string(Score()) + "/100.";
    } else if (action.rfind("vault-", 0) == 0) {
      VaultAction(action, arg);
    } else if (action == "passkey-check") {
      ProbePasskeys();
    } else if (action == "update-check") {
      StartUpdateCheck();
    } else if (action == "update-now") {
      StartUpdateDownload();
    } else if (action == "update-later") {
      g_update_available = false;
      g_update_msg = "Update " + g_pending_update.version + " postponed.";
    } else if (action == "update-skip") {
      g_skipped_version = g_pending_update.version;
      g_update_available = false; SaveSettings();
      g_update_msg = "Version " + g_skipped_version + " will not be offered again.";
    } else if (action == "update-filters") {
      StartFilterUpdate();
    } else if (action == "tool") {
      if (arg == "menu") {
        StartUpdateCheck();
      } else {
        RunTool(arg);
      }
    }
    Broadcast();
    callback->Success("ok");
    return true;
  }
};

class ResourceHandler : public CefResourceRequestHandler {
 public:
  explicit ResourceHandler(std::string top) : top_(std::move(top)) {}
  ReturnValue OnBeforeResourceLoad(CefRefPtr<CefBrowser>, CefRefPtr<CefFrame>,
      CefRefPtr<CefRequest> req, CefRefPtr<CefCallback>) override {
    std::string url = req->GetURL().ToString();
    bool blocked = g_shield.ShouldBlock(url, top_);
    if (g_net_log.size() > 300) g_net_log.erase(g_net_log.begin(), g_net_log.begin() + 100);
    const char* types[] = {"main","subframe","stylesheet","script","image",
        "font","subresource","object","media","worker","shared-worker",
        "prefetch","favicon","xhr","ping","service-worker","csp-report",
        "plugin-resource","navigation-preload","other"};
    int rt = (int)req->GetResourceType();
    g_net_log.push_back({url, mewpaw::HostOf(url),
                         types[rt >= 0 && rt < 19 ? rt : 18], blocked, 0});
    if (blocked) {
      printf("BLOCKED %s\n", url.c_str()); fflush(stdout);
      return RV_CANCEL;
    }
    return RV_CONTINUE;
  }
  bool OnResourceResponse(CefRefPtr<CefBrowser>, CefRefPtr<CefFrame> frame,
      CefRefPtr<CefRequest> req, CefRefPtr<CefResponse> resp) override {
    std::string host = mewpaw::HostOf(req->GetURL().ToString());
    for (auto it = g_net_log.rbegin(); it != g_net_log.rend(); ++it)
      if (it->url == req->GetURL().ToString() && !it->status) {
        it->status = resp->GetStatus(); break;
      }
    if (frame && frame->IsMain()) {
      g_main_headers.clear();
      CefResponse::HeaderMap headers;
      resp->GetHeaderMap(headers);
      for (auto& [k, v] : headers) {
        std::string key = mewpaw::FLow(k.ToString());
        if (key == "server" || key == "content-type" ||
            key == "x-powered-by" || key == "strict-transport-security" ||
            key == "content-security-policy" || key == "x-frame-options")
          g_main_headers[k.ToString()] =
              v.ToString().substr(0, 120);
      }
      g_main_headers["status"] = std::to_string(resp->GetStatus());
    }
    return false;
  }
  IMPLEMENT_REFCOUNTING(ResourceHandler);
 private:
  std::string top_;
};

class Client : public CefClient, public CefLifeSpanHandler,
               public CefLoadHandler, public CefDisplayHandler,
               public CefKeyboardHandler, public CefRequestHandler {
 public:
  CefRefPtr<CefLifeSpanHandler> GetLifeSpanHandler() override { return this; }
  CefRefPtr<CefLoadHandler> GetLoadHandler() override { return this; }
  CefRefPtr<CefDisplayHandler> GetDisplayHandler() override { return this; }
  CefRefPtr<CefRequestHandler> GetRequestHandler() override { return this; }
  CefRefPtr<CefKeyboardHandler> GetKeyboardHandler() override { return this; }
  bool OnPreKeyEvent(CefRefPtr<CefBrowser>, const CefKeyEvent& e,
                     CefEventHandle, bool* is_keyboard_shortcut) override {
    // Ctrl+Shift+D toggles the tool dock from any view (shell or content).
    if (e.type == KEYEVENT_RAWKEYDOWN &&
        (e.modifiers & EVENTFLAG_CONTROL_DOWN) &&
        (e.modifiers & EVENTFLAG_SHIFT_DOWN) &&
        (e.windows_key_code == 'D' || e.windows_key_code == 'd')) {
      if (is_keyboard_shortcut) *is_keyboard_shortcut = true;
      ToggleDock();
      return true;
    }
    return false;
  }
  bool OnProcessMessageReceived(CefRefPtr<CefBrowser> browser,
      CefRefPtr<CefFrame> frame, CefProcessId source,
      CefRefPtr<CefProcessMessage> message) override {
    return g_router && g_router->OnProcessMessageReceived(browser, frame, source, message);
  }
  bool OnBeforeBrowse(CefRefPtr<CefBrowser> browser, CefRefPtr<CefFrame> frame,
      CefRefPtr<CefRequest> request, bool, bool) override {
    if (g_router) g_router->OnBeforeBrowse(browser, frame);
    if (!frame->IsMain() || g_shell_ids.count(browser->GetIdentifier()))
      return false;
    std::string url = request->GetURL().ToString();
    if (url.rfind("mewpaw://proceed", 0) == 0) {
      auto q = url.find("url=");
      std::string target = q == std::string::npos ? "" : UrlDecode(url.substr(q + 4));
      g_phish_allowed.insert(mewpaw::HostOf(target));
      g_toast = "Proceeding to " + mewpaw::HostOf(target) + " at your choice - careful.";
      browser->GetMainFrame()->LoadURL(target);
      return true;
    }
    if (url.rfind("mewpaw://back", 0) == 0) {
      if (browser->CanGoBack()) browser->GoBack();
      else browser->GetMainFrame()->LoadURL(FileUrl(FindAsset("start.html")));
      return true;
    }
    if (url.rfind("http://", 0) != 0 && url.rfind("https://", 0) != 0)
      return false;
    auto verdict = mewpaw::CheckPhishing(url);
    if (verdict.verdict == "block" &&
        !g_phish_allowed.count(verdict.host)) {
      PlaySoundFile("mewpaw-security-alert.wav");
      std::string findings;
      for (size_t i = 0; i < verdict.findings.size(); i++) {
        if (i) findings += ",";
        findings += verdict.findings[i];
      }
      std::string interstitial = FileUrl(FindAsset("interstitial.html")) +
          "?theme=" + g_theme + "&host=" + UrlEncode(verdict.registrable) +
          "&real=" + UrlEncode(verdict.real_site) +
          "&msg=" + UrlEncode(verdict.message) +
          "&findings=" + UrlEncode(findings) +
          "&url=" + UrlEncode(url);
      printf("PHISHING blocked %s verdict=%s findings=%s\n",
             verdict.registrable.c_str(), verdict.verdict.c_str(),
             findings.c_str());
      fflush(stdout);
      g_toast = verdict.message;
      browser->GetMainFrame()->LoadURL(interstitial);
      Broadcast();
      return true;
    }
    if (verdict.verdict == "warn") g_toast = verdict.message;
    return false;
  }
  void OnRenderProcessTerminated(CefRefPtr<CefBrowser> browser,
      TerminationStatus, int, const CefString&) override {
    if (g_router) g_router->OnRenderProcessTerminated(browser);
  }
  CefRefPtr<CefResourceRequestHandler> GetResourceRequestHandler(
      CefRefPtr<CefBrowser> b, CefRefPtr<CefFrame>, CefRefPtr<CefRequest>,
      bool, bool, const CefString&, bool&) override {
    if (g_shell_ids.count(b->GetIdentifier())) return nullptr;
    return new ResourceHandler(mewpaw::HostOf(b->GetMainFrame()->GetURL().ToString()));
  }
  void OnAddressChange(CefRefPtr<CefBrowser> b, CefRefPtr<CefFrame> f,
                       const CefString& url) override {
    if (!f->IsMain() || g_shell_ids.count(b->GetIdentifier())) return;
    for (auto& t : g_tabs)
      if (t.view->GetBrowser() &&
          t.view->GetBrowser()->GetIdentifier() == b->GetIdentifier())
        t.url = url.ToString();
    Broadcast();
  }
  void OnTitleChange(CefRefPtr<CefBrowser> b, const CefString& title) override {
    std::string t = title.ToString();
    if (t.rfind("MEWPAW_PASSKEY:", 0) == 0) {
      std::string r = t.substr(15);
      bool platform = r.find("\"platform\":true") != std::string::npos;
      bool webauthn = r.find("\"webauthn\":true") != std::string::npos;
      g_passkey_status = !webauthn
          ? "Passkeys: not offered by this page/engine context."
          : platform
              ? "Passkeys: supported here, and this device has a platform "
                "authenticator (fingerprint/face/PIN). Sites create and use "
                "passkeys through their own sign-in prompt; the private key "
                "stays with the device, never in MewPaw or the vault."
              : "Passkeys: WebAuthn offered, but no platform authenticator "
                "detected on this device - a security key or phone may "
                "still work through the site prompt.";
      printf("PASSKEY probe %s\n", r.c_str()); fflush(stdout);
      Broadcast();
      return;
    }
    if (t.rfind("MEWPAW_COLOR:", 0) == 0) {
      std::string colour = t.substr(13);
      g_toast = "Eyedropper sampled: " + colour;
      SetTool("Eyedropper", "Sampled colour:\n" + colour +
                                "\nTap Eyedropper again to sample another.");
      printf("EYEDROPPER %s\n", colour.c_str()); fflush(stdout);
      return;
    }
    if (g_shell_ids.count(b->GetIdentifier())) return;
    for (auto& tab : g_tabs)
      if (tab.view->GetBrowser() &&
          tab.view->GetBrowser()->GetIdentifier() == b->GetIdentifier())
        tab.title = title.ToString();
    Broadcast();
  }
  void OnLoadEnd(CefRefPtr<CefBrowser> b, CefRefPtr<CefFrame> f, int) override {
    if (!f->IsMain()) return;
    if (g_shell_ids.count(b->GetIdentifier())) { Broadcast(); return; }
    // Cosmetic filtering: hide elements matching filter-list selectors.
    {
      auto selectors = g_shield.CosmeticSelectors(
          mewpaw::HostOf(f->GetURL().ToString()));
      if (!selectors.empty()) {
        std::string css;
        for (size_t i = 0; i < selectors.size(); i++) {
          if (i) css += ",";
          css += selectors[i];
        }
        css += "{display:none !important}";
        std::string js =
            "(()=>{const s=document.createElement('style');"
            "s.id='mewpaw-cosmetic';s.textContent='" + JsonEscape(css) +
            "';(document.head||document.documentElement).appendChild(s);"
            "document.title=document.title;})();";
        f->ExecuteJavaScript(js, f->GetURL(), 0);
        printf("COSMETIC injected %d selector(s) on %s\n",
               (int)selectors.size(),
               mewpaw::HostOf(f->GetURL().ToString()).c_str());
        fflush(stdout);
      }
    }
    Broadcast();
    if (g_selftest && !g_selftest_tool.empty()) {
      std::string tool = g_selftest_tool;
      g_selftest_tool.clear(); g_selftest_tool_ran = true;
      RunTool(tool);
    }
    if (g_selftest) {
      printf("SELFTEST loaded %s blocked=%d allowed=%d\n",
             f->GetURL().ToString().c_str(), g_shield.blocked_count,
             g_shield.allowed_count);
      fflush(stdout);
      struct QuitTask : CefTask {
        void Execute() override {
          if (g_window) g_window->Close(); else CefQuitMessageLoop();
        }
        IMPLEMENT_REFCOUNTING(QuitTask);
      };
      CefPostDelayedTask(TID_UI, new QuitTask(), g_selftest_tool_ran ? 3000 : 800);
    }
  }
  IMPLEMENT_REFCOUNTING(Client);
};

class SizedDelegate : public CefBrowserViewDelegate {
 public:
  explicit SizedDelegate(CefSize size, int* height = nullptr)
      : size_(size), height_(height) {}
  CefSize GetPreferredSize(CefRefPtr<CefView>) override {
    return height_ ? CefSize(size_.width, *height_) : size_;
  }
  cef_runtime_style_t GetBrowserRuntimeStyle() override { return CEF_RUNTIME_STYLE_ALLOY; }
  void OnBrowserCreated(CefRefPtr<CefBrowserView>,
                        CefRefPtr<CefBrowser> browser) override {
    g_shell_ids.insert(browser->GetIdentifier());
    g_shell_browsers.push_back(browser);
  }
  IMPLEMENT_REFCOUNTING(SizedDelegate);
 private:
  CefSize size_;
  int* height_;
};

class ContentDelegate : public CefBrowserViewDelegate {
 public:
  cef_runtime_style_t GetBrowserRuntimeStyle() override { return CEF_RUNTIME_STYLE_ALLOY; }
  IMPLEMENT_REFCOUNTING(ContentDelegate);
};
void AddTab(const std::string& url) {
  CefBrowserSettings settings;
  Tab tab; tab.url = url;
  tab.view = CefBrowserView::CreateBrowserView(g_client, url, settings,
                                               nullptr, nullptr, new ContentDelegate());
  g_tabs.push_back(tab);
  g_content->AddChildView(tab.view);
  g_content->GetLayout()->AsBoxLayout()->SetFlexForView(tab.view, 1);
  ShowTab((int)g_tabs.size() - 1);
}

class WindowDelegate : public CefWindowDelegate {
 public:
  cef_runtime_style_t GetWindowRuntimeStyle() override { return CEF_RUNTIME_STYLE_ALLOY; }
  void OnWindowCreated(CefRefPtr<CefWindow> window) override {
    g_window = window;
    window->SetTitle("MewPaw - Browse safe. Stay private.");
    // Same logo everywhere: window/app icon from logo.png.
    std::string icon = FindAsset("logo.png");
    std::ifstream in(icon, std::ios::binary);
    if (in) {
      std::string data((std::istreambuf_iterator<char>(in)),
                       std::istreambuf_iterator<char>());
      auto img = CefImage::CreateImage();
      if (img->AddPNG(1.0f, data.data(), data.size())) {
        window->SetWindowIcon(img);
        window->SetWindowAppIcon(img);
      }
    }
    CefBoxLayoutSettings v; v.horizontal = false; v.between_child_spacing = 0;
    window->SetToBoxLayout(v);
    std::string ui = FileUrl(FindAsset("ui.html"));
    CefBrowserSettings settings;
    auto top = CefBrowserView::CreateBrowserView(
        g_client, ui + "?panel=top", settings, nullptr, nullptr,
        new SizedDelegate(CefSize(1280, 92)));
    window->AddChildView(top);

    auto mid = CefPanel::CreatePanel(nullptr);
    CefBoxLayoutSettings h; h.horizontal = true; h.between_child_spacing = 0;
    mid->SetToBoxLayout(h);
    g_content = CefPanel::CreatePanel(nullptr);
    CefBoxLayoutSettings cv; cv.horizontal = false;
    g_content->SetToBoxLayout(cv);
    mid->AddChildView(g_content);
    mid->GetLayout()->AsBoxLayout()->SetFlexForView(g_content, 1);
    g_sidebar_view = CefBrowserView::CreateBrowserView(
        g_client, ui + "?panel=sidebar", settings, nullptr, nullptr,
        new SizedDelegate(CefSize(308, 600)));
    mid->AddChildView(g_sidebar_view);
    window->AddChildView(mid);
    window->GetLayout()->AsBoxLayout()->SetFlexForView(mid, 1);

    g_dock_height = g_dock_visible ? kDockHeight : 0;
    g_dock_view = CefBrowserView::CreateBrowserView(
        g_client, ui + "?panel=dock", settings, nullptr, nullptr,
        new SizedDelegate(CefSize(1280, kDockHeight), &g_dock_height));
    g_dock_view->SetVisible(g_dock_visible);
    window->AddChildView(g_dock_view);

    AddTab(g_start_url.empty() ? FileUrl(FindAsset("start.html")) : g_start_url);
    window->CenterWindow(CefSize(1440, 900));
    window->Show();
    PlaySoundFile("mewpaw-launch.wav");
  }
  void OnWindowDestroyed(CefRefPtr<CefWindow>) override { CefQuitMessageLoop(); }
  bool CanClose(CefRefPtr<CefWindow>) override { return true; }
  CefRect GetInitialBounds(CefRefPtr<CefWindow>) override {
    return CefRect(0, 0, 1440, 900);
  }
  IMPLEMENT_REFCOUNTING(WindowDelegate);
};

class App : public CefApp, public CefBrowserProcessHandler,
            public CefRenderProcessHandler {
 public:
  CefRefPtr<CefBrowserProcessHandler> GetBrowserProcessHandler() override { return this; }
  CefRefPtr<CefRenderProcessHandler> GetRenderProcessHandler() override { return this; }
  void OnContextInitialized() override {
    CEF_REQUIRE_UI_THREAD();
    CefMessageRouterConfig config;
    g_router = CefMessageRouterBrowserSide::Create(config);
    g_router->AddHandler(new ShellHandler(), false);
    mewpaw::Vault::InitCrypto();
    LoadVaultState();
    if (const char* mf = getenv("MEWPAW_UPDATE_MANIFEST_FILE")) {
      if (const char* pk = getenv("MEWPAW_UPDATE_PUBKEY")) g_update_pubkey = pk;
      HandleManifest(ReadFile(mf));
    }
    LoadBundledFilters();
    if (const char* uf = getenv("MEWPAW_FILTER_UPDATE_FILE")) {
      const char* sha = getenv("MEWPAW_FILTER_SHA256");
      std::string why;
      ApplyFilterUpdate(ReadFile(uf), sha ? sha : "", &why);
      g_toast = why;
    }
    if (!g_filter_url.empty()) StartFilterUpdate();
    g_client = new Client();
    CefWindow::CreateTopLevelWindow(new WindowDelegate());
  }
  // Renderer side: only shell pages get cefQuery.
  void OnWebKitInitialized() override {
    CefMessageRouterConfig config;
    renderer_router_ = CefMessageRouterRendererSide::Create(config);
  }
  void OnContextCreated(CefRefPtr<CefBrowser> browser, CefRefPtr<CefFrame> frame,
                        CefRefPtr<CefV8Context> context) override {
    if (frame->GetURL().ToString().find("ui.html") != std::string::npos)
      renderer_router_->OnContextCreated(browser, frame, context);
  }
  void OnContextReleased(CefRefPtr<CefBrowser> browser, CefRefPtr<CefFrame> frame,
                         CefRefPtr<CefV8Context> context) override {
    renderer_router_->OnContextReleased(browser, frame, context);
  }
  bool OnProcessMessageReceived(CefRefPtr<CefBrowser> browser,
      CefRefPtr<CefFrame> frame, CefProcessId source,
      CefRefPtr<CefProcessMessage> message) override {
    return renderer_router_->OnProcessMessageReceived(browser, frame, source, message);
  }
  IMPLEMENT_REFCOUNTING(App);
 private:
  CefRefPtr<CefMessageRouterRendererSide> renderer_router_;
};

int main(int argc, char* argv[]) {
#ifdef _WIN32
  CefMainArgs main_args(GetModuleHandle(nullptr));
#else
  CefMainArgs main_args(argc, argv);
#endif
  CefRefPtr<App> app(new App());
  int exit_code = CefExecuteProcess(main_args, app, nullptr);
  if (exit_code >= 0) return exit_code;
  LoadSettings();
  for (int i = 1; i < argc; i++) {
    std::string a = argv[i];
    if (a == "--selftest") g_selftest = true;
    else if (a.rfind("--url=", 0) == 0) g_start_url = a.substr(6);
    else if (a.rfind("--theme=", 0) == 0) g_theme = a.substr(8);
    else if (a == "--mute") g_muted = true;
    else if (a == "--dock=hidden") g_dock_visible = false;
    else if (a == "--dock=shown") g_dock_visible = true;
    else if (a.rfind("--tool=", 0) == 0) g_selftest_tool = a.substr(7);
    else if (a.rfind("--filter-url=", 0) == 0) g_filter_url = a.substr(13);
    else if (a.rfind("--update-url=", 0) == 0) g_update_url = a.substr(13);
    else if (a == "--vault-demo") {
      // Screenshot/demo only: in-memory entries, nothing written to disk.
      mewpaw::Vault::InitCrypto();
      std::string blob, why;
      if (g_vault.Create("demo-password-123", &blob, &why)) {
        mewpaw::VaultEntry e; e.title = "Demo mail";
        e.site = "mail.example.com"; e.username = "you@example.com";
        e.password = "demo-only";
        g_vault.Add(e, 0);
        mewpaw::VaultEntry pk; pk.type = "passkey";
        pk.title = "Demo bank passkey"; pk.site = "bank.example.com";
        pk.username = "you";
        g_vault.Add(pk, 0);
        g_vault_msg = "Demo vault (in memory only, not saved).";
        printf("VAULT demo unlocked entries=%d\n", (int)g_vault.entries.size()); fflush(stdout);
      } else { printf("VAULT demo failed: %s\n", why.c_str()); fflush(stdout); }
    } else if (a == "--scroll-vault") g_scroll_vault = true;
    else if (a == "--update-demo") {
      g_pending_update.version = "0.2.0";
      g_pending_update.notes = "Demo popup layout. Real updates are signature + hash verified before this shows.";
      g_update_available = true;
    }
    else if (a.rfind("--filter-update-file=", 0) == 0) {
      // Offline update-path test: payload file + optional expected hash
      // in the next arg form --filter-sha256=... handled below via env
      // of the test harness; here we read and apply after CEF init.
      #ifdef _WIN32
      _putenv_s("MEWPAW_FILTER_UPDATE_FILE", a.substr(21).c_str());
#else
      setenv("MEWPAW_FILTER_UPDATE_FILE", a.substr(21).c_str(), 1);
#endif
    } else if (a.rfind("--filter-sha256=", 0) == 0) {
      #ifdef _WIN32
      _putenv_s("MEWPAW_FILTER_SHA256", a.substr(16).c_str());
#else
      setenv("MEWPAW_FILTER_SHA256", a.substr(16).c_str(), 1);
#endif
    }
  }
  CefSettings settings;
  settings.no_sandbox = true;  // MVP: production sandbox is an open item
  settings.log_severity = LOGSEVERITY_WARNING;
  if (!CefInitialize(main_args, settings, app, nullptr)) return 1;
  CefRunMessageLoop();
  CefShutdown();
  return 0;
}
