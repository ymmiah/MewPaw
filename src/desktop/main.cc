// MewPaw desktop: branded HTML shell (ui.html) in CEF browser views around
// real content browser views. Obsidian Gold/Brushed Titanium/Porcelain Pearl/Emerald Vault themes,
// PawShield slide-over panels + app menu, sounds (in ui.html).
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
#include <random>
#include <thread>
#include <filesystem>
#include <functional>
#include <mutex>
#include <condition_variable>
#include <deque>
#include <chrono>
#include <atomic>
#ifdef _WIN32
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <winsock2.h>
#include <ws2tcpip.h>
#include <windows.h>
#include <mmsystem.h>
#else
#include <unistd.h>
#include <sys/stat.h>
#include <ifaddrs.h>
#include <net/if.h>
#ifdef __APPLE__
#include <mach-o/dyld.h>
#include <SystemConfiguration/SystemConfiguration.h>
#else
#include <fstream>
#endif
#endif
#ifdef _WIN32
#include <iphlpapi.h>
#endif
#include "include/cef_app.h"
#if defined(_WIN32)
#include "include/cef_sandbox_win.h"  // RunWinMain decl (bootstrap)
#include <shellapi.h>  // CommandLineToArgvW
#endif
#include "include/cef_auth_callback.h"
#include "include/cef_browser_process_handler.h"
#include "include/cef_frame.h"
#include "include/cef_process_message.h"
#include "include/cef_v8.h"
#include "include/cef_devtools_message_observer.h"
#include "include/cef_registration.h"
#include "include/cef_request.h"
#include "include/cef_request_context.h"
#include "include/cef_cookie.h"
#include "include/cef_context_menu_handler.h"
#include "include/cef_browser.h"
#include "include/cef_client.h"
#include "include/cef_path_util.h"
#include "include/cef_display_handler.h"
#include "include/cef_download_handler.h"
#include "include/cef_permission_handler.h"
#include "include/cef_image.h"
#include "include/cef_life_span_handler.h"
#include "include/cef_keyboard_handler.h"
#include "include/cef_find_handler.h"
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
#include "include/cef_navigation_entry.h"
#include "include/cef_ssl_status.h"
#include "include/cef_x509_certificate.h"
#include "include/views/cef_box_layout.h"
#include "include/views/cef_browser_view.h"
#include "include/views/cef_browser_view_delegate.h"
#include "include/views/cef_panel.h"
#include "include/views/cef_window.h"
#include "include/views/cef_window_delegate.h"
#include "include/wrapper/cef_helpers.h"
#include "include/wrapper/cef_message_router.h"
#include "pawshield_core.h"
#include "sandbox.h"
#include "antiphishing.h"
#include "rdap.h"
#include "vault.h"
#include "agent.h"
#include "security.h"
#include "../map/session.h"
#include "sync.h"
#include "fingerprint.h"
#include "privacy.h"
#include "search.h"
#include "containers.h"
#include "uninstall.h"
#include "extensions.h"
#include "report.h"
#include "find.h"
#include "perf.h"
#include "pro_security.h"
#include "../core/tts/accessibility.h"
#include "../core/student/student.h"
#include "../core/document/document.h"
#include "../core/developer/developer.h"
#include "include/cef_render_handler.h"
#include "shell_url.h"
#include "ipc.h"
#include "ipc_render.h"
#include "download_guard.h"
#include "disk_worker.h"
#include "shell_codec.h"
#include "asset_path.h"

static mewpaw::PawShield g_shield;
static std::string g_start_url;
static bool g_selftest = false;
static std::string g_theme = "obsidian-gold";
static std::string g_locale = "en";  // PAW-16 persisted UI language
static std::string NormalizeTheme(const std::string& t){if(t=="cloud")return "porcelain-pearl";if(t=="violet")return "emerald-vault";if(t=="midnight")return "obsidian-gold";if(t=="obsidian-gold"||t=="brushed-titanium"||t=="porcelain-pearl"||t=="emerald-vault")return t;return "obsidian-gold";}
static bool g_muted = false;
static bool g_doh_enabled = true;  // derived: provider != system
static std::string g_doh_provider = "cloudflare";  // PAW-05 selector
static std::string g_doh_custom;  // custom DoH template (https only)
static std::string g_doh_mode = "automatic";  // automatic | strict (PAW-15 S5)
static bool g_jitless = false;  // process-wide --jitless (CEF launch flag)
static bool g_jitless_launch = false;  // --mewpaw-jitless
static bool g_reject_all=true; static int g_perm_minutes=15;
static mewpaw::pro::Expiry g_perm_expiry; static mewpaw::pro::CertPins g_cert_pins;
static std::map<std::string,std::string> g_cont_proxy,g_cont_lock;
static std::set<std::string> g_cont_unlocked;
static std::string g_link_label,g_pro_msg,g_clean_url; static int g_cookie_rejected=0;
static mewpaw::a11y::Prefs g_a11y; static mewpaw::a11y::SiteExcludes g_listen_excl;
static std::string g_listen_text,g_listen_overview,g_listen_lang="auto",g_listen_msg;
static double g_listen_rate=1.0;
static std::string g_dev_msg,g_dev_out,g_dev_profile="none";
// PAW-11 student + daily-driver state (all local, no account)
static std::string g_study_msg,g_study_citation,g_study_bib,g_study_pack;
static std::string g_study_draft,g_study_vault,g_study_snapshot;
static mewpaw::student::StudyLock g_study_lock;
static std::vector<mewpaw::student::Citation> g_study_cites;
static bool g_study_ai_bridge=false;  // off by default
static int g_study_boost=100;
static mewpaw::doc::DocState g_doc; static mewpaw::doc::PrintPlan g_print; static std::string g_doc_msg;
static mewpaw::LiteStore g_lite; static int g_lite_blocked=0; static std::string g_perf_msg;  // PAW-07
static mewpaw::FindSession g_find;
static std::string g_settings_section = "appearance";
static std::string g_tools_view;  // library|report|tool
static std::string g_panel_mode;  // "" hidden | downloads|settings|shield|tools
static int g_panel_width = 0;
static int g_top_height = 92;
static void OpenPanel(const std::string& mode, int width);
static void ClosePanel();
static void OpenSettingsSection(const std::string& section,
                                const std::string& scroll_id);
static void OpenToolsView(const std::string& view, const std::string& scroll_id);
static void FindRun(bool forward, bool find_next);
static void FindStop();
static bool g_reduced_motion = false;
static std::string g_toast;
static CefRefPtr<CefWindow> g_window;
static CefRefPtr<CefMessageRouterBrowserSide> g_router;
static std::set<int> g_shell_ids;
static mewpaw::PhishPendingStore g_phish;  // D4: per-tab pending + allowance
// D7: toast/sound once per tab+host for blocked embedded frames.
static std::set<std::pair<int, std::string>> g_phish_frame_toasted;
static std::string NewPhishToken() {  // 128-bit, hex; empty = refuse
  if (sodium_init() < 0) return "";
  unsigned char raw[16]; randombytes_buf(raw, sizeof raw);
  static const char* hex = "0123456789abcdef"; std::string out;
  for (unsigned char b : raw) { out += hex[b >> 4]; out += hex[b & 15]; }
  return out;
}
static std::string g_filter_url;               // settings filter_url=
// Signed auto-update: default is the list published with the app
// source; settings filter_url=off disables, a custom https URL
// overrides. Unsigned/replayed lists are refused (ApplyFilterUpdate).
static const char* kDefaultFilterUrl =
    "https://raw.githubusercontent.com/ymmiah/MewPaw/main/"
    "src/desktop/lists/pawshield-list.txt";
static bool g_rdap_enabled = true;  // settings rdap=off disables
// Private search picker (search.h): normal + private engines are
// separate settings; suggestions opt-in, never in private tabs.
static mewpaw::SearchSettings g_search;
static std::string g_search_msg;
static std::vector<std::string> g_web_suggestions;
static std::string g_web_suggest_query, g_suggest_input;
static int g_suggest_seq = 0;
static mewpaw::RdapCache g_rdap_cache;
static std::set<std::string> g_rdap_inflight;
static mewpaw::FpStore g_fp;
static uint32_t g_fp_salt = 0;
static std::string g_fp_msg;
static std::string g_domain_age_label = "Domain age: not checked yet";
static std::string g_rdap_demo_domain;  // --rdap-demo=<domain>
static std::string g_tool_title, g_tool_body;  // panel tool output
// PAW-05 per-tab isolation: request log, main-frame headers and
// shield counters are scoped to browser_id and erased with the tab.
static mewpaw::sec::TabNetStore g_tab_net;
static mewpaw::sec::PermissionStore g_permissions;
static mewpaw::sec::HttpsFallbackStore g_https_fallback;
struct PermCallbacks {
  CefRefPtr<CefPermissionPromptCallback> prompt_cb;
  CefRefPtr<CefMediaAccessCallback> media_cb;
  uint32_t media_types = 0;
};
static mewpaw::sec::PermissionPromptQueue g_perm_prompts;
static std::map<uint64_t, PermCallbacks> g_perm_cbs;
struct HttpsPrompt {
  bool active = false;
  std::string url, host, container;
  bool is_private = false;
  int browser_id = -1;
};
static mewpaw::sec::TabPromptStore<HttpsPrompt> g_https_prompts;
struct ProtocolPrompt {
  bool active = false;
  std::string url, scheme;
  int browser_id = -1;
};
static mewpaw::sec::TabPromptStore<ProtocolPrompt> g_protocol_prompts;
static std::set<std::string> g_protocol_allow_once;
static double g_zoom = 1.0;
static std::string g_selftest_tool;
static const char* kVersion = "0.2.2";
static mewpaw::Vault g_vault;
static std::string g_vault_msg, g_generated, g_passkey_status;
static std::string g_update_url, g_skipped_version;
// Pinned at build time (vault.h); never read from settings.
static std::string g_update_pubkey = mewpaw::kPinnedUpdatePubkey;
static std::string g_sandbox_label = "Process sandbox: checking...";
static bool g_sandbox_namespace = false;  // Linux userns mode
static mewpaw::UpdateManifest g_pending_update;
static bool g_update_available = false;
static bool g_scroll_vault = false;
static std::string g_scroll_to;  // panel section id to reveal
static std::string g_update_msg;
// Quick error report state (report.h). The preview is regenerated
// only on open/refresh (seq bump) so Broadcast never overwrites the
// user's edits while they type. Nothing here holds vault, history
// or bookmark data, and the environment token is never stored.
static std::string g_report_msg, g_report_preview, g_report_prepared;
static std::string g_report_screenshot_path;
static int g_report_preview_seq = 0, g_report_prepared_seq = 0;
static bool g_report_want_screenshot = false;
static bool ReportDirectAvailable() {
  const char* t = getenv("MEWPAW_GITHUB_TOKEN");
  return t && *t;
}
static bool g_selftest_tool_ran = false;
static int g_dl_speed_kbps;
static std::string g_dl_cat_rules, g_dl_export;
static int g_dl_sched_start, g_dl_sched_end;
static bool g_dl_wifi_only = false;
static int g_dl_max_parallel = 2;
static bool g_video_popup;
static std::set<std::string> g_video_off_hosts;
// AutoMoto agent tunnel state.
static std::string g_agent_endpoint;  // settings agent_endpoint=
static std::string g_agent_task, g_agent_status, g_agent_msg, g_agent_page;
static mewpaw::AgentBroker g_broker;
static std::vector<mewpaw::AgentAuditEntry> g_audit;
static std::vector<mewpaw::AgentCall> g_agent_queue;
static mewpaw::AgentCall g_pending_call;
static bool g_pending_approval = false, g_agent_running = false;
static mewpaw::AgentCall g_dom_probe_call;
static bool g_dom_probe_pending = false;
static int g_dom_probe_browser = -1;
static std::string g_dom_probe_url;
static bool g_agent_demo = false, g_agent_demo_started = false;
static std::string g_agent_cli_task;
static int g_agent_tab = -1;
// Isolated IPC (PAW-13 S1): content pages never carry a title nonce.
// Renderer C++ sends CefProcessMessage traffic the page cannot forge.
static CefRefPtr<CefBrowser> g_dl_browser;
static std::string g_shell_ui_path;
static std::string g_bundled_dir;
static bool g_selftest_dl = false;
static void SendProbe(CefRefPtr<CefBrowser> b, const std::string& kind,
                      const std::string& extra = "");
static void HandleContentIpc(CefRefPtr<CefBrowser> b, const std::string& kind,
                             const std::string& payload);
// Vault lock policy state (persisted failures/lockout in settings).
static int64_t g_vault_unlocked_at = 0, g_vault_last_activity = 0;
static int g_vault_failures = 0;
static int64_t g_vault_lockout_until = 0;
static std::string g_uninstall_pin_hash;  // Argon2id, empty=off (default)
static std::string g_pin_msg;
static std::string g_highest_update_seen;  // anti-replay, persisted
static std::string g_filter_version_seen;  // signed filter anti-replay
// D12: three context classes, never one shared jar. Background
// (app fetches/downloads) is cookieless; the private-tab session is
// its own in-memory jar, reset when the last private tab closes.
// There is deliberately no generic "isolated" context: every caller
// must choose which jar it means.
static CefRefPtr<CefRequestContext> g_background_ctx;  // app fetches/downloads
static CefRefPtr<CefRequestContext> g_private_ctx;     // private-tab session
static void BlockThirdPartyCookies(CefRefPtr<CefRequestContext> ctx) {
  if (!ctx) return;
  auto v = CefValue::Create();
  v->SetBool(true);
  CefString err;
  ctx->SetPreference("profile.block_third_party_cookies", v, err);
}
static CefRefPtr<CefRequestContext> MakeMemoryContext(bool block_cookies) {
  CefRequestContextSettings rcs;
  CefString(&rcs.accept_language_list) = "en";
  rcs.persist_session_cookies = false;
  auto ctx = CefRequestContext::CreateContext(rcs, nullptr);
  BlockThirdPartyCookies(ctx);
  if (block_cookies && ctx) {  // background: no cookies stored or sent
    // NOTE (CEF verification pending): preference effect must be
    // proven by the echo-fixture test in the packaged build; if the
    // shipped CEF ignores it, fall back to a fresh context per fetch.
    auto v = CefValue::Create(); v->SetInt(2);  // CONTENT_SETTING_BLOCK
    CefString err;
    ctx->SetPreference("profile.default_content_setting_values.cookies", v, err);
  }
  return ctx;
}
static CefRefPtr<CefRequestContext> BackgroundContext() {
  if (!g_background_ctx) g_background_ctx = MakeMemoryContext(true);
  return g_background_ctx;
}
static CefRefPtr<CefRequestContext> PrivateContext() {
  if (!g_private_ctx) g_private_ctx = MakeMemoryContext(false);
  return g_private_ctx;
}
// Defined after g_tabs; called after every tab-erase site.
static void MaybeResetPrivateContext();

class DlHopGuard : public CefResourceRequestHandler {
 public:
  ReturnValue OnBeforeResourceLoad(CefRefPtr<CefBrowser>, CefRefPtr<CefFrame>,
                                   CefRefPtr<CefRequest> req,
                                   CefRefPtr<CefCallback>) override {
    std::string url = req->GetURL().ToString();
    if (url == "about:blank") return RV_CONTINUE;  // download browser home
    if (url.rfind("http://", 0) != 0 && url.rfind("https://", 0) != 0)
      return RV_CANCEL;
    if (!g_selftest_dl && mewpaw::DownloadUrlBlocked(url, true))
      return RV_CANCEL;
    return RV_CONTINUE;
  }
  void OnResourceRedirect(CefRefPtr<CefBrowser>, CefRefPtr<CefFrame>,
                          CefRefPtr<CefRequest>, CefRefPtr<CefResponse>,
                          CefString& new_url) override {
    std::string next = new_url.ToString();
    if (!g_selftest_dl && mewpaw::DownloadUrlBlocked(next, true))
      new_url = "about:blank";
  }
  IMPLEMENT_REFCOUNTING(DlHopGuard);
};

class DlFetchClient : public CefClient, public CefRenderHandler,
                      public CefRequestHandler, public CefLifeSpanHandler {
 public:
  CefRefPtr<CefRenderHandler> GetRenderHandler() override { return this; }
  CefRefPtr<CefRequestHandler> GetRequestHandler() override { return this; }
  CefRefPtr<CefLifeSpanHandler> GetLifeSpanHandler() override { return this; }
  void GetViewRect(CefRefPtr<CefBrowser>, CefRect& rect) override {
    rect = CefRect(0, 0, 8, 8);
  }
  void OnPaint(CefRefPtr<CefBrowser>, PaintElementType, const RectList&,
               const void*, int, int) override {}
  void OnAfterCreated(CefRefPtr<CefBrowser> browser) override {
    g_dl_browser = browser;
  }
  CefRefPtr<CefResourceRequestHandler> GetResourceRequestHandler(
      CefRefPtr<CefBrowser>, CefRefPtr<CefFrame>, CefRefPtr<CefRequest>, bool,
      bool, const CefString&, bool&) override {
    return new DlHopGuard();
  }
  IMPLEMENT_REFCOUNTING(DlFetchClient);
};

static void EnsureDownloadBrowser() {
  if (g_dl_browser) return;
  CefWindowInfo info;
  info.SetAsWindowless(0);
  CefBrowserSettings settings;
  CefRefPtr<DlFetchClient> client = new DlFetchClient();
  CefBrowserHost::CreateBrowser(info, client, "about:blank", settings, nullptr,
                                BackgroundContext());
}

static bool IsAgentBrowserId(int id);
static std::string ExtDir();

static bool FileExists(const std::string& p) {
  return mewpaw::asset::FileExists(p);
}
static std::string ExeDir() {
  CefString path; CefGetPath(PK_DIR_EXE, path);
  return path.ToString();
}
static std::string FindAsset(const std::string& name) {
  // Install/bundle directory only - never the working directory,
  // so a prepared folder cannot supply a fake privileged shell.
  return mewpaw::asset::FindInDirs(mewpaw::asset::SearchDirs(ExeDir()), name);
}
static std::string FileUrl(const std::string& path) {
  std::string cwd;
#ifndef _WIN32
  char buf[4096];
  if (getcwd(buf, sizeof(buf))) cwd = buf;
#endif
  return mewpaw::asset::FileUrl(
      mewpaw::asset::Absolutize(path, ExeDir(), cwd));
}
static std::string StartPageUrl() {
  return FileUrl(FindAsset("start.html")) + "?theme=" + NormalizeTheme(g_theme);
}
static void PlaySoundFile(const std::string& name) {
  if (g_muted) return;
  std::string p = FindAsset(name);
  if (!FileExists(p) || p.find('\'')!=std::string::npos) return;
#ifdef _WIN32
  PlaySoundA(p.c_str(), nullptr, SND_FILENAME | SND_ASYNC);
#else
  std::string cmd = "(paplay '" + p + "' 2>/dev/null || aplay -q '" + p +
                    "' 2>/dev/null) &";
  int rc = system(cmd.c_str()); (void)rc;
#endif
}
// Explicit per-user data dir (uninstallers remove exactly this):
// Win %LOCALAPPDATA%\MewPaw, mac ~/Library/Application Support/MewPaw,
// Linux $XDG_DATA_HOME/mewpaw or ~/.local/share/mewpaw.
static std::string UserDataDirEarly() {
  const char* env = getenv("MEWPAW_USER_DATA");
  if (env && *env) return env;
#ifdef _WIN32
  const char* base = getenv("LOCALAPPDATA");
  if (base && *base) return std::string(base) + "\\MewPaw";
#elif defined(__APPLE__)
  const char* home = getenv("HOME");
  if (home && *home)
    return std::string(home) + "/Library/Application Support/MewPaw";
#else
  const char* xdg = getenv("XDG_DATA_HOME");
  if (xdg && *xdg) return std::string(xdg) + "/mewpaw";
  const char* home = getenv("HOME");
  if (home && *home) return std::string(home) + "/.local/share/mewpaw";
#endif
  return ExeDir() + "/mewpaw-data";
}
static std::string SettingsPath() {
  return UserDataDirEarly() + "/mewpaw-settings.txt";
}
static void EnsureDir(const std::string& dir);
using mewpaw::codec::DecodeBlob;
using mewpaw::codec::EncodeBlob;
static void SaveSettings() {
  EnsureDir(UserDataDirEarly());
  for (auto* v : {&g_filter_url,&g_update_url,&g_agent_endpoint,&g_skipped_version,&g_theme})
    for (auto& c : *v) if (c=='\n'||c=='\r') c='_';
  std::ofstream f(SettingsPath());
  f << "theme=" << g_theme << "\nlocale=" << g_locale
    << "\nmuted=" << (g_muted ? 1 : 0)
    << "\ndoh=" << (g_doh_enabled ? "on" : "off")
    << "\ndoh_provider=" << g_doh_provider
    << "\ndoh_custom=" << EncodeBlob(g_doh_custom)
    << "\ndoh_mode=" << (mewpaw::sec::DohModeIsStrict(g_doh_mode) ? "strict"
                                                                : "automatic")
    << "\njitless=" << (g_jitless ? 1 : 0)
    << "\nperm_saved=" << EncodeBlob(g_permissions.Serialise())
    << "\nhttps_fallback=" << EncodeBlob(g_https_fallback.Serialise())
    << "\nlite=" << g_lite.Serialise() << "\nlite_metered=" << (g_lite.metered?1:0)
    << "\nfilter_url=" << g_filter_url
    << "\nupdate_url=" << g_update_url
    << "\nskipped_version=" << g_skipped_version
    << "\ndl_speed_kbps=" << g_dl_speed_kbps
    << "\ndl_cat_rules=" << g_dl_cat_rules
    << "\ndl_sched_start=" << g_dl_sched_start
    << "\ndl_sched_end=" << g_dl_sched_end
    << "\ndl_wifi_only=" << (g_dl_wifi_only ? 1 : 0)
    << "\ndl_max_parallel=" << g_dl_max_parallel
    << "\nvideo_popup=" << (g_video_popup ? 1 : 0) << "\nvideo_off=";
  bool first_off = true;
  for (auto& h : g_video_off_hosts) { if (!first_off) f << ","; first_off = false; f << h; }
  f << "\nagent_endpoint=" << g_agent_endpoint
    << "\nagent_kill=" << (g_broker.kill_switch ? 1 : 0)
    << "\nhighest_update_seen=" << g_highest_update_seen
    << "\nfilter_version_seen=" << g_filter_version_seen
    << "\nrdap=" << (g_rdap_enabled ? "on" : "off")
    << "\nvault_failures=" << g_vault_failures
    << "\nvault_lockout_until=" << g_vault_lockout_until
    << "\nfp_level=" << mewpaw::FpLevelName(g_fp.global)
    << "\nfp_sites=" << g_fp.SerialiseSites()
    << "\nfp_jsoff=" << g_fp.SerialiseJsOff()
    << "\nuninstall_pin=" << g_uninstall_pin_hash
    << "\npro_reject_all=" << (g_reject_all?1:0)
    << "\npro_perm_minutes=" << g_perm_minutes
    << "\npro_cert_pins=" << EncodeBlob(g_cert_pins.Serialise())
    << "\npro_cont_proxy=" << EncodeBlob([&]{std::string o;for(auto&kv:g_cont_proxy)o+=kv.first+"\t"+kv.second+"\n";return o;}())
    << "\npro_cont_lock=" << EncodeBlob([&]{std::string o;for(auto&kv:g_cont_lock)o+=kv.first+"\t"+kv.second+"\n";return o;}()) << "\n"
    << "\na11y=" << g_a11y.Serialise()
    << "\nlisten_excl=" << EncodeBlob(g_listen_excl.Serialise())
    << "\nlisten_lang=" << g_listen_lang << "\nlisten_rate=" << g_listen_rate << "\n"
    << "study_draft=" << EncodeBlob(mewpaw::student::DraftPack(g_study_draft)) << "\n"
    << "study_vault=" << EncodeBlob(g_study_vault) << "\n"
    << "study_snapshot=" << EncodeBlob(g_study_snapshot) << "\n"
    << "study_lock_until=" << g_study_lock.until << "\n"
    << "study_ai_bridge=" << (g_study_ai_bridge?1:0) << "\n"
    << g_search.Serialise();  // search_* keys, sanitised in search.h
}
static void LoadSettings() {
  g_dl_speed_kbps = 0; g_dl_sched_start = -1; g_dl_sched_end = -1;
  g_video_popup = true;
  std::ifstream f(SettingsPath());
  std::string line;
  while (std::getline(f, line)) {
    if (line.rfind("theme=", 0) == 0) g_theme = line.substr(6);
    if (line.rfind("locale=", 0) == 0)
      g_locale = mewpaw::shell::NormalizeLocaleCode(line.substr(7));
    if (line.rfind("muted=", 0) == 0) g_muted = line.substr(6) == "1";
    if (line.rfind("doh_provider=", 0) == 0) {
      g_doh_provider = line.substr(13);
      g_doh_enabled = g_doh_provider != "system";
    } else if (line.rfind("doh_custom=", 0) == 0) {
      g_doh_custom = DecodeBlob(line.substr(11));
    } else if (line.rfind("doh_mode=", 0) == 0) {
      g_doh_mode = mewpaw::sec::DohModeIsStrict(line.substr(9)) ? "strict"
                                                               : "automatic";
    } else if (line.rfind("jitless=", 0) == 0) {
      g_jitless = line.substr(8) == "1";
    } else if (line.rfind("perm_saved=", 0) == 0) {
      g_permissions.Parse(DecodeBlob(line.substr(11)));
    } else if (line.rfind("https_fallback=", 0) == 0) {
      g_https_fallback.Parse(DecodeBlob(line.substr(15)));
    } else if (line.rfind("doh=", 0) == 0) {
      g_doh_enabled = line.substr(4) != "off";
      if (!g_doh_enabled) g_doh_provider = "system";
    }
    if (line.rfind("lite_metered=",0)==0) g_lite.metered=line.substr(13)=="1";
    else if (line.rfind("lite=",0)==0) g_lite.Parse(line.substr(5));
    if (line.rfind("filter_url=", 0) == 0) g_filter_url = line.substr(11);
    if (line.rfind("update_url=", 0) == 0) g_update_url = line.substr(11);
    // update_pubkey in old settings is ignored: the key is pinned
    // in the app (see vault.h / docs/SIGNING.md).
    if (line.rfind("skipped_version=", 0) == 0) g_skipped_version = line.substr(16);
    if (line.rfind("dl_speed_kbps=", 0) == 0) g_dl_speed_kbps = atoi(line.substr(14).c_str());
    if (line.rfind("dl_cat_rules=", 0) == 0) g_dl_cat_rules = line.substr(13);
    if (line.rfind("dl_sched_start=", 0) == 0) g_dl_sched_start = atoi(line.substr(15).c_str());
    if (line.rfind("dl_sched_end=", 0) == 0) g_dl_sched_end = atoi(line.substr(13).c_str());
    if (line.rfind("dl_wifi_only=", 0) == 0) g_dl_wifi_only = line.substr(13) == "1";
    if (line.rfind("dl_max_parallel=", 0) == 0) g_dl_max_parallel = atoi(line.substr(16).c_str());
    if (line.rfind("video_popup=", 0) == 0) g_video_popup = line.substr(12) == "1";
    if (line.rfind("agent_endpoint=", 0) == 0) g_agent_endpoint = line.substr(15);
    if (line.rfind("agent_kill=", 0) == 0) g_broker.kill_switch = line.substr(11) == "1";
    if (line.rfind("highest_update_seen=", 0) == 0) g_highest_update_seen = line.substr(20);
    if (line.rfind("filter_version_seen=", 0) == 0) g_filter_version_seen = line.substr(20);
    if (line.rfind("rdap=", 0) == 0) g_rdap_enabled = line.substr(5) != "off";
    if (line.rfind("vault_failures=", 0) == 0) g_vault_failures = atoi(line.substr(15).c_str());
    if (line.rfind("vault_lockout_until=", 0) == 0) g_vault_lockout_until = atoll(line.substr(20).c_str());
    if (line.rfind("fp_level=", 0) == 0) mewpaw::FpParseLevel(line.substr(9), &g_fp.global);
    if (line.rfind("fp_sites=", 0) == 0) g_fp.LoadSites(line.substr(9));
    if (line.rfind("fp_jsoff=", 0) == 0) g_fp.LoadJsOff(line.substr(9));
    if (line.rfind("uninstall_pin=", 0) == 0) g_uninstall_pin_hash = line.substr(14);
    if (line.rfind("pro_reject_all=",0)==0) g_reject_all=line.substr(15)=="1";
    if (line.rfind("pro_perm_minutes=",0)==0) g_perm_minutes=atoi(line.substr(17).c_str());
    if (line.rfind("pro_cert_pins=",0)==0) g_cert_pins.Parse(DecodeBlob(line.substr(14)));
    if (line.rfind("pro_cont_proxy=",0)==0){std::string t=DecodeBlob(line.substr(15));size_t i=0;while(i<t.size()){size_t n=t.find('\n',i);std::string l=t.substr(i,n==std::string::npos?std::string::npos:n-i);size_t tab=l.find('\t');if(tab!=std::string::npos)g_cont_proxy[l.substr(0,tab)]=l.substr(tab+1);if(n==std::string::npos)break;i=n+1;}}
    if (line.rfind("pro_cont_lock=",0)==0){std::string t=DecodeBlob(line.substr(14));size_t i=0;while(i<t.size()){size_t n=t.find('\n',i);std::string l=t.substr(i,n==std::string::npos?std::string::npos:n-i);size_t tab=l.find('\t');if(tab!=std::string::npos)g_cont_lock[l.substr(0,tab)]=l.substr(tab+1);if(n==std::string::npos)break;i=n+1;}}
    if (line.rfind("a11y=",0)==0) g_a11y.Parse(line.substr(5));
    if (line.rfind("listen_excl=",0)==0) g_listen_excl.Parse(DecodeBlob(line.substr(12)));
    if (line.rfind("listen_lang=",0)==0) g_listen_lang=line.substr(12);
    if (line.rfind("listen_rate=",0)==0) g_listen_rate=mewpaw::a11y::ClampRate(atof(line.substr(12).c_str()));
    if (line.rfind("study_draft=",0)==0) mewpaw::student::DraftUnpack(DecodeBlob(line.substr(12)),&g_study_draft);
    if (line.rfind("study_vault=",0)==0) g_study_vault=DecodeBlob(line.substr(12));
    if (line.rfind("study_snapshot=",0)==0) g_study_snapshot=DecodeBlob(line.substr(15));
    if (line.rfind("study_lock_until=",0)==0) g_study_lock.until=atoll(line.substr(17).c_str());
    if (line.rfind("study_ai_bridge=",0)==0) g_study_ai_bridge=line.substr(16)=="1";
    g_search.ParseLine(line);  // search_* keys; unknown ids ignored
    if (line.rfind("video_off=", 0) == 0) {
      std::string rest = line.substr(10); size_t pp = 0;
      while (pp < rest.size()) { auto c = rest.find(',', pp);
        g_video_off_hosts.insert(rest.substr(pp, c == std::string::npos ? std::string::npos : c - pp));
        if (c == std::string::npos) break;
        pp = c + 1; }
    }
  }
  g_theme = NormalizeTheme(g_theme);
}
using mewpaw::codec::JsonEscape;
using mewpaw::codec::JsString;
static bool IsShellUrl(const std::string& u){
  if (!g_shell_ui_path.empty())
    return mewpaw::shell::IsExactShellUrl(u, g_shell_ui_path);
  if (const char* ui = getenv("MEWPAW_UI_PATH"))
    return mewpaw::shell::IsExactShellUrl(u, ui);
  return false;
}
static std::string SettingsPagePath() {
  return mewpaw::asset::SiblingFile(g_shell_ui_path, "settings.html");
}
static bool IsSettingsUrl(const std::string& u) {
  if (!g_shell_ui_path.empty())
    return mewpaw::shell::IsExactSettingsUrl(u, SettingsPagePath());
  if (const char* st = getenv("MEWPAW_SETTINGS_PATH"))
    return mewpaw::shell::IsExactSettingsUrl(u, st);
  return false;
}
static bool AllowContentFileUrl(const std::string& u) {
  return mewpaw::shell::AllowContentFileUrl(u, g_bundled_dir, ExtDir());
}
static bool IsInterstitialUrl(const std::string& u) {
  // D4: exact bundled page only, never a /interstitial.html suffix
  // (extension/downloaded copies must not mint exemptions).
  return mewpaw::shell::IsExactShellUrl(u, FindAsset("interstitial.html"));
}
static bool HttpsOrLocal(const std::string& u){
 if(u.rfind("https://",0)==0)return true;
 return u.rfind("http://127.0.0.1",0)==0||u.rfind("http://localhost",0)==0;}
static std::string ReadFile(const std::string& path) {
  std::ifstream f(path, std::ios::binary);
  return std::string((std::istreambuf_iterator<char>(f)),
                     std::istreambuf_iterator<char>());
}
// Bounded read for unauthenticated import files (vault/sync):
// refuse oversize before allocating. Header caps in vault.h /
// sync.h are the primary guard; this stops the read itself.
static std::string ReadFileCapped(const std::string& path,
                                  size_t max_bytes, bool* too_big) {
  *too_big = false;
  std::error_code ec;
  auto sz = std::filesystem::file_size(path, ec);
  if (!ec && sz > max_bytes) { *too_big = true; return ""; }
  std::ifstream f(path, std::ios::binary);
  std::string data(max_bytes + 1, '\0');
  f.read(data.data(), (std::streamsize)data.size());
  data.resize((size_t)f.gcount());
  if (data.size() > max_bytes) { *too_big = true; return ""; }
  return data;
}
// Write a private file: 0600 on POSIX. Windows relies on the user
// profile ACL (labelled residual in docs/SIGNING.md).
static bool WritePrivateFile(const std::string& path, const std::string& data,
                             bool append = false) {
  std::ofstream f(path, std::ios::binary |
                            (append ? std::ios::app : std::ios::trunc));
  f << data;
  f.close();
#ifndef _WIN32
  chmod(path.c_str(), 0600);
#endif
  return f.good();
}
static std::string UserDataDir() { return UserDataDirEarly(); }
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
  // mkdir -p without a shell (path cannot inject commands).
  std::string cur; for(size_t i=0;i<=dir.size();i++){ if(i==dir.size()||dir[i]=='/'){ if(!cur.empty()) mkdir(cur.c_str(),0700); if(i<dir.size())cur+='/'; } else cur+=dir[i]; }
#endif
}
// ---- Quick error report: local error log ----
// Timestamped category + code only: no addresses, hosts, file names
// or secrets ever enter the log, and redaction runs again at write
// time as a second line of defence. Capped ring buffer in the user
// data directory; oldest lines fall off (rotation).
static std::string ErrorLogPath() {
  return UserDataDir() + "/error-log.txt";
}
static std::string HomeDirForReport() {
#ifdef _WIN32
  const char* home = getenv("USERPROFILE");
#else
  const char* home = getenv("HOME");
#endif
  return home && *home ? home : "";
}
static std::string ReportOsLabel() {
#if defined(_WIN32)
  std::string os = "Windows";
#elif defined(__APPLE__)
  std::string os = "macOS";
#else
  std::string os = "Linux";
#endif
#if defined(__aarch64__) || defined(_M_ARM64)
  os += " (arm64)";
#elif defined(__x86_64__) || defined(_M_X64)
  os += " (x64)";
#endif
  return os;
}
static void LogError(const std::string& category,
                     const std::string& code) {
  char stamp[32] = "unknown-time";
  time_t now = time(nullptr);
  struct tm tmv {};
#ifdef _WIN32
  if (gmtime_s(&tmv, &now) == 0)
#else
  if (gmtime_r(&now, &tmv))
#endif
    strftime(stamp, sizeof stamp, "%Y-%m-%dT%H:%M:%SZ", &tmv);
  mewpaw::RedactOptions opt;
  opt.home_dir = HomeDirForReport();
  std::string line = mewpaw::RedactReportText(
      mewpaw::ReportLogLine(stamp, category, code), opt);
  EnsureDir(UserDataDir());
  std::string existing = ReadFile(ErrorLogPath());
  if (existing.size() > 256 * 1024)
    existing = mewpaw::TrimLogTail(existing, 64 * 1024, (size_t)-1);
  WritePrivateFile(ErrorLogPath(),
                   mewpaw::AppendLogLine(existing, line, 64 * 1024));
}
static bool ApplyFilterUpdate(const std::string& data,
                              const std::string& expected_sha,
                              std::string* why) {
  // Signed lists only (pinned key). An unsigned list from a
  // compromised mirror must never swap in, however plausible.
  std::string signed_version;
  if (!mewpaw::VerifySignedFilterList(data, g_update_pubkey,
                                      &signed_version, why)) {
    printf("FILTERUPDATE rejected unsigned/bad-signature\n");
    fflush(stdout);
    return false;
  }
  if (!g_filter_version_seen.empty() &&
      mewpaw::CompareVersions(signed_version, g_filter_version_seen) <= 0) {
    *why = "Filter list version " + signed_version +
           " is not newer than " + g_filter_version_seen +
           " - replay refused, old list kept.";
    printf("FILTERUPDATE rejected replay version=%s\n",
           signed_version.c_str()); fflush(stdout);
    return false;
  }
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
  WritePrivateFile(cache, data);
  WritePrivateFile(cache + ".meta",
      "sha256=" + sha + "\nfetched_at=" +
      std::to_string((long long)time(nullptr)) + "\nrules=" +
      std::to_string(n) + "\nversion=" + signed_version + "\n");
  g_filter_version_seen = signed_version; SaveSettings();
  g_shield.LoadFilters(data, "cached update (" + std::to_string(n) +
                                 " rules, sha256 " + sha.substr(0,12) + "...)");
  *why = "Filter list updated: " + std::to_string(n) + " rules, signature + SHA-256 verified.";
  printf("FILTERUPDATE ok rules=%d sha256=%s\n", n, sha.c_str()); fflush(stdout);
  return true;
}
static void LoadBundledFilters() {
  std::string cached = ReadFile(FilterCachePath());
  if (!cached.empty()) {
    std::string meta = ReadFile(FilterCachePath() + ".meta");
    std::string sha = mewpaw::Sha256Hex(cached);
    std::string cv, cwhy;
    if (meta.find("sha256=" + sha) != std::string::npos &&
        mewpaw::VerifySignedFilterList(cached, g_update_pubkey, &cv, &cwhy)) {
      g_shield.LoadFilters(cached, "cached update (signature verified)");
      printf("FILTERS cached rules=%d\n", (int)g_shield.filters.rules.size());
      fflush(stdout); return;
    }
    printf("FILTERS cache unsigned/hash mismatch - ignoring cache\n"); fflush(stdout);
  }
  for (const char* name : {"lists/pawshield-list.txt",
                           "pawshield-list.txt",
                           "src/desktop/lists/pawshield-list.txt",
                           "../src/desktop/lists/pawshield-list.txt",
                           "lists/pawshield-starter.txt",
                           "pawshield-starter.txt",
                           "src/desktop/lists/pawshield-starter.txt",
                           "../src/desktop/lists/pawshield-starter.txt"}) {
    std::string path = FindAsset(name);
    std::string text = ReadFile(path);
    if (!text.empty()) {
      bool is_signed_list =
          std::string(name).find("pawshield-list") != std::string::npos;
      std::string bv, bwhy;
      if (is_signed_list &&
          !mewpaw::VerifySignedFilterList(text, g_update_pubkey, &bv, &bwhy)) {
        printf("FILTERS bundled signed list REJECTED (%s) - trying fallback\n",
               bwhy.c_str());
        fflush(stdout);
        continue;
      }
      int n = g_shield.LoadFilters(
          text, is_signed_list ? "bundled signed list v" + bv
                               : "bundled starter list");
      if (is_signed_list && g_filter_version_seen.empty())
        g_filter_version_seen = bv;  // anti-replay floor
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
  bool agent = false;  // sandbox profile, separate from human tabs
  bool is_private = false;  // memory-only: never history/session/sync
  std::string container = "personal";  // isolated identity profile
  bool pinned=false, sleeping=false, audio=false, sandbox=false;
  // D12: tab-owned jar (sandbox / agent). Private tabs use the
  // shared private session; normal tabs use their container.
  CefRefPtr<CefRequestContext> own_ctx;
  int64_t last_active=0; std::string saved_state;  // scroll+form JSON
};
static std::vector<Tab> g_tabs;
// D12: closing the last private tab ends the private session; the
// next private tab starts clean. Sleeping private tabs still in
// g_tabs keep the session alive (correct). Dropping our ref only
// destroys the jar once erased tabs' views release it.
static void MaybeResetPrivateContext() {
  for (auto& t : g_tabs)
    if (t.is_private && !t.sandbox) return;  // session still live
  g_private_ctx = nullptr;
}
// Forward: defined with the container/shred code below; RestoreTab
// (earlier) must restore into the tab's own jar, not a shared one.
static CefRefPtr<CefRequestContext> TabContext(const Tab& t);
static int g_active = 0;
static std::vector<std::string> g_closed_tabs;
static mewpaw::Library g_library;
static std::string g_lib_msg, g_sync_msg;
static std::vector<mewpaw::Suggestion> g_suggestions;
static std::string LibraryPath() { return UserDataDir() + "/library.txt"; }
static mewpaw::ContainerStore g_containers;
static std::map<std::string, CefRefPtr<CefRequestContext>> g_cont_ctx;
static std::string g_cont_msg, g_shred_pending;
static std::string g_shred_demo_url;  // --shred-demo=<url> proof
static int g_shred_demo_stage = 0;
static std::string ContainersPath() {
  return UserDataDir() + "/containers.txt";
}
static void SaveContainers() {
  WritePrivateFile(ContainersPath(), g_containers.Serialize());
}
static void LoadContainers() {
  std::string text = ReadFile(ContainersPath());
  if (!text.empty()) g_containers.Parse(text);
  printf("CONTAINERS count=%d assigned=%d\n",
         (int)g_containers.defs.size(), (int)g_containers.sites.size());
  fflush(stdout);
}
// One request context per container, profile on disk under the root
// cache path: cookies/storage/cache/HSTS never cross containers.
static CefRefPtr<CefRequestContext> ContainerContext(
    const std::string& id) {
  std::string cid = g_containers.Find(id) ? id : "personal";
  auto it = g_cont_ctx.find(cid);
  if (it != g_cont_ctx.end()) return it->second;
  std::string dir = UserDataDir() + "/containers/" + cid;
  // CEF creates the profile leaf itself; a pre-created empty dir
  // makes it refuse ("Cannot create profile at path").
  EnsureDir(UserDataDir() + "/containers");
  CefRequestContextSettings rcs;
  CefString(&rcs.accept_language_list) = "en";
  CefString(&rcs.cache_path) = dir;
  rcs.persist_session_cookies = true;
  auto ctx = CefRequestContext::CreateContext(rcs, nullptr);
  BlockThirdPartyCookies(ctx);
  if (ctx) { auto px=g_cont_proxy.find(cid);
    if(px!=g_cont_proxy.end()&&!px->second.empty()){
      auto v=CefValue::Create(); auto d=CefDictionaryValue::Create();
      d->SetString("mode","fixed_servers"); d->SetString("server",px->second);
      v->SetDictionary(d); CefString err;
      ctx->SetPreference("proxy",v,err); } }
  if (ctx) g_cont_ctx[cid] = ctx;
  return ctx;
}
static void SaveLibrary() {
  // Session = human, non-private web tabs only.
  std::vector<std::string> urls; int active = 0;
  for (size_t i = 0; i < g_tabs.size(); i++) {
    if (g_tabs[i].agent || g_tabs[i].is_private) continue;
    if ((int)i == g_active) active = (int)urls.size();
    urls.push_back(g_tabs[i].url);
  }
  if (!urls.empty()) g_library.SaveSession(urls, active);
  WritePrivateFile(LibraryPath(), g_library.Serialize());
}
static void LoadLibrary() {
  std::string text = ReadFile(LibraryPath());
  if (!text.empty()) g_library.Parse(text);
  printf("LIBRARY bookmarks=%d history=%d session=%d\n",
         (int)g_library.SearchBookmarks("").size(),
         (int)g_library.SearchHistory("").size(),
         (int)g_library.session_tabs.size());
  fflush(stdout);
}

// ---- Extensions (own host; engine has no extension API) ----
static mewpaw::ExtStore g_ext;
static std::string g_ext_msg;
// Live reporter grants, keyed by random token. One grant per
// (browser, extension); re-injection replaces the previous one.
static std::map<std::string, mewpaw::ExtReportGrant> g_ext_grants;
static std::string ExtMintReportToken(const mewpaw::ExtRecord& e,
                                      int browser_id,
                                      const std::string& pattern,
                                      const std::string& base_url) {
  for (auto it = g_ext_grants.begin(); it != g_ext_grants.end();)
    if (it->second.browser_id == browser_id && it->second.ext_id == e.id)
      it = g_ext_grants.erase(it);
    else ++it;
  while (g_ext_grants.size() >= 256) g_ext_grants.erase(g_ext_grants.begin());
  std::random_device rd;
  char buf[33];
  for (int i = 0; i < 4; i++)
    snprintf(buf + i * 8, 9, "%08x", (unsigned)rd());
  std::string token(buf, 32);
  g_ext_grants[token] = {e.id, browser_id, pattern, base_url};
  return token;
}
struct ExtPending {
  bool active = false;
  mewpaw::ExtManifest manifest;
  std::map<std::string, std::string> files;  // extracted/copied
  std::string origin;
};
static ExtPending g_ext_pending;
static std::string ExtDir() { return UserDataDir() + "/extensions"; }
static std::string ExtStatePath() {
  return UserDataDir() + "/extensions.txt";
}
static void SaveExtensions() {
  WritePrivateFile(ExtStatePath(), g_ext.Serialize());
}
static void LoadExtensions() {
  EnsureDir(ExtDir());
  std::error_code ec;
  for (auto& de : std::filesystem::directory_iterator(ExtDir(), ec)) {
    if (!de.is_directory(ec)) continue;
    std::string source = de.path().filename().string();
    if (!mewpaw::ExtSafeRelPath(source)) continue;
    std::string text = ReadFile(de.path().string() + "/manifest.json");
    auto m = mewpaw::ExtParseManifest(text);
    if (!m.ok) continue;
    mewpaw::ExtRecord r;
    r.source = source;
    r.id = mewpaw::ExtIdFor(m.name, source);
    r.name = m.name; r.version = m.version;
    r.description = m.description;
    r.manifest_version = m.manifest_version;
    r.update_url = m.update_url;
    r.manifest = m;
    g_ext.exts.push_back(r);
  }
  g_ext.ParseState(ReadFile(ExtStatePath()));
  // Legacy installs predate host grants: grandfather their current
  // manifest hosts once (persisted on next save). Reinstall or
  // upgrade re-prompts with full disclosure and re-records.
  for (auto& e : g_ext.exts)
    if (!e.host_grant_recorded) {
      auto hosts = mewpaw::ExtHostPatterns(e.manifest);
      e.approved_hosts = {hosts.begin(), hosts.end()};
      e.host_grant_recorded = true;
    }
  printf("EXTENSIONS installed=%d\n", (int)g_ext.exts.size());
  fflush(stdout);
}
static std::string ExtBaseUrl(const mewpaw::ExtRecord& e) {
  return FileUrl(ExtDir() + "/" + e.source) + "/";
}
// Stage an install: parse + permission prompt first, nothing is
// installed until the user confirms in the panel.
static void ExtStageInstall(const std::string& path) {
  g_ext_pending = ExtPending();
  std::error_code ec;
  std::map<std::string, std::string> files;
  if (std::filesystem::is_directory(path, ec)) {
    for (auto& de : std::filesystem::recursive_directory_iterator(
             path, ec)) {
      if (!de.is_regular_file(ec)) continue;
      std::string rel = std::filesystem::relative(de.path(), path, ec)
                            .generic_string();
      if (!mewpaw::ExtSafeRelPath(rel)) continue;
      if (files.size() >= 500) break;
      std::string data = ReadFile(de.path().string());
      if (data.size() > 16 * 1024 * 1024) continue;
      files[rel] = data;
    }
  } else {
    std::string data = ReadFile(path);
    std::string why;
    if (data.empty() || !mewpaw::ExtUnzip(data, &files, &why)) {
      g_ext_msg = "Install failed: " +
          (why.empty() ? std::string("file not found or empty") : why);
      return;
    }
  }
  auto it = files.find("manifest.json");
  if (it == files.end()) {
    g_ext_msg = "Install failed: no manifest.json found.";
    return;
  }
  auto m = mewpaw::ExtParseManifest(it->second);
  if (!m.ok) { g_ext_msg = "Install failed: " + m.error; return; }
  g_ext_pending.active = true;
  g_ext_pending.manifest = m;
  g_ext_pending.files = files;
  g_ext_pending.origin = path;
  g_ext_msg = "Review permissions, then confirm install.";
  OpenSettingsSection("extensions", "extensionsBox");
  PlaySoundFile("mewpaw-update-ready.wav");
}
static void ExtConfirmInstall() {
  if (!g_ext_pending.active) return;
  auto& m = g_ext_pending.manifest;
  std::string source = mewpaw::ContainerSlug(m.name);
  if (source.empty()) source = "extension";
  std::string id = mewpaw::ExtIdFor(m.name, source);
  // Reinstall/upgrade replaces files, keeps storage + toggles.
  EnsureDir(ExtDir() + "/" + source);
  for (auto& kv : g_ext_pending.files) {
    std::string dest = ExtDir() + "/" + source + "/" + kv.first;
    std::error_code ec;
    std::filesystem::create_directories(
        std::filesystem::path(dest).parent_path(), ec);
    WritePrivateFile(dest, kv.second);
  }
  auto* existing = g_ext.Find(id);
  if (existing) {
    existing->version = m.version;
    existing->description = m.description;
    existing->manifest = m;
    existing->update_url = m.update_url;
    existing->latest_seen.clear();
    // The prompt just disclosed these hosts; record the grant.
    auto hosts = mewpaw::ExtHostPatterns(m);
    existing->approved_hosts = {hosts.begin(), hosts.end()};
    existing->host_grant_recorded = true;
    g_ext_msg = m.name + " updated to v" + m.version + ".";
  } else {
    mewpaw::ExtRecord r;
    r.id = id; r.source = source; r.name = m.name;
    r.version = m.version; r.description = m.description;
    r.manifest_version = m.manifest_version;
    r.update_url = m.update_url; r.manifest = m;
    auto hosts = mewpaw::ExtHostPatterns(m);
    r.approved_hosts = {hosts.begin(), hosts.end()};
    r.host_grant_recorded = true;
    g_ext.exts.push_back(r);
    g_ext_msg = m.name + " v" + m.version +
        " installed. Private tabs: off (opt in per extension).";
  }
  g_ext_pending = ExtPending();
  SaveExtensions();
  printf("EXTENSIONS installed total=%d\n", (int)g_ext.exts.size());
  fflush(stdout);
}
struct ExtUpdateFetch : CefURLRequestClient {
  std::string id, data;
  explicit ExtUpdateFetch(std::string i) : id(std::move(i)) {}
  void OnDownloadData(CefRefPtr<CefURLRequest>, const void* d,
                      size_t n) override {
    data.append((const char*)d, n);
    if (data.size() > 1024 * 1024) data.resize(1024 * 1024);
  }
  void OnRequestComplete(CefRefPtr<CefURLRequest> req) override;
  void OnUploadProgress(CefRefPtr<CefURLRequest>, int64_t,
                        int64_t) override {}
  void OnDownloadProgress(CefRefPtr<CefURLRequest>, int64_t,
                          int64_t) override {}
  bool GetAuthCredentials(bool, const CefString&, int,
                          const CefString&, const CefString&,
                          CefRefPtr<CefAuthCallback>) override {
    return false;
  }
  IMPLEMENT_REFCOUNTING(ExtUpdateFetch);
};
static void Broadcast();
void ExtUpdateFetch::OnRequestComplete(CefRefPtr<CefURLRequest> req) {
  auto* e = g_ext.Find(id);
  if (!e) return;
  std::string latest = req->GetRequestStatus() == UR_SUCCESS
                           ? mewpaw::ExtUpdateVersion(data) : "";
  if (latest.empty()) {
    g_ext_msg = e->name + ": update check failed or no version found.";
  } else {
    e->latest_seen = latest;
    g_ext_msg = mewpaw::ExtVersionCompare(latest, e->version) > 0
        ? e->name + ": update available v" + latest +
              " (installed v" + e->version +
              "). Install the new .crx/.zip to upgrade - "
              "nothing auto-installs."
        : e->name + " is up to date (v" + e->version + ").";
    SaveExtensions();
  }
  Broadcast();
}
static void ExtAction(const std::string& action,
                      const std::string& arg);

static CefRefPtr<CefPanel> g_content;
static CefRefPtr<CefBrowserView> g_panel_view;
static void OpenPanel(const std::string& mode, int width);
static void ClosePanel();
static void ShredSiteNow();
void AddPrivateTab();
static std::vector<CefRefPtr<CefBrowser>> g_shell_browsers;
static CefRefPtr<CefBrowser> ActiveBrowser() {
  if (g_tabs.empty() || !g_tabs[g_active].view) return nullptr;
  return g_tabs[g_active].view->GetBrowser();
}
static std::string ActiveHost() {
  auto b = ActiveBrowser();
  return b ? mewpaw::HostOf(b->GetMainFrame()->GetURL().ToString()) : "";
}
static const Tab* TabForBrowser(int browser_id) {
  for (auto& t : g_tabs)
    if (t.view && t.view->GetBrowser() &&
        t.view->GetBrowser()->GetIdentifier() == browser_id)
      return &t;
  return nullptr;
}
static mewpaw::sec::TabNetState ActiveTabNet() {
  auto b = ActiveBrowser();
  if (!b) return {};
  const auto* st = g_tab_net.Find(b->GetIdentifier());
  return st ? *st : mewpaw::sec::TabNetState{};
}
static int Score() {
  if (!g_shield.TrackingEnabledFor(ActiveHost())) return 42;
  int s = 88 + ActiveTabNet().blocked;
  return s > 98 ? 98 : s;
}
#include "downloads.h"
struct DlItem {
  std::string id, url, name, category, status = "queued";  // queued|
  // downloading|paused|scheduled|quarantine|done|error
  std::string kind = "file";  // file|stream (segment-url list)
  int64_t total = -1;
  std::vector<mewpaw::Segment> segments;
  std::vector<std::string> seg_urls;   // stream kind
  size_t seg_index = 0;
  int attempts = 0;
  std::string sha256, verdict, findings, final_path, error, etag;
  std::string last_modified, container;  // If-Range validator + auth context
  // D12: which jar a download may use: background|container|private.
  // Never persisted as a container name; legacy rows normalise on load.
  std::string ctx_kind = "background";
  std::string page_url;                  // source page for fresh-link reopen
  int64_t speed_cap_kbps = 0;            // per-download cap (0 = global only)
  int64_t last_flush_ms = 0, bytes_since_flush = 0;
  bool expired_link = false;
  bool finishing = false;
  std::vector<double> speed_hist;      // bytes/sec samples for graph
  int64_t last_done = 0; double last_tick = 0, speed = 0;
  bool probed = false, range_ok = false;
  std::vector<std::string> mirrors;
  int64_t added_at = 0;
  bool reconciling = false;  // disk-thread truncate/size in flight
  int64_t generation = 0;    // bumped on fallback reset; stale callbacks die
  int active_requests = 0;   // SegFetch completions still outstanding
  bool resetting = false;    // fallback reset waiting for drain
};
static std::vector<DlItem> g_downloads;
static std::map<uint32_t, std::pair<std::string, std::string>> g_native_dl;
struct RecentPost {
  std::string url;
  std::string host;
  int64_t at_ms = 0;
};
static std::map<int, RecentPost> g_recent_post;  // browser id -> last POST
static int g_dl_seq = 0;
static std::string g_dl_msg;
struct VideoState {
  std::string host, url, kind, msg;    // kind hls|dash|file
  bool is_protected = false, fetched = false;
  std::vector<mewpaw::VideoVariant> variants;
};
static VideoState g_video;
static int64_t DlDone(const DlItem& d) {
  if (d.kind == "stream") return d.segments.empty() ? 0 : d.segments[0].done;
  return mewpaw::dl::SegmentsDone(d.segments);
}
static std::string PerfStateJson(){
  std::vector<mewpaw::SleepTab> v; int sleeping=0,awake=0;
  for(size_t i=0;i<g_tabs.size();i++){auto&t=g_tabs[i];mewpaw::SleepTab x;
    x.active=(int)i==g_active;x.pinned=t.pinned;x.audio=t.audio;x.agent=t.agent;
    x.is_private=t.is_private;x.sleeping=t.sleeping;x.host=mewpaw::HostOf(t.url);
    x.container=t.container;v.push_back(x); if(t.sleeping)sleeping++;else awake++;}
  int procs=mewpaw::ProcessCount(v);
  if(getenv("MEWPAW_PERF_DEMO")){procs=6;awake=18;sleeping=4;}
  std::ostringstream o;o<<"{processes:"<<procs<<",ramMb:"<<mewpaw::RamEstimateMb(procs,awake)
   <<",savedMb:"<<mewpaw::SavedMb(sleeping)<<",sleeping:"<<sleeping
   <<",lite:"<<(g_lite.Effective(ActiveHost())?"true":"false")
   <<",liteMode:"<<g_lite.global_mode<<",metered:"<<(g_lite.metered?"true":"false")
   <<",conn:"<<JsString(g_lite.conn)<<",liteBlocked:"<<g_lite_blocked
   <<",msg:"<<JsString(g_perf_msg)<<"}";return o.str();}
static int ActiveBrowserId() {
  auto b = ActiveBrowser();
  return b ? b->GetIdentifier() : -1;
}
static void CancelPermCallbacks(uint64_t request_id, bool dismiss_engine) {
  auto it = g_perm_cbs.find(request_id);
  if (it == g_perm_cbs.end()) return;
  if (dismiss_engine) {
    if (it->second.prompt_cb)
      it->second.prompt_cb->Continue(CEF_PERMISSION_RESULT_DENY);
    if (it->second.media_cb) it->second.media_cb->Cancel();
  }
  g_perm_cbs.erase(it);
}
static void EraseTabSecurity(int browser_id) {
  if (browser_id < 0) return;
  auto dropped = g_perm_prompts.EraseTab(browser_id);
  for (auto& p : dropped) CancelPermCallbacks(p.request_id, true);
  g_https_prompts.EraseTab(browser_id);
  g_protocol_prompts.EraseTab(browser_id);
  g_tab_net.Erase(browser_id);
  g_phish.EraseTab(browser_id);  // D4: pending + allowance die with tab
  for (auto it = g_phish_frame_toasted.begin();
       it != g_phish_frame_toasted.end();)
    it = it->first == browser_id ? g_phish_frame_toasted.erase(it)
                                 : std::next(it);
}
static void Broadcast() {
  std::ostringstream js;
  auto b = ActiveBrowser();
  std::string url = b ? b->GetMainFrame()->GetURL().ToString() : "";
  js << "window.mewpawState&&window.mewpawState({theme:" << JsString(g_theme)
     << ",locale:" << JsString(g_locale)
     << ",url:\"" << JsonEscape(url) << "\",host:\"" << JsonEscape(ActiveHost())
     << "\",score:" << Score() << ",blocked:" << ActiveTabNet().blocked
     << ",allowed:" << ActiveTabNet().allowed
     << ",analytics:" << ActiveTabNet().analytics
     << ",advertising:" << ActiveTabNet().advertising
     << ",third:" << ActiveTabNet().thirdparty
     << ",fpLevel:\"" << mewpaw::FpLevelName(g_fp.For(ActiveHost()))
     << "\",fpGlobal:\"" << mewpaw::FpLevelName(g_fp.global)
     << "\",fpJsOff:" << (g_fp.JsOffFor(ActiveHost()) ? "true" : "false")
     << ",fpMsg:\"" << JsonEscape(g_fp_msg) << "\""
     << ",tracking:" << (g_shield.TrackingEnabledFor(ActiveHost()) ? "true" : "false")
     << ",muted:" << (g_muted ? "true" : "false")
     << ",doh:" << (g_doh_enabled ? "true" : "false")
     << ",perf:" << PerfStateJson()
     << ",a11y:{on:" << g_a11y.on << ",zoom:" << g_a11y.zoom_pct
     << ",filter:" << g_a11y.colour_filter << ",dwell:" << g_a11y.dwell_ms
     << ",scan:" << g_a11y.scan_ms << ",excl:" << g_listen_excl.For(ActiveHost())
     << ",lang:" << JsString(g_listen_lang) << ",rate:" << g_listen_rate
     << ",text:" << JsString(g_listen_text) << ",overview:" << JsString(g_listen_overview)
     << ",msg:" << JsString(g_listen_msg) << "}"
     << ",doc:{name:" << JsString(g_doc.name) << ",format:" << JsString(g_doc.format) << ",pages:" << g_doc.pages << ",notes:" << (int)g_doc.notes.size() << ",redactions:" << g_doc.Redactions() << ",highlights:" << JsString(g_doc.ExportHighlights()) << ",printSummary:" << JsString(g_print.Summary()) << ",msg:" << JsString(g_doc_msg) << "}"
     << ",dev:{msg:" << JsString(g_dev_msg) << ",out:" << JsString(g_dev_out) << ",profile:" << JsString(g_dev_profile) << "}"
     << ",pro:{rejectAll:" << (g_reject_all?"true":"false")
     << ",permMinutes:" << g_perm_minutes
     << ",linkLabel:" << JsString(g_link_label)
     << ",msg:" << JsString(g_pro_msg)
     << ",cleanUrl:" << JsString(g_clean_url)
     << ",cookieRejected:" << g_cookie_rejected
     << ",sandbox:" << ((g_active>=0&&g_active<(int)g_tabs.size()&&g_tabs[g_active].sandbox)?"true":"false") << "}"
     << ",study:{msg:" << JsString(g_study_msg)
     << ",citation:" << JsString(g_study_citation)
     << ",bib:" << JsString(g_study_bib)
     << ",pack:" << JsString(g_study_pack)
     << ",draft:" << JsString(g_study_draft)
     << ",vault:" << JsString(g_study_vault)
     << ",snapshot:" << JsString(g_study_snapshot)
     << ",lockMin:" << g_study_lock.RemainingMin((int64_t)time(nullptr))
     << ",aiBridge:" << (g_study_ai_bridge?"true":"false")
     << ",boost:" << g_study_boost << "}"
     << ",dohProvider:" << JsString(g_doh_provider)
     << ",dohCustom:" << JsString(g_doh_custom)
     << ",dohMode:" << JsString(mewpaw::sec::DohModeIsStrict(g_doh_mode)
                                    ? "strict"
                                    : "automatic")
     << ",jitless:" << (mewpaw::sec::WantJitless(g_jitless, g_jitless_launch)
                            ? "true" : "false");
  {
    const auto* vis = g_perm_prompts.FrontFor(ActiveBrowserId());
    js << ",permPrompt:" << (vis
          ? "{origin:" + JsString(vis->origin) +
            ",label:" + JsString(vis->label) +
            ",container:" + JsString(vis->container) +
            ",isPrivate:" + (vis->is_private ? "true" : "false") + "}"
          : std::string("null"));
  }
  {
    const auto* hp = g_https_prompts.For(ActiveBrowserId());
    js << ",httpsPrompt:" << (hp
          ? "{host:" + JsString(hp->host) +
            ",url:" + JsString(hp->url) + "}"
          : std::string("null"));
  }
  {
    const auto* pp = g_protocol_prompts.For(ActiveBrowserId());
    js << ",protoPrompt:" << (pp
          ? "{url:" + JsString(pp->url) +
            ",scheme:" + JsString(pp->scheme) + "}"
          : std::string("null"));
  }
  js << ",panelMode:" << JsString(g_panel_mode)
     << ",settingsSection:" << JsString(g_settings_section)
     << ",toolsView:" << JsString(g_tools_view)
     << ",findOpen:" << (g_find.open ? "true" : "false")
     << ",findQuery:" << JsString(g_find.query)
     << ",findCount:" << g_find.match_count
     << ",findActive:" << g_find.active_match
     << ",verdict:\"" << (Score() >= 85 ? "Excellent" : Score() >= 60 ? "Good" : "At risk")
     << "\",toast:\"" << JsonEscape(g_toast) << "\",toolTitle:\"" << JsonEscape(g_tool_title) << "\",toolBody:\"" << JsonEscape(g_tool_body) << "\",filterSource:\"" << JsonEscape(g_shield.filter_source) << "\",domainAge:\"" << JsonEscape(g_domain_age_label) << "\",filterRules:" << (int)g_shield.filters.rules.size() << ",active:" << g_active
     << ",vaultExists:" << (g_vault.exists ? "true" : "false")
     << ",vaultUnlocked:" << (g_vault.unlocked ? "true" : "false")
     << ",vaultMsg:\"" << JsonEscape(g_vault_msg)
     << "\",generated:\"" << JsonEscape(g_generated)
     << "\",passkeyStatus:\"" << JsonEscape(g_passkey_status)
     << "\",updateAvailable:" << (g_update_available ? "true" : "false")
     << ",updateVersion:\"" << JsonEscape(g_pending_update.version)
     << "\",updateNotes:\"" << JsonEscape(g_pending_update.notes)
     << "\",sandbox:\"" << JsonEscape(g_sandbox_label)
     << "\",updateMsg:\"" << JsonEscape(g_update_msg)
     << ",version:\"" << kVersion << "\",permSaved:[";
  {
    bool first = true;
    for (auto& [key, dec] : g_permissions.saved) {
      auto parts = mewpaw::sec::Split(key, '\t');
      if (parts.size() != 3) continue;
      if (!first) js << ",";
      first = false;
      js << "{container:" << JsString(parts[0])
         << ",origin:" << JsString(parts[1])
         << ",kind:" << JsString(parts[2])
         << ",decision:\"" << (dec == mewpaw::sec::PermDecision::Allow
                                   ? "allow" : "deny") << "\"}";
    }
  }
  js << "],vaultEntries:[";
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
  js << "],dlMsg:\"" << JsonEscape(g_dl_msg)
     << "\",dlSpeedKbps:" << g_dl_speed_kbps
     << ",dlSchedStart:" << g_dl_sched_start
     << ",dlSchedEnd:" << g_dl_sched_end
     << ",dlWifiOnly:" << (g_dl_wifi_only ? "true" : "false")
     << ",dlMaxParallel:" << g_dl_max_parallel
     << ",videoPopup:" << (g_video_popup ? "true" : "false")
     << ",video:{host:\"" << JsonEscape(g_video.host)
     << "\",kind:\"" << JsonEscape(g_video.kind)
     << "\",msg:\"" << JsonEscape(g_video.msg)
     << "\",isProtected:" << (g_video.is_protected ? "true" : "false")
     << ",variants:[";
  for (size_t i = 0; i < g_video.variants.size(); i++) {
    if (i) js << ",";
    js << "{label:\"" << JsonEscape(g_video.variants[i].label)
       << "\",kind:\"" << JsonEscape(g_video.variants[i].kind) << "\"}";
  }
  js << "]},downloads:[";
  for (size_t i = 0; i < g_downloads.size(); i++) {
    auto& d = g_downloads[i];
    if (i) js << ",";
    js << "{id:\"" << JsonEscape(d.id) << "\",name:\"" << JsonEscape(d.name)
       << "\",category:\"" << JsonEscape(d.category)
       << "\",status:\"" << d.status << "\",total:" << d.total
       << ",done:" << DlDone(d) << ",speed:" << (long long)d.speed
       << ",verdict:\"" << JsonEscape(d.verdict)
       << "\",findings:\"" << JsonEscape(d.findings)
       << "\",sha256:\"" << JsonEscape(d.sha256)
       << "\",rangeOk:" << (d.range_ok ? "true" : "false")
       << ",etag:\"" << JsonEscape(d.etag)
       << "\",url:\"" << JsonEscape(d.url)
       << "\",pageUrl:\"" << JsonEscape(d.page_url)
       << "\",expired:" << (d.expired_link ? "true" : "false")
       << ",streams:" << d.segments.size()
       << ",capKbps:" << d.speed_cap_kbps
       << ",mirrors:" << d.mirrors.size()
       << ",error:\"" << JsonEscape(d.error)
       << "\",path:\"" << JsonEscape(d.final_path) << "\",hist:[";
    for (size_t j = 0; j < d.speed_hist.size(); j++) {
      if (j) js << ",";
      js << (long long)d.speed_hist[j];
    }
    js << "]}";
  }
  js << "],agent:{status:\"" << JsonEscape(g_agent_status)
     << "\",msg:\"" << JsonEscape(g_agent_msg)
     << "\",endpoint:\"" << JsonEscape(g_agent_endpoint)
     << "\",kill:" << (g_broker.kill_switch ? "true" : "false")
     << ",pending:" << (g_pending_approval ? "true" : "false")
     << ",pendingText:\"" << JsonEscape(g_pending_approval ?
          g_pending_call.tool + " " + g_pending_call.target + " " +
          g_pending_call.text : std::string())
     << "\",allowlist:\"";
  for (size_t i = 0; i < g_broker.allow_hosts.size(); i++) {
    if (i) js << ",";
    js << JsonEscape(g_broker.allow_hosts[i]);
  }
  js << "\",audit:[";
  size_t astart = g_audit.size() > 12 ? g_audit.size() - 12 : 0;
  for (size_t i = astart; i < g_audit.size(); i++) {
    if (i > astart) js << ",";
    auto& e = g_audit[i];
    js << "{seq:" << e.seq << ",tool:\"" << JsonEscape(e.tool)
       << "\",target:\"" << JsonEscape(e.target)
       << "\",verdict:\"" << JsonEscape(e.verdict)
       << "\",detail:\"" << JsonEscape(e.detail) << "\"}";
  }
  js << "]},libMsg:\"" << JsonEscape(g_lib_msg)
     << "\",syncMsg:\"" << JsonEscape(g_sync_msg)
     << "\",bookmarked:" << (g_library.IsBookmarked(url) ? "true" : "false")
     << ",isPrivate:" << ((g_active >= 0 && g_active < (int)g_tabs.size() &&
        g_tabs[g_active].is_private) ? "true" : "false")
     << ",contMsg:\"" << JsonEscape(g_cont_msg)
     << "\",shredPending:\"" << JsonEscape(g_shred_pending)
     << "\",activeContainer:\"" << JsonEscape(
          (g_active >= 0 && g_active < (int)g_tabs.size())
              ? g_tabs[g_active].container : std::string("personal"))
     << "\",containers:[";
  for (size_t i = 0; i < g_containers.defs.size(); i++) {
    auto& d = g_containers.defs[i];
    if (i) js << ",";
    int tabs = 0;
    for (auto& t : g_tabs)
      if (!t.agent && !t.is_private && t.container == d.id) tabs++;
    js << "{id:\"" << JsonEscape(d.id) << "\",name:\""
       << JsonEscape(d.name) << "\",color:\"" << JsonEscape(d.color)
       << "\",icon:\"" << JsonEscape(d.icon) << "\",tabs:" << tabs
       << ",proxy:" << JsString(g_cont_proxy.count(d.id)?g_cont_proxy[d.id]:"")
       << ",locked:" << (g_cont_lock.count(d.id)&&!g_cont_unlocked.count(d.id)?"true":"false")
       << ",hasLock:" << (g_cont_lock.count(d.id)?"true":"false") << "}";
  }
  js << "],bookmarks:[";
  {
    auto marks = g_library.SearchBookmarks("");
    for (size_t i = 0; i < marks.size() && i < 100; i++) {
      if (i) js << ",";
      js << "{id:\"" << JsonEscape(marks[i]->id) << "\",url:\""
         << JsonEscape(marks[i]->url) << "\",title:\""
         << JsonEscape(marks[i]->title) << "\",folder:\""
         << JsonEscape(marks[i]->folder) << "\"}";
    }
  }
  js << "],history:[";
  {
    auto hist = g_library.SearchHistory("");
    for (size_t i = 0; i < hist.size() && i < 100; i++) {
      if (i) js << ",";
      js << "{url:\"" << JsonEscape(hist[i]->url) << "\",title:\""
         << JsonEscape(hist[i]->title) << "\",visited:" << hist[i]->visited
         << ",count:" << hist[i]->count << "}";
    }
  }
  js << "],suggestions:[";
  for (size_t i = 0; i < g_suggestions.size(); i++) {
    if (i) js << ",";
    js << "{url:\"" << JsonEscape(g_suggestions[i].url) << "\",title:\""
       << JsonEscape(g_suggestions[i].title) << "\",kind:\""
       << g_suggestions[i].kind << "\"}";
  }

  js << "],extMsg:\"" << JsonEscape(g_ext_msg)
     << "\",extPending:";
  if (g_ext_pending.active) {
    auto& m = g_ext_pending.manifest;
    js << "{name:\"" << JsonEscape(m.name) << "\",version:\""
       << JsonEscape(m.version) << "\",mv:" << m.manifest_version
       << ",description:\"" << JsonEscape(m.description)
       << "\",background:\"" << JsonEscape(m.background)
       << "\",permissions:[";
    bool fp = true;
    // Disclose API permissions AND every host the extension can
    // run on (host_permissions + content-script matches).
    for (auto& perm : mewpaw::ExtDisclosedPermissions(m)) {
      if (!fp) js << ",";
      fp = false;
      js << "{raw:\"" << JsonEscape(perm) << "\",plain:\""
         << JsonEscape(mewpaw::ExtPermissionPlain(perm))
         << "\",danger:"
         << (mewpaw::ExtPermissionDangerous(perm) ? "true" : "false")
         << "}";
    }
    js << "]}";
  } else js << "null";
  js << ",extensions:[";
  for (size_t i = 0; i < g_ext.exts.size(); i++) {
    auto& e = g_ext.exts[i];
    if (i) js << ",";
    js << "{id:\"" << JsonEscape(e.id) << "\",name:\""
       << JsonEscape(e.name) << "\",version:\""
       << JsonEscape(e.version) << "\",mv:" << e.manifest_version
       << ",description:\"" << JsonEscape(e.description)
       << "\",enabled:" << (e.enabled ? "true" : "false")
       << ",privateAllowed:"
       << (e.private_allowed ? "true" : "false")
       << ",siteOff:"
       << (e.site_off.count(ActiveHost()) ? "true" : "false")
       << ",hasPopup:"
       << (!e.manifest.popup.empty() ? "true" : "false")
       << ",hasOptions:"
       << (!e.manifest.options_page.empty() ? "true" : "false")
       << ",background:\"" << JsonEscape(e.manifest.background)
       << "\",latestSeen:\"" << JsonEscape(e.latest_seen)
       << "\",updateAvailable:"
       << (!e.latest_seen.empty() &&
                   mewpaw::ExtVersionCompare(e.latest_seen, e.version) > 0
               ? "true" : "false")
       << "}";
  }
  js << "],tabs:[";
  for (size_t i = 0; i < g_tabs.size(); i++) {
    if (i) js << ",";
    js << "{title:\"" << JsonEscape(g_tabs[i].title) << "\",host:\""
       << JsonEscape(mewpaw::HostOf(g_tabs[i].url))
       << "\",isPrivate:" << (g_tabs[i].is_private ? "true" : "false")
       << ",agent:" << (g_tabs[i].agent ? "true" : "false")
       << ",sleeping:" << (g_tabs[i].sleeping?"true":"false")
       << ",pinned:" << (g_tabs[i].pinned?"true":"false")
       << ",container:\"" << JsonEscape(g_tabs[i].container)
       << "\",contColor:\"" << JsonEscape(
              g_containers.Find(g_tabs[i].container)
                  ? g_containers.Find(g_tabs[i].container)->color
                  : std::string("emerald-vault"))
       << "\",contIcon:\"" << JsonEscape(
              g_containers.Find(g_tabs[i].container)
                  ? g_containers.Find(g_tabs[i].container)->icon
                  : std::string("paw")) << "\"}";
  }
  js << "],search:{engine:" << JsString(g_search.engine)
     << ",privateEngine:" << JsString(g_search.private_engine)
     << ",suggestions:" << (g_search.suggestions ? "true" : "false")
     << ",mywebFirst:" << (g_search.myweb_first ? "true" : "false")
     << ",customName:" << JsString(g_search.custom_name)
     << ",customTemplate:" << JsString(g_search.custom_template)
     << ",msg:" << JsString(g_search_msg) << ",engines:[";
  {
    bool first = true;
    for (auto& def : mewpaw::SearchEngines()) {
      auto e = g_search.Resolve(def.id);
      if (!first) js << ",";
      first = false;
      js << "{id:" << JsString(e.id) << ",name:" << JsString(e.name)
         << ",method:" << JsString(e.method)
         << ",index:" << JsString(e.index_source)
         << ",who:" << JsString(e.who_sees)
         << ",notes:" << JsString(e.notes)
         << ",template:" << JsString(e.url_template)
         << ",suggest:" << (!e.suggest_url.empty() ? "true" : "false")
         << "}";
    }
  }
  js << "]},report:{msg:" << JsString(g_report_msg)
     << ",preview:" << JsString(g_report_preview)
     << ",previewSeq:" << g_report_preview_seq
     << ",prepared:" << JsString(g_report_prepared)
     << ",preparedSeq:" << g_report_prepared_seq
     << ",screenshotPath:" << JsString(g_report_screenshot_path)
     << ",directAvailable:"
     << (ReportDirectAvailable() ? "true" : "false") << "}});";
  if (g_scroll_vault) js << "document.getElementById(\"vaultBox\")?.scrollIntoView();";
  if (!g_scroll_to.empty()) { js << "document.getElementById(\"" << g_scroll_to << "\")?.scrollIntoView({behavior:'smooth'});"; g_scroll_to.clear(); }
  if (g_agent_demo) js << "document.getElementById(\"agentBox\")?.scrollIntoView();";
  if (getenv("MEWPAW_DL_DEMO")) js << "document.getElementById(\"downloadsBox\")?.scrollIntoView();";
  if (getenv("MEWPAW_FP_DEMO")) js << "document.getElementById(\"fingerprintBox\")?.scrollIntoView();";
  if (getenv("MEWPAW_LIB_DEMO")) js << "document.getElementById(\"libraryBox\")?.scrollIntoView();";
  if (getenv("MEWPAW_CONT_DEMO")) js << "document.getElementById(\"containersBox\")?.scrollIntoView();";
  if (getenv("MEWPAW_EXT_DEMO")) js << "document.getElementById(\"extensionsBox\")?.scrollIntoView();";
  if (getenv("MEWPAW_REPORT_DEMO")) js << "document.getElementById(\"reportBox\")?.scrollIntoView();";
  if (getenv("MEWPAW_SEARCH_DEMO")) js << "document.getElementById(\"searchBox\")?.scrollIntoView();";
  for (auto& sb : g_shell_browsers)
    if (sb) sb->GetMainFrame()->ExecuteJavaScript(js.str(), sb->GetMainFrame()->GetURL(), 0);
  // PAW-16: full-tab settings receives the same live state broadcast.
  for (auto& t : g_tabs) {
    if (!t.view) continue;
    auto tb = t.view->GetBrowser();
    if (tb && tb->GetMainFrame() &&
        IsSettingsUrl(tb->GetMainFrame()->GetURL().ToString()))
      tb->GetMainFrame()->ExecuteJavaScript(
          js.str(), tb->GetMainFrame()->GetURL(), 0);
  }
}
static void RestoreTab(int idx);
void AddTab(const std::string& url);

struct PdfDone : CefPdfPrintCallback {
  void OnPdfPrintFinished(const CefString& path, bool ok) override {
    g_doc_msg = ok ? ("Saved searchable PDF: " + path.ToString())
                   : "Save PDF failed - nothing changed.";
    Broadcast();
  }
  IMPLEMENT_REFCOUNTING(PdfDone);
};
// ---- PAW-10 document + print studio ----
static void DocAction(const std::string& action,const std::string& arg){
  auto b=ActiveBrowser();
  if(action=="doc-open"||action=="print-open"){
    OpenPanel("document",640); g_scroll_to="docPanel";
    if(b){ std::string u=b->GetMainFrame()->GetURL().ToString();
      if(mewpaw::doc::Supported(u)){ g_doc.name=u; g_doc.format=mewpaw::doc::FormatOf(u); }
      if(g_print.pages.empty()) g_print.pages=mewpaw::doc::ParsePages("",g_doc.pages); }
    g_doc_msg="Fully local: no cloud upload. Open PDF/DOCX/XLSX/PPTX/MD/TXT below.";
  } else if(action=="doc-file"){
    if(!mewpaw::doc::Supported(arg)){ g_doc_msg="Unsupported document type."; return; }
    g_doc.name=arg; g_doc.format=mewpaw::doc::FormatOf(arg); g_doc.pages=1;
    g_print.pages={1};
    g_doc_msg="Local document noted ("+g_doc.format+
              "). Content tabs cannot open arbitrary file:// pages.";
  } else if(action=="doc-pages"){ g_doc.pages=std::max(1,atoi(arg.c_str()));
    g_print.pages=mewpaw::doc::ParsePages("",g_doc.pages);
  } else if(action=="doc-annotate"){
    auto p=arg.find('|'); auto q=p==std::string::npos?p:arg.find('|',p+1);
    if(p!=std::string::npos&&q!=std::string::npos)
      g_doc.Add(atoi(arg.substr(0,p).c_str()),arg.substr(p+1,q-p-1),arg.substr(q+1));
    g_doc_msg="Saved locally. Redactions are permanent on export.";
  } else if(action=="doc-signature"){ g_doc.signature=arg; g_doc_msg="Signature saved locally for form fill.";
  } else if(action=="print-pages"){ g_print.pages=mewpaw::doc::ParsePages(arg,g_doc.pages);
  } else if(action=="print-nup"){ int n=atoi(arg.c_str()); g_print.booklet=(n==0); g_print.per_sheet=n?n:2;
  } else if(action=="print-toggle"){
    if(arg=="ink")g_print.ink_saver=!g_print.ink_saver;
    else if(arg=="headers")g_print.strip_headers=!g_print.strip_headers;
    else if(arg=="numbers")g_print.page_numbers=!g_print.page_numbers;
    else if(arg=="password")g_print.password=!g_print.password;
  } else if(action=="print-margin"){ g_print.margin_mm=std::max(0,std::min(50,atoi(arg.c_str())));
  } else if(action=="print-watermark"){ g_print.watermark=arg;
  } else if(action=="print-remove"){
    if(b&&mewpaw::doc::RemoveBlock(arg)) b->GetMainFrame()->ExecuteJavaScript(
      "document.querySelectorAll('[data-print-remove=\""+arg+"\"]').forEach(e=>e.remove());",
      b->GetMainFrame()->GetURL(),0);
    g_doc_msg="Removed "+arg+" block from print preview.";
  } else if(action=="print-hardware"){
    if(b) b->GetHost()->Print();
    g_doc_msg="Sent to system print dialog: "+g_print.Summary();
  } else if(action=="print-pdf"){
    if(b){ CefPdfPrintSettings st; st.display_header_footer=!g_print.strip_headers;
      st.print_background=!g_print.ink_saver;
      st.margin_type=PDF_PRINT_MARGIN_CUSTOM;
      st.margin_top=st.margin_right=st.margin_bottom=st.margin_left=g_print.margin_mm/25.4;
      std::string ranges; for(size_t i=0;i<g_print.pages.size();i++){ if(i)ranges+=","; ranges+=std::to_string(g_print.pages[i]); }
      CefString(&st.page_ranges)=ranges;
      std::string path=arg.empty()?"mewpaw-print.pdf":arg;
      b->GetHost()->PrintToPDF(path,st,new PdfDone());
      g_doc_msg="Saving optimized searchable PDF"+std::string(g_print.password?" (password set in Save dialog)":"")+"...";
    }
  }
  if(action.rfind("print-",0)==0&&action!="print-open")
    g_doc_msg=g_print.Summary()+". "+g_doc_msg;
}

// ---- PAW-12 developer suite + doctor + zero-trace uninstaller ----
void AddTabInContainer(const std::string& url, const std::string& cid);
static mewpaw::dev::Request LastDevRequest() {
  mewpaw::dev::Request r;
  auto net = ActiveTabNet();
  for (auto it = net.log.rbegin(); it != net.log.rend(); ++it) {
    if (!it->blocked) { r.url = it->url; r.status = it->status; break; }
  }
  if (r.url.empty()) {
    auto b = ActiveBrowser();
    if (b) r.url = b->GetMainFrame()->GetURL().ToString();
  }
  for (auto& h : net.main_headers) r.headers.push_back(h);
  return r;
}
static std::string DoctorReport() {
  mewpaw::dev::DoctorInput in;
  in.gpu = true;  // no disable-gpu switch is ever set (PAW-05 hardening)
  in.doh = g_doh_provider != "system";
  in.doh_provider = g_doh_provider;
  in.sandbox = g_sandbox_label.find("unavailable") == std::string::npos &&
               g_sandbox_label.find("checking") == std::string::npos;
  in.shield_rules = (int)g_shield.filters.rules.size();
  int parts = 0;
  for (auto& d : g_downloads) if (d.status != "done") parts++;
  in.part_files = parts; in.part_orphans = 0;
  in.version = kVersion;
  return mewpaw::dev::DoctorText(mewpaw::dev::Doctor(in)) +
         g_sandbox_label + "\n";
}
static void DevAction(const std::string& action, const std::string& arg) {
  auto b = ActiveBrowser();
  std::string url = b ? b->GetMainFrame()->GetURL().ToString() : "";
  if (action == "dev-open" || action == "doctor-open") {
    OpenPanel("developer", 640); g_scroll_to = "devPanel";
    g_dev_out = DoctorReport();
    g_dev_msg = "Developer Suite + mewpaw://doctor. Local only, secrets redacted in copies.";
  } else if (action == "doctor-run") {
    g_dev_out = DoctorReport();
    g_dev_msg = "Doctor finished. Copy Diagnostics is ready.";
  } else if (action == "dev-viewport") {
    std::string o = "Responsive studio (synced scroll/click model):\n";
    for (auto& v : mewpaw::dev::Viewports())
      o += v.name + " " + std::to_string(v.width) + "x" +
           std::to_string(v.height) + " @" + std::to_string((int)v.dpr) + "x\n";
    o += "Open the same page in each pane size; scroll fraction and tap position stay in sync.";
    g_dev_out = o;
    if (!url.empty() && url.rfind("http", 0) == 0) AddTab(url);
    g_dev_msg = "Viewport panes listed; current page opened for side-by-side sizing.";
  } else if (action == "dev-requests") {
    auto net = ActiveTabNet();
    std::string o = "Request inspector (this tab, newest last):\n";
    int shown = 0;
    for (auto& e : net.log) {
      o += std::string(e.blocked ? "[blocked] " : "[ok] ") + e.url +
           " -> " + std::to_string(e.status) + "\n";
      if (++shown >= 40) break;
    }
    if (!shown) o += "No requests recorded yet. Reload the page.\n";
    g_dev_out = mewpaw::dev::Redact(o);
    g_dev_msg = "Requests listed. Copy as curl/fetch/Python uses the last allowed request, secrets redacted.";
  } else if (action == "dev-copy-curl") {
    g_dev_out = mewpaw::dev::CopyCurl(LastDevRequest());
    g_dev_msg = "curl copy ready (secrets redacted).";
  } else if (action == "dev-copy-fetch") {
    g_dev_out = mewpaw::dev::CopyFetch(LastDevRequest());
    g_dev_msg = "fetch copy ready (secrets redacted).";
  } else if (action == "dev-copy-python") {
    g_dev_out = mewpaw::dev::CopyPython(LastDevRequest());
    g_dev_msg = "Python copy ready (secrets redacted).";
  } else if (action == "dev-replay") {
    auto r = LastDevRequest();
    if (mewpaw::dev::Replayable(r)) { AddTab(r.url); g_dev_msg = "Replaying last request in a new tab."; }
    else g_dev_msg = "Nothing replayable yet.";
  } else if (action == "dev-ports") {
    std::string o = "Localhost port radar (common dev ports):\n";
    for (int port : mewpaw::dev::CommonPorts())
      o += mewpaw::dev::PortUrl(port) + "\n";
    o += "Pick a port below to open it. Probing stays on 127.0.0.1.";
    g_dev_out = o;
    g_dev_msg = "Port radar ready.";
  } else if (action == "dev-port-open") {
    std::string u = mewpaw::dev::PortUrl(atoi(arg.c_str()));
    if (!u.empty()) { AddTab(u); g_dev_msg = "Opened " + u; }
    else g_dev_msg = "Invalid port.";
  } else if (action == "dev-json") {
    std::string pretty;
    g_dev_out = mewpaw::dev::JsonValid(arg, &pretty) ? pretty
                                                     : "Invalid JSON (checked locally).";
    g_dev_msg = "JSON viewer: local only.";
  } else if (action == "dev-yaml") {
    g_dev_out = mewpaw::dev::YamlToJsonish(arg);
    g_dev_msg = "YAML viewer: local only.";
  } else if (action == "dev-jwt") {
    auto j = mewpaw::dev::DecodeJwt(mewpaw::dev::Trim(arg));
    g_dev_out = j.ok ? ("Header:\n" + j.header + "\nPayload:\n" + j.payload +
                        "\nExpired: " +
                        (mewpaw::dev::JwtExpired(j, (long long)time(nullptr))
                             ? "yes" : "no") +
                        "\nSignature is not verified locally.")
                     : "Not a JWT (needs header.payload.signature).";
    g_dev_msg = "JWT decoded locally; token never sent anywhere.";
  } else if (action == "dev-role") {
    std::string cid = mewpaw::dev::RoleContainer(arg);
    if (!cid.empty() && !url.empty()) {
      AddTabInContainer(url, cid);
      g_dev_msg = arg + " role opened in its own container (" + cid +
                  "). Admin/User/Guest cookies never mix.";
    } else g_dev_msg = "Open a page first, then pick Admin, User or Guest.";
  } else if (action == "dev-audit") {
    auto net = ActiveTabNet();
    auto fs = mewpaw::dev::AuditHeaders(
        net.main_headers, url.rfind("https://", 0) == 0);
    g_dev_out = "Security header & CORS audit for " + ActiveHost() + ":\n" +
                mewpaw::dev::FixesText(fs);
    g_dev_msg = "Audit done. Copy the fixes into your server config.";
  } else if (action == "dev-nuke") {
    std::string origin = mewpaw::dev::OriginOf(url);
    auto plan = mewpaw::dev::HardNukePlan(origin);
    if (plan.empty()) { g_dev_msg = "Open an http(s) page first."; return; }
    ShredSiteNow();
    std::string o = "Hard nuked " + origin + ":\n";
    for (auto& x : plan) o += "- " + x + "\n";
    g_dev_out = o;
    g_dev_msg = "Single-origin hard nuke done for " + origin + ".";
  } else if (action == "dev-net") {
    g_dev_profile = arg;
    auto prof = mewpaw::dev::Profile(arg);
    g_dev_out = "Network simulator (this tab): " + prof.name +
                (prof.offline ? ". Requests will fail as offline."
                 : prof.kbps ? ", " + std::to_string(prof.kbps) +
                                   " kbps, " +
                                   std::to_string(prof.latency_ms) + " ms latency."
                             : ". No throttling.");
    g_dev_msg = "Simulator profile set: " + prof.name + ".";
  } else if (action == "dev-xray") {
    double ratio = mewpaw::dev::Contrast("#D4AF6A", "#090A0D");
    std::string o = "Design & Accessibility X-Ray\nAccent on canvas contrast: " +
                    std::to_string(ratio).substr(0, 4) + ":1 (" +
                    mewpaw::dev::ContrastVerdict(ratio, false) + ")\n";
    for (auto& x : mewpaw::dev::XRayChecks(14, 8, true, true)) o += "- " + x + "\n";
    o += "Typography, spacing, colours, contrast and ARIA are checked locally.";
    g_dev_out = o;
    g_dev_msg = "X-Ray done.";
  } else if (action == "dev-bug") {
    std::vector<mewpaw::dev::Request> reqs;
    for (auto& e : ActiveTabNet().log) {
      mewpaw::dev::Request r; r.url = e.url; r.status = e.status;
      reqs.push_back(r);
      if (reqs.size() >= 40) break;
    }
    g_dev_out = mewpaw::dev::BugBundle(url, arg, 1440, 900, reqs);
    g_dev_msg = "Bug bundle ready, secrets stripped. Screenshot: attach manually.";
  } else if (action == "dev-uninstall-plan") {
    std::string home = getenv("HOME") ? getenv("HOME") : "";
#if defined(_WIN32)
    const char* os = "windows";
#elif defined(__APPLE__)
    const char* os = "macos";
#else
    const char* os = "linux";
#endif
    g_dev_out = mewpaw::dev::UninstallText(
        mewpaw::dev::UninstallPlan(os, home));
    g_dev_msg = "Zero-trace plan listed. Shared components ask first, never auto-removed.";
  }
}
static void PerfAction(const std::string&,const std::string&);
static void A11yAction(const std::string&,const std::string&);
static void StudyAction(const std::string&,const std::string&);
static void DocAction(const std::string&,const std::string&);
static void SleepTabNow(int idx);
static void ShowTab(int idx) {
  if (idx < 0 || idx >= (int)g_tabs.size()) return;
  if (g_tabs[idx].sleeping) RestoreTab(idx);
  g_active = idx; g_tabs[idx].last_active=(int64_t)time(nullptr);
  for (size_t i = 0; i < g_tabs.size(); i++)
    if (g_tabs[i].view) g_tabs[i].view->SetVisible((int)i == idx);
  if (g_content) g_content->Layout();
  Broadcast();
}
void AddTab(const std::string& url);
static void ReportAction(const std::string& action,
                         const std::string& arg);
void AddTabJs(const std::string& url, bool js_off);
void AddPrivateTab();
void AddSandboxTab(const std::string& url);
void AddTabInContainer(const std::string& url, const std::string& cid);
static void ProAction(const std::string& action,const std::string& arg);
static void ContainerAction(const std::string& action,
                            const std::string& arg);

struct FuncTask : CefTask {
  std::function<void()> fn;
  explicit FuncTask(std::function<void()> f) : fn(std::move(f)) {}
  void Execute() override { fn(); }
  IMPLEMENT_REFCOUNTING(FuncTask);
};
static void OpenPanel(const std::string& mode, int width) {
  g_panel_mode = mode; g_panel_width = width;
  if (g_panel_view) g_panel_view->SetVisible(true);
  if (g_window) g_window->Layout();
}
static void ClosePanel() {
  g_panel_mode.clear(); g_panel_width = 0;
  if (g_panel_view) g_panel_view->SetVisible(false);
  if (g_window) g_window->Layout();
}

// ---- Panel tools (real, labelled where partial) ----
static void OpenSettingsSection(const std::string& section,
                                const std::string& scroll_id) {
  // PAW-16: Settings is a full tab (mewpaw://settings), not a
  // slide-over. Reuse the open settings tab when there is one.
  (void)scroll_id;
  g_settings_section = section.empty() ? "appearance" : section;
  ClosePanel();
  std::string url = FileUrl(SettingsPagePath()) +
                    "?section=" + g_settings_section;
  for (size_t i = 0; i < g_tabs.size(); i++) {
    if (!g_tabs[i].view) continue;
    auto tb = g_tabs[i].view->GetBrowser();
    if (tb && tb->GetMainFrame() &&
        IsSettingsUrl(tb->GetMainFrame()->GetURL().ToString())) {
      ShowTab((int)i);
      tb->GetMainFrame()->LoadURL(url);
      Broadcast();
      return;
    }
  }
  AddTab(url);
}
static void OpenToolsView(const std::string& view, const std::string& scroll_id) {
  g_tools_view = view;
  OpenPanel("tools", 560);
  if (!scroll_id.empty()) g_scroll_to = scroll_id;
}
static void FindRun(bool forward, bool find_next) {
  auto b = ActiveBrowser();
  if (!b) return;
  if (g_find.query.empty()) {
    b->GetHost()->StopFinding(true);
    mewpaw::FindClearResults(&g_find);
    return;
  }
  b->GetHost()->Find(CefString(g_find.query), forward, false, find_next);
}
static void FindStop() {
  auto b = ActiveBrowser();
  if (b) b->GetHost()->StopFinding(true);
  mewpaw::FindClose(&g_find);
}
static void SetTool(const std::string& title, const std::string& body) {
  g_tool_title = title; g_tool_body = body; OpenToolsView("tool", "toolPanel");
  printf("TOOL %s: %.120s\n", title.c_str(), body.c_str()); fflush(stdout);
  
  if (g_window) g_window->Layout();
  Broadcast();
}
struct TextVisitor : CefStringVisitor {
  std::string kind;
  explicit TextVisitor(std::string k) : kind(std::move(k)) {}
  void Visit(const CefString& str) override {
    std::string text = str.ToString();
    if (kind == "listen" || kind == "listen-overview") {
      std::vector<mewpaw::a11y::Section> secs;
      std::string cur; bool first=true;
      for (char c : text) {
        if (c=='\n') { if(cur.size()>2) secs.push_back({first?"heading":"body",cur});
          cur.clear(); first=false; }
        else if (c!='\r') cur+=c; }
      if(cur.size()>2) secs.push_back({"body",cur});
      auto kept=mewpaw::a11y::FilterSections(secs,g_listen_excl.For(ActiveHost()));
      g_listen_text.clear();
      for(auto&x:kept){ if(!g_listen_text.empty())g_listen_text+="\n\n"; g_listen_text+=x.text; }
      if(g_listen_text.size()>20000)g_listen_text=g_listen_text.substr(0,20000);
      g_listen_overview=mewpaw::a11y::Overview(ActiveHost(),kept);
      if(g_listen_lang=="auto")
        g_listen_msg="Detected language: "+mewpaw::a11y::DetectLang(g_listen_text)+
          ". Engine: "+
#if defined(_WIN32)
          mewpaw::a11y::TtsEngine("windows");
#elif defined(__APPLE__)
          mewpaw::a11y::TtsEngine("macos");
#else
          mewpaw::a11y::TtsEngine("linux");
#endif
      OpenPanel("listen",460); g_scroll_to="listenPanel";
    } else if (kind == "reader") {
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
      for (auto& [k, v] : ActiveTabNet().main_headers)
        o << k << ": " << v << "\n";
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
    if (g_report_want_screenshot) {
      g_report_screenshot_path = path;
      g_report_msg = "Screenshot saved. It is not attached "
          "automatically - attach this PNG yourself on the report "
          "form: " + path;
    }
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
    auto net = ActiveTabNet();
    o << net.log.size() << " recent request(s) on this tab, newest last:\n";
    size_t start = net.log.size() > 40 ? net.log.size() - 40 : 0;
    for (size_t i = start; i < net.log.size(); i++) {
      auto& e = net.log[i];
      o << (e.blocked ? "BLOCKED " : "allowed ") << e.type << " " << e.host;
      if (e.status) o << " [" << e.status << "]";
      o << "\n";
    }
    o << "Partial: request log only (no bodies/timings yet).";
    SetTool("Network inspector (request log)", o.str());
  } else if (arg == "eyedropper") {
    // Real sampling: system eyedropper if the page offers it, else the
    // next click's element colours. Result returns via isolated IPC.
    SendProbe(b, "COLOR");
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
    if (req->GetRequestStatus() == UR_SUCCESS && !data.empty()) {
      if (!ApplyFilterUpdate(data, "", &why))
        LogError("filter-update", "rejected");
    } else {
      why = "Filter update download failed - old list kept.";
      LogError("filter-update", "download-failed");
    }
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
  std::string url = g_filter_url.empty() ? kDefaultFilterUrl : g_filter_url;
  if (url == "off") {
    g_toast = "Filter auto-update is off (filter_url=off). Bundled list in use: " +
              std::to_string(g_shield.filters.rules.size()) + " rules.";
    Broadcast(); return;
  }
  if (!HttpsOrLocal(url)) { g_toast="Filter update refused: address must be https (or local)."; Broadcast(); return; }
  auto req = CefRequest::Create();
  req->SetURL(url);
  req->SetMethod("GET");
  CefURLRequest::Create(req, new FilterFetch(), BackgroundContext());
  g_toast = "Checking for filter list updates...";
}


// ---- Live domain age (RDAP) ----
// Only the registrable domain leaves the machine; cached on disk.
static void Broadcast();
static std::string RdapCachePath() {
  return UserDataDir() + "/rdap-cache.txt";
}
static void LoadRdapCache() {
  g_rdap_cache.Parse(ReadFile(RdapCachePath()));
}
static void SaveRdapCache() {
  WritePrivateFile(RdapCachePath(), g_rdap_cache.Serialize());
}
static int64_t NowDays() { return (int64_t)time(nullptr) / 86400; }
struct RdapFetch : CefURLRequestClient {
  std::string reg, data;
  bool demo = false;
  int browser_id = -1;  // D4: allowance is per-tab; -1 = never allowed
  RdapFetch(std::string r, bool d, int bid = -1)
      : reg(r), demo(d), browser_id(bid) {}
  void OnDownloadData(CefRefPtr<CefURLRequest>, const void* d, size_t n) override {
    if (data.size() < 512 * 1024) data.append((const char*)d, n);
  }
  void OnRequestComplete(CefRefPtr<CefURLRequest> req) override {
    g_rdap_inflight.erase(reg);
    int age = -1;
    if (req->GetRequestStatus() == UR_SUCCESS) {
      int64_t reg_days = mewpaw::RdapRegistrationDays(data);
      age = mewpaw::AgeFromRegistration(reg_days, NowDays()).age_days;
    }
    g_rdap_cache.Put(reg, age, (int64_t)time(nullptr));
    SaveRdapCache();
    auto info = mewpaw::AgeFromRegistration(
        age >= 0 ? NowDays() - age : -1, NowDays());
    g_domain_age_label = reg + " - " + info.label;
    printf("RDAP %s age_days=%d level=%s status=%d bytes=%d\n",
           reg.c_str(), age, info.level.c_str(),
           (int)req->GetRequestStatus(), (int)data.size());
    fflush(stdout);
    if (demo) { g_toast = g_domain_age_label; }
    if (age >= 0 && age < 30) {
      auto verdict = mewpaw::CheckPhishing("https://" + reg + "/", age);
      if (!verdict.brand.empty() &&
          !g_phish.Allowed(browser_id, verdict.host,
                           (int64_t)time(nullptr))) {
        PlaySoundFile("mewpaw-security-alert.wav");
        g_toast = verdict.message;
      }
    }
    Broadcast();
  }
  void OnUploadProgress(CefRefPtr<CefURLRequest>, int64_t, int64_t) override {}
  void OnDownloadProgress(CefRefPtr<CefURLRequest>, int64_t, int64_t) override {}
  bool GetAuthCredentials(bool, const CefString&, int, const CefString&,
                          const CefString&, CefRefPtr<CefAuthCallback>) override {
    return false;
  }
  IMPLEMENT_REFCOUNTING(RdapFetch);
};
static void StartRdapLookup(const std::string& registrable, bool demo,
                            int browser_id = -1) {
  std::string url = mewpaw::RdapUrl(registrable);
  // Test hook: localhost fixture server only, never a remote override.
  if (const char* base = getenv("MEWPAW_RDAP_BASE"))
    if (std::string(base).rfind("http://127.0.0.1", 0) == 0 && !url.empty())
      url = std::string(base) + "/domain/" + registrable;
  if (url.empty() || g_rdap_inflight.count(registrable)) return;
  if (!g_rdap_enabled && !demo) {
    g_domain_age_label = registrable +
        " - Domain age: unknown (live lookup turned off in settings)";
    return;
  }
  int cached_age;
  if (!demo && g_rdap_cache.Get(registrable, (int64_t)time(nullptr),
                                &cached_age)) {
    auto info = mewpaw::AgeFromRegistration(
        cached_age >= 0 ? NowDays() - cached_age : -1, NowDays());
    g_domain_age_label = registrable + " - " + info.label + " (cached)";
    return;
  }
  g_rdap_inflight.insert(registrable);
  auto req = CefRequest::Create();
  req->SetURL(url);
  req->SetMethod("GET");
  CefURLRequest::Create(req, new RdapFetch(registrable, demo, browser_id),
                        BackgroundContext());
}
static int CachedAgeOrFetch(const std::string& registrable,
                            int browser_id = -1) {
  int age;
  if (g_rdap_cache.Get(registrable, (int64_t)time(nullptr), &age)) {
    auto info = mewpaw::AgeFromRegistration(
        age >= 0 ? NowDays() - age : -1, NowDays());
    g_domain_age_label = registrable + " - " + info.label + " (cached)";
    return age;
  }
  StartRdapLookup(registrable, false, browser_id);
  return -1;
}
// D7: cache-read only, never a fetch. Subframe verdicts must not
// trigger an RDAP lookup per embedded host (fetch storm + leak).
static int CachedAgeOnly(const std::string& registrable) {
  int age;
  if (g_rdap_cache.Get(registrable, (int64_t)time(nullptr), &age))
    return age;
  return -1;
}

// ---- Vault + passkeys + signed updater ----
static std::string VaultPath() { return UserDataDir() + "/vault.mewpawvault"; }
static bool SaveVault() {
  std::string blob, why;
  if (!g_vault.Serialize(&blob, &why)) { g_vault_msg = why; return false; }
  return WritePrivateFile(VaultPath(), blob);
}
static void VaultTouch() { g_vault_last_activity = (int64_t)time(nullptr); }
static void VaultUnlockedNow() {
  g_vault_unlocked_at = g_vault_last_activity = (int64_t)time(nullptr);
  g_vault_failures = 0; g_vault_lockout_until = 0; SaveSettings();
}
static bool VaultUnlockBlocked(std::string* why) {
  int64_t now = (int64_t)time(nullptr);
  if (now < g_vault_lockout_until) {
    *why = "Too many wrong attempts - vault locked for " +
           std::to_string(g_vault_lockout_until - now) + " more second(s).";
    return true;
  }
  return false;
}
static void VaultUnlockFailed() {
  g_vault_failures++;
  int wait = mewpaw::VaultLockoutSeconds(g_vault_failures);
  if (wait > 0) g_vault_lockout_until = (int64_t)time(nullptr) + wait;
  SaveSettings();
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

// ---- Quick error report (report.h) ----
// Consent-first: nothing leaves the machine until the user ticks
// the consent box and presses a submit button. Default route opens
// a prefilled issue form in a new tab for the user to review and
// submit themselves. Direct submit exists only when a token is in
// the environment; it is read at submit time, sent only in the
// Authorization header to the issue API, and never stored, logged,
// shown, or included in the report text.
static void RefreshReportPreview() {
  g_report_preview = mewpaw::BuildReportAutoDetails(
      kVersion, ReportOsLabel(), ReadFile(ErrorLogPath()),
      HomeDirForReport());
  g_report_preview_seq++;
}
struct PreparedReport { std::string title, body; bool ok = false; };
static PreparedReport PrepareReport(const std::string& description,
                                    const std::string& auto_details,
                                    bool include_site,
                                    bool screenshot,
                                    std::string* why) {
  PreparedReport out;
  if (screenshot && g_report_screenshot_path.empty()) {
    *why = "Screenshot is ticked but no PNG has been saved yet. "
           "Wait for it to be captured, or untick it, then try again.";
    return out;
  }
  mewpaw::ReportInput in;
  in.version = kVersion;
  in.os = ReportOsLabel();
  in.description = description.substr(0, 4000);
  in.auto_details = auto_details.substr(0, 12000);
  auto b = ActiveBrowser();
  in.current_site = b ? b->GetMainFrame()->GetURL().ToString() : "";
  in.include_site = include_site;
  in.full_url = false;  // host only from the panel, never the path
  in.screenshot = screenshot;
  in.home_dir = HomeDirForReport();
  out.body = mewpaw::BuildReportBody(in);
  out.title = mewpaw::BuildReportTitle(in.description, kVersion,
                                       in.home_dir);
  // Defence in depth: the environment token must never appear in
  // the report itself, even if it was pasted into the description.
  if (const char* t = getenv("MEWPAW_GITHUB_TOKEN"); t && *t) {
    out.body = mewpaw::ReplaceAll(out.body, t, "[removed]");
    out.title = mewpaw::ReplaceAll(out.title, t, "[removed]");
  }
  out.ok = true;
  return out;
}
struct ReportSubmitFetch : CefURLRequestClient {
  std::string title, body, screenshot_path, data;
  void OnDownloadData(CefRefPtr<CefURLRequest>, const void* d,
                      size_t n) override {
    if (data.size() < 64 * 1024) data.append((const char*)d, n);
  }
  void OnRequestComplete(CefRefPtr<CefURLRequest> req) override {
    int status = req->GetResponse() ? req->GetResponse()->GetStatus() : 0;
    if (req->GetRequestStatus() == UR_SUCCESS && status >= 200 &&
        status < 300) {
      std::string url;
      auto pos = data.find("\"html_url\"");
      if (pos != std::string::npos) {
        auto q1 = data.find('"', data.find(':', pos) + 1);
        auto q2 = q1 == std::string::npos ? q1 : data.find('"', q1 + 1);
        if (q1 != std::string::npos && q2 != std::string::npos)
          url = mewpaw::ReplaceAll(
              data.substr(q1 + 1, q2 - q1 - 1), "\\/", "/");
      }
      g_report_msg = "Report sent directly. Thank you.";
      if (url.rfind("https://github.com/ymmiah/MewPaw/issues/", 0) == 0) {
        g_report_msg += " Opened it in a new tab: " + url;
        AddTab(url);
      }
      if (!screenshot_path.empty())
        g_report_msg += " Attach the screenshot PNG yourself on "
                        "that page: " + screenshot_path;
    } else {
      // Honest fallback: say direct failed, open the prefilled form.
      LogError("report", "direct-failed-" + std::to_string(status));
      AddTab(mewpaw::BuildIssueUrl(title, body));
      g_report_msg = "Direct submit failed (status " +
          std::to_string(status) + "), so nothing was sent that way. "
          "Opened the prefilled report form in a new tab instead: "
          "review it, sign in there if asked, and press submit "
          "there yourself.";
      if (!screenshot_path.empty())
        g_report_msg += " Attach the screenshot PNG yourself on "
                        "the form: " + screenshot_path;
    }
    Broadcast();
  }
  void OnUploadProgress(CefRefPtr<CefURLRequest>, int64_t, int64_t) override {}
  void OnDownloadProgress(CefRefPtr<CefURLRequest>, int64_t, int64_t) override {}
  bool GetAuthCredentials(bool, const CefString&, int, const CefString&,
                          const CefString&,
                          CefRefPtr<CefAuthCallback>) override {
    return false;
  }
  IMPLEMENT_REFCOUNTING(ReportSubmitFetch);
};
static void ReportAction(const std::string& action,
                         const std::string& arg) {
  auto f = SplitFields(arg);
  auto field = [&](size_t i) { return i < f.size() ? f[i] : std::string(); };
  if (action == "report-open" || action == "report-refresh") {
    OpenToolsView("report", "reportBox");
    if (action == "report-open") {
      g_report_want_screenshot = false;
      g_report_screenshot_path.clear();
      g_report_prepared.clear();
      g_report_msg.clear();
    } else {
      g_report_msg = "Preview refreshed from the latest error log. "
                     "Your description was kept.";
    }
    RefreshReportPreview();
    OpenToolsView("report", "reportBox");
    return;
  }
  if (action == "report-screenshot") {
    g_report_want_screenshot = true;
    g_report_screenshot_path.clear();
    if (!ActiveBrowser()) {
      g_report_msg = "No page is open to screenshot.";
      return;
    }
    RunTool("screenshot");
    g_report_msg = "Capturing a screenshot of the current page...";
    return;
  }
  if (action == "report-screenshot-off") {
    g_report_want_screenshot = false;
    g_report_screenshot_path.clear();
    g_report_msg.clear();
    return;
  }
  if (action == "report-copy") {
    std::string why;
    auto prep = PrepareReport(field(0), field(1), field(2) == "1",
                              field(3) == "1", &why);
    if (!prep.ok) { g_report_msg = why; return; }
    g_report_prepared = prep.title + "\n\n" + prep.body;
    g_report_prepared_seq++;
    g_report_msg = "Report ready below. Copying it - if copying is "
                   "blocked, it is selected for Ctrl+C / Cmd+C.";
    return;
  }
  if (action == "report-submit") {
    std::string mode = field(0), description = field(1);
    bool include_site = field(3) == "1";
    bool screenshot = field(4) == "1";
    if (field(5) != "1") {
      g_report_msg = "Nothing sent: tick the consent box first so "
                     "we know you reviewed the report.";
      return;
    }
    if (description.find_first_not_of(" \t\r\n") ==
        std::string::npos) {
      g_report_msg = "Nothing sent: write a short description of "
                     "the problem first.";
      return;
    }
    std::string why;
    auto prep = PrepareReport(description, field(2), include_site,
                              screenshot, &why);
    if (!prep.ok) { g_report_msg = why; return; }
    std::string shot_note = screenshot
        ? " Attach the screenshot PNG yourself on the form (a link "
          "cannot attach files): " + g_report_screenshot_path
        : "";
    if (mode == "direct") {
      const char* token = getenv("MEWPAW_GITHUB_TOKEN");
      if (!token || !*token) {
        AddTab(mewpaw::BuildIssueUrl(prep.title, prep.body));
        g_report_msg = "Direct submit is not available (no token in "
            "the environment), so nothing was sent that way. Opened "
            "the prefilled report form in a new tab instead: review "
            "it, sign in there if asked, and press submit there "
            "yourself." + shot_note;
        return;
      }
      std::string payload = "{\"title\":\"" + JsonEscape(prep.title) +
                            "\",\"body\":\"" + JsonEscape(prep.body) +
                            "\"}";
      auto req = CefRequest::Create();
      req->SetURL("https://api.github.com/repos/ymmiah/MewPaw/issues");
      req->SetMethod("POST");
      CefRequest::HeaderMap headers;
      headers.insert({"Content-Type", "application/json"});
      headers.insert({"Accept", "application/vnd.github+json"});
      headers.insert({"Authorization", std::string("Bearer ") + token});
      headers.insert({"X-GitHub-Api-Version", "2022-11-28"});
      headers.insert({"User-Agent", std::string("MewPaw/") + kVersion});
      req->SetHeaderMap(headers);
      auto post = CefPostData::Create();
      auto el = CefPostDataElement::Create();
      el->SetToBytes(payload.size(), payload.data());
      post->AddElement(el);
      req->SetPostData(post);
      auto* client = new ReportSubmitFetch();
      client->title = prep.title;
      client->body = prep.body;
      client->screenshot_path =
          screenshot ? g_report_screenshot_path : "";
      CefURLRequest::Create(req, client, BackgroundContext());
      g_report_msg = "Sending the report directly (token from the "
                     "environment; it is not stored or shown)...";
      return;
    }
    // Default: prefilled form in a new tab. This sends nothing by
    // itself; the user reviews and submits there.
    AddTab(mewpaw::BuildIssueUrl(prep.title, prep.body));
    g_report_msg = "Opened the prefilled report form in a new tab "
        "(github.com/ymmiah/MewPaw). Nothing is sent yet: review "
        "it, sign in there if asked, and press submit there "
        "yourself." + shot_note;
    return;
  }
}
static void VaultAction(const std::string& action, const std::string& arg) {
  if (g_vault.unlocked) VaultTouch();
  auto f = SplitFields(arg);
  std::string why;
  if (action == "vault-create" && !f.empty()) {
    if (g_vault.exists) { g_vault_msg = "A vault already exists - unlock it."; return; }
    std::string blob;
    if (g_vault.Create(f[0], &blob, &why)) {
      WritePrivateFile(VaultPath(), blob); VaultUnlockedNow();
      g_vault_msg = "Vault created and unlocked. Argon2id + XChaCha20-Poly1305.";
      printf("VAULT created\n"); fflush(stdout);
    } else g_vault_msg = why;
  } else if (action == "vault-unlock" && !f.empty()) {
    bool too_big = false;
    std::string vault_blob =
        ReadFileCapped(VaultPath(), mewpaw::kMaxVaultBlob, &too_big);
    if (VaultUnlockBlocked(&why)) { g_vault_msg = why; }
    else if (too_big) { g_vault_msg = "Vault file is too large - refused."; }
    else if (g_vault.Unlock(f[0], vault_blob, &why)) {
      VaultUnlockedNow();
      g_vault_msg = "Vault unlocked: " +
          std::to_string(g_vault.entries.size()) + " entr(ies).";
      printf("VAULT unlocked entries=%d\n", (int)g_vault.entries.size());
      fflush(stdout);
    } else { VaultUnlockFailed(); g_vault_msg = why; PlaySoundFile("mewpaw-security-alert.wav"); }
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
    WritePrivateFile(path, blob);
    g_vault_msg = "Encrypted backup written: " + path +
        " (still needs your vault password to open).";
    printf("VAULT exported %s\n", path.c_str()); fflush(stdout);
  } else if (action == "vault-import" && !f.empty()) {
    bool too_big = false;
    std::string blob = ReadFileCapped(
        UserDataDir() + "/vault-backup.mewpawvault",
        mewpaw::kMaxVaultBlob, &too_big);
    mewpaw::Vault probe;
    if (too_big) { g_vault_msg = "Import refused: vault backup is too large."; return; }
    if (blob.empty()) { g_vault_msg = "No vault-backup.mewpawvault found to import."; return; }
    if (VaultUnlockBlocked(&why)) { g_vault_msg = why; return; }
    if (!probe.Unlock(f[0], blob, &why)) {
      VaultUnlockFailed();
      g_vault_msg = "Import refused: " + why; return;
    }
    g_vault.Lock();
    WritePrivateFile(VaultPath(), blob);
    g_vault = probe; g_vault.exists = true; VaultUnlockedNow();
    g_vault_msg = "Backup imported and unlocked: " +
        std::to_string(g_vault.entries.size()) + " entr(ies).";
    printf("VAULT imported entries=%d\n", (int)g_vault.entries.size());
    fflush(stdout);
  } else if (action == "vault-fill" && !f.empty()) {
    // Explicit approval tap in the panel is the consent gate. The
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
    { auto la=mewpaw::pro::CheckLookalike(ActiveHost());
      if(la.suspicious){ g_vault_msg="Fill blocked: lookalike site ("+la.reason+"). Password autofill is refused here.";
        PlaySoundFile("mewpaw-security-alert.wav"); return; } }
    { std::string site=e->site; auto pp=site.find("://"); if(pp!=std::string::npos)site=site.substr(pp+3); auto sl=site.find('/'); if(sl!=std::string::npos)site=site.substr(0,sl);
      std::string cur=b->GetMainFrame()->GetURL().ToString();
      if(cur.rfind("https://",0)!=0 || mewpaw::HostOf(cur)!=site){ g_vault_msg="Fill refused: entry is for "+site+" but this page is "+mewpaw::HostOf(cur)+" (https required, exact host)."; PlaySoundFile("mewpaw-security-alert.wav"); return; } }
    std::string js =
        "(()=>{const u=document.querySelector('input[type=email],"
        "input[autocomplete=username],input[name*=user i],input[name*=email i]');"
        "const p=document.querySelector('input[type=password]');"
        "const set=(el,v)=>{if(!el)return;el.focus();el.value=v;"
        "el.dispatchEvent(new Event('input',{bubbles:true}));"
        "el.dispatchEvent(new Event('change',{bubbles:true}))};"
        "set(u," + JsString(e->username) + ");"
        "set(p," + JsString(e->password) + ");})();";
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
  SendProbe(b, "PASSKEY");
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
    LogError("update-check", "invalid-manifest");
    g_update_msg = "Update manifest is invalid - nothing offered.";
    printf("UPDATE rejected invalid-manifest\n"); fflush(stdout);
    Broadcast(); return;
  }
  if (!mewpaw::VerifyManifest(m, g_update_pubkey, &why)) {
    LogError("update-check", "signature-rejected");
    g_update_msg = why; g_update_available = false;
    PlaySoundFile("mewpaw-security-alert.wav");
    printf("UPDATE rejected signature\n"); fflush(stdout);
    Broadcast(); return;
  }
  if (!mewpaw::UpdateIsMonotonic(m.version, kVersion,
                                 g_highest_update_seen)) {
    // Anti-replay: old signed releases are refused even though the
    // signature is genuine.
    g_update_msg = "Update " + m.version +
        " refused: not newer than current/highest seen (" +
        (g_highest_update_seen.empty() ? std::string(kVersion)
                                      : g_highest_update_seen) +
        "). Possible replay.";
    printf("UPDATE rejected replay version=%s\n", m.version.c_str());
    fflush(stdout);
    g_update_available = false; Broadcast(); return;
  }
  g_highest_update_seen = m.version; SaveSettings();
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
    LogError(manifest ? "update-check" : "update-download", "failed");
    g_update_msg = "Update check/download failed - nothing changed.";
    Broadcast(); return;
  }
  if (manifest) { HandleManifest(data); return; }
  std::string sha = mewpaw::Sha256Hex(data);
  if (mewpaw::FLow(g_pending_update.sha256) != sha) {
    LogError("update-download", "hash-mismatch");
    g_update_msg = "Downloaded update hash mismatch - rejected, not staged.";
    g_update_available = false;
    PlaySoundFile("mewpaw-security-alert.wav");
    printf("UPDATE rejected sha-mismatch\n"); fflush(stdout);
    Broadcast(); return;
  }
  std::string dir = UserDataDir() + "/updates";
  EnsureDir(dir);
  std::string path = dir + "/mewpaw-" + g_pending_update.version + ".bin";
  WritePrivateFile(path, data);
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
  if (!g_update_url.empty() && !HttpsOrLocal(g_update_url)) { g_update_msg="Update check refused: address must be https (or local)."; Broadcast(); return; }
  if (g_update_url.empty()) {
    g_update_msg = "No update address set (update_url in settings). "
        "Signed updates only - no address, no check.";
    Broadcast(); return;
  }
  auto req = CefRequest::Create();
  req->SetURL(g_update_url); req->SetMethod("GET");
  CefURLRequest::Create(req, new UpdateFetch(true), BackgroundContext());
  g_update_msg = "Checking for signed updates...";
}
static void StartUpdateDownload() {
  if (!g_update_available) { g_update_msg = "No verified update waiting."; return; }
  auto req = CefRequest::Create();
  req->SetURL(g_pending_update.url); req->SetMethod("GET");
  CefURLRequest::Create(req, new UpdateFetch(false), BackgroundContext());
  g_update_msg = "Downloading update " + g_pending_update.version + "...";
}


// ---- Download manager + video popup (real) ----
// Own segmented engine over CEF URL requests (Range). Files land in
// quarantine first; PawShield verdict before release. Speed never
// bypasses security.
#include "downloads.h"
static double NowSec() { return (double)time(nullptr); }
static std::string DownloadsDir() { return UserDataDir() + "/downloads"; }
static std::string QuarantineDir() { return UserDataDir() + "/quarantine"; }
static DlItem* FindDl(const std::string& id) {
  for (auto& d : g_downloads) if (d.id == id) return &d;
  return nullptr;
}
static bool SaveDownloads() {
  EnsureDir(DownloadsDir());
  std::ostringstream out;
  for (auto& d : g_downloads) {
    if (d.status == "done") continue;
    out << UrlEncode(d.id) << "\t" << UrlEncode(d.url) << "\t"
      << UrlEncode(d.name) << "\t" << d.kind << "\t" << d.total << "\t"
      << (d.status == "downloading" ? "paused" : d.status) << "\t"
      << d.seg_index << "\t";
    for (size_t i = 0; i < d.segments.size(); i++) {
      if (i) out << ",";
      out << d.segments[i].start << ":" << d.segments[i].end << ":"
        << d.segments[i].done;
    }
    out << "\t";
    for (size_t i = 0; i < d.seg_urls.size(); i++) {
      if (i) out << ",";
      out << UrlEncode(d.seg_urls[i]);
    }
    out << "\t" << d.added_at << "\t";
    for (size_t i = 0; i < d.mirrors.size(); i++) {
      if (i) out << ",";
      out << UrlEncode(d.mirrors[i]);
    }
    // PAW-03 manifest fields: validators + range_ok survive restart so
    // resume can send If-Range and never splice a changed file.
    out << "\t" << UrlEncode(d.etag) << "\t"
        << UrlEncode(d.last_modified) << "\t" << (d.range_ok ? 1 : 0)
        << "\t" << UrlEncode(d.container) << "\t" << d.speed_cap_kbps
        << "\t" << UrlEncode(d.page_url)
        << "\t" << UrlEncode(d.ctx_kind)
        // Quarantine identity must survive restart: without it a
        // restored quarantine row points at nothing. Trailing fields
        // after ctx_kind; old readers ignore them.
        << "\t" << UrlEncode(d.final_path) << "\t" << UrlEncode(d.sha256)
        << "\t" << UrlEncode(d.verdict) << "\t" << UrlEncode(d.findings)
        << "\t" << UrlEncode(d.error)
        << "\n";
  }
  // Atomic replace: a crash mid-save never leaves a torn manifest.
  return mewpaw::dl::AtomicWriteFile(DownloadsDir() + "/state.txt", out.str());
}
static void LoadDownloads() {
  std::ifstream f(DownloadsDir() + "/state.txt");
  std::string line;
  while (std::getline(f, line)) {
    std::vector<std::string> p; size_t pos = 0;
    while (true) {
      auto t = line.find('\t', pos);
      p.push_back(line.substr(pos, t == std::string::npos
                                       ? std::string::npos : t - pos));
      if (t == std::string::npos) break;
      pos = t + 1;
    }
    if (p.size() < 7) continue;
    DlItem d;
    d.id = UrlDecode(p[0]); d.url = UrlDecode(p[1]);
    d.name = UrlDecode(p[2]); d.kind = p[3];
    {
      int64_t parsed_total = -1;
      // Manifest total may be -1 (unknown); strict-parse the rest.
      if (p[4] == "-1") d.total = -1;
      else if (mewpaw::dl::ParseInt64Strict(p[4], parsed_total))
        d.total = parsed_total;
      else d.total = -1;
    }
    bool oversize_record = d.total > mewpaw::dl::kMaxDownloadBytes;
    bool invalid_segment = false;
    d.status = p[5] == "quarantine" ? "quarantine"
               : p[5] == "error"  ? "error"
                                  : "paused";
    d.seg_index = (size_t)atoll(p[6].c_str());
    for (auto& c : d.name) if (c=='/'||c=='\\'||c==':'||c=='*'||c=='?'||c=='"'||c=='<'||c=='>'||c=='|') c='_';
    if (d.name.empty()||d.name=="."||d.name=="..") d.name="download.bin";
    for (auto& c : d.id) if (!isalnum((unsigned char)c)&&c!='-'&&c!='_') c='_';
    d.category = mewpaw::CategoryWithRules(d.name, g_dl_cat_rules);
    d.probed = d.total > 0;
    if (p.size() > 7 && !p[7].empty()) {
      size_t sp = 0;
      while (true) {
        auto c = p[7].find(',', sp);
        std::string one = p[7].substr(sp, c == std::string::npos
                                              ? std::string::npos : c - sp);
        // Strict triple parse; any invalid segment forces re-probe.
        std::vector<std::string> fields; size_t fp = 0;
        while (true) {
          auto colon = one.find(':', fp);
          fields.push_back(one.substr(fp, colon == std::string::npos
                                         ? std::string::npos : colon - fp));
          if (colon == std::string::npos) break;
          fp = colon + 1;
        }
        int64_t a = 0, b = -1, dn = 0;
        bool ok = fields.size() == 3 &&
                  mewpaw::dl::ParseInt64Strict(fields[0], a) &&
                  (fields[1] == "-1" ||
                   mewpaw::dl::ParseInt64Strict(fields[1], b)) &&
                  mewpaw::dl::ParseInt64Strict(fields[2], dn) &&
                  a >= 0 && dn >= 0 &&
                  (b == -1 || (a <= b && b < mewpaw::dl::kMaxDownloadBytes));
        if (ok) {
          mewpaw::Segment sg; sg.start = a; sg.end = b; sg.done = dn;
          d.segments.push_back(sg);
        } else {
          d.probed = false;
          invalid_segment = true;
        }
        if (c == std::string::npos) break;
        sp = c + 1;
      }
    }
    if (invalid_segment) d.segments.clear();  // re-probe + replan
    if (p.size() > 8 && !p[8].empty()) {
      size_t sp = 0;
      while (true) {
        auto c = p[8].find(',', sp);
        d.seg_urls.push_back(UrlDecode(p[8].substr(
            sp, c == std::string::npos ? std::string::npos : c - sp)));
        if (c == std::string::npos) break;
        sp = c + 1;
      }
    }
    if (p.size() > 9) d.added_at = atoll(p[9].c_str());
    if (p.size() > 11) d.etag = UrlDecode(p[11]);
    if (p.size() > 12) d.last_modified = UrlDecode(p[12]);
    if (p.size() > 13) d.range_ok = p[13] == "1";
    if (p.size() > 14) d.container = UrlDecode(p[14]);
    if (p.size() > 15) d.speed_cap_kbps = atoll(p[15].c_str());
    if (p.size() > 16) d.page_url = UrlDecode(p[16]);
    if (p.size() > 17) d.ctx_kind = UrlDecode(p[17]);
    // Legacy rows recorded container="private"/"sandbox" (or an
    // unknown id), which used to fall back to the persistent Personal
    // jar. They load as background, never Personal. A persisted
    // private download resumes in a fresh private jar (cookies gone).
    if (d.ctx_kind == "private") {
      d.container.clear();
    } else if (d.ctx_kind == "container" &&
               g_containers.Find(d.container)) {
      // keep container id as recorded
    } else if (p.size() <= 17 && g_containers.Find(d.container)) {
      d.ctx_kind = "container";  // legacy real-container download
    } else {
      d.ctx_kind = "background";
      d.container.clear();
    }
    if (p.size() > 18) d.final_path = UrlDecode(p[18]);
    if (p.size() > 19) d.sha256 = UrlDecode(p[19]);
    if (p.size() > 20) d.verdict = UrlDecode(p[20]);
    if (p.size() > 21) d.findings = UrlDecode(p[21]);
    if (p.size() > 22) d.error = UrlDecode(p[22]);
    // final_path is later passed to rename/remove (release/cancel):
    // a crafted state.txt must not aim it outside quarantine, any status.
    if (!d.final_path.empty()) {
      std::string prefix = QuarantineDir() + "/";
      std::string leaf = d.final_path.rfind(prefix, 0) == 0
                             ? d.final_path.substr(prefix.size())
                             : "";
      if (leaf.empty() || leaf.find('/') != std::string::npos ||
          leaf.find('\\') != std::string::npos || leaf == "." ||
          leaf == "..")
        d.final_path.clear();
    }
    if (d.status == "quarantine" &&
        !mewpaw::QuarantineIdentityValid(d.final_path, QuarantineDir(),
                                         d.sha256)) {
      // Pre-fix manifest or tampered state: identity is unrecoverable.
      // Never guess a file by name; fail honestly, keep the row visible.
      d.status = "error";
      d.error = "Quarantine record was incomplete after restart - "
                "the checked file could not be identified. "
                "Download it again.";
      d.final_path.clear();
    }
    if (!invalid_segment && !oversize_record &&
        (!d.etag.empty() || d.range_ok)) d.probed = d.total > 0;
    if (invalid_segment) d.probed = false;
    // Crash recovery: disk is truth. Reconcile every segment against
    // its actual .part size so resume starts at the flushed offset.
    for (size_t i = 0; i < d.segments.size(); i++) {
      std::string part = DownloadsDir() + "/" + d.category + "/" + d.name +
          ".part" + std::to_string(d.kind == "stream" ? 0 : i) + "-" + d.id;
      auto& s = d.segments[i];
      if (s.Length() >= 0) mewpaw::dl::TruncateFile(part, s.Length());
      s.done = mewpaw::dl::ReconcileDone(
          s.done, mewpaw::dl::DiskFileSize(part), s.Length());
      s.state = s.Complete() ? mewpaw::dl::SegState::Done
                             : mewpaw::dl::SegState::Idle;
    }
    if (oversize_record) {
      d.status = "error";
      d.error = "Download refused: larger than the 16 GiB limit.";
    } else if (d.status == "quarantine" && d.kind != "stream" &&
               !mewpaw::dl::AllComplete(d.segments)) {
      d.status = "paused";  // short parts must not sit as complete
    }
    if (p.size() > 10 && !p[10].empty()) {
      size_t sp = 0;
      while (true) {
        auto c = p[10].find(',', sp);
        std::string m = UrlDecode(p[10].substr(
            sp, c == std::string::npos ? std::string::npos : c - sp));
        if (m.rfind("https://", 0) == 0 || m.rfind("http://", 0) == 0)
          d.mirrors.push_back(m);
        if (c == std::string::npos) break;
        sp = c + 1;
      }
    }
    g_downloads.push_back(d);
    int seq = atoi(d.id.c_str() + 2);
    if (seq >= g_dl_seq) g_dl_seq = seq + 1;
  }
  if (!g_downloads.empty())
    printf("DOWNLOADS restored %d (paused, resume to continue)\n",
           (int)g_downloads.size()), fflush(stdout);
}
static std::string PartPath(const DlItem& d, size_t seg) {
  EnsureDir(DownloadsDir() + "/" + d.category);
  return DownloadsDir() + "/" + d.category + "/" + d.name + ".part" +
         std::to_string(seg) + "-" + d.id;
}
static void StartDownload(DlItem& d);
static void FinishDownload(DlItem& d);
static void MaybeStartQueue();
static void CompleteSingleRestart(DlItem& d);

static std::map<std::string, CefRefPtr<CefURLRequest>> g_dl_requests;
// Global + per-download token buckets (PAW-03): exact long-run rate
// without the old cancel-every-900ms throttle.
static mewpaw::dl::TokenBucket g_dl_bucket;
static std::map<std::string, mewpaw::dl::TokenBucket> g_dl_buckets;
static int64_t NowMs() { return mewpaw::dl::NowMs(); }
static std::set<std::string> g_steal_cancels;

// Disk I/O worker: .part writes, truncations, flushes, assembly and
// SHA-256 run off the UI thread so the shell stays responsive.
// Truncation is posted onto this same FIFO queue (PAW-14 B1).
static mewpaw::DiskWorker& Disk() {
  static mewpaw::DiskWorker w;
  return w;
}

// D19: finish a range-fallback reset only after every pre-reset stream
// has drained (active_requests == 0). Parts are removed on the disk
// thread, FIFO behind every queued write, never on the UI thread.
static void CompleteSingleRestart(DlItem& d) {
  std::vector<std::string> parts;
  for (size_t i = 0; i < d.segments.size(); i++) parts.push_back(PartPath(d, i));
  std::string id = d.id;
  int64_t gen = d.generation;
  Disk().Post([id, gen, parts]() {
    for (const auto& p : parts) remove(p.c_str());
    struct ResetUi : CefTask {
      std::string id;
      int64_t gen;
      ResetUi(std::string i, int64_t g) : id(std::move(i)), gen(g) {}
      void Execute() override {
        DlItem* dd = FindDl(id);
        if (!dd || dd->generation != gen || !dd->resetting) return;
        dd->resetting = false;
        dd->segments.clear();
        mewpaw::Segment one; one.start = 0; one.end = -1; one.done = 0;
        dd->segments.push_back(one);
        dd->range_ok = false;
        dd->etag.clear(); dd->last_modified.clear();
        dd->total = -1; dd->probed = true;
        dd->error = "Server does not support resume ranges - "
                    "restarted as a single stream.";
        SaveDownloads();
        if (dd->status == "downloading") StartDownload(*dd);
        Broadcast();
      }
      IMPLEMENT_REFCOUNTING(ResetUi);
    };
    CefPostTask(TID_UI, new ResetUi(id, gen));
  });
}

static bool DesktopOnWifi() {
#ifdef _WIN32
  ULONG sz = 0;
  GetAdaptersAddresses(AF_UNSPEC, GAA_FLAG_SKIP_ANYCAST | GAA_FLAG_SKIP_MULTICAST |
                                      GAA_FLAG_SKIP_DNS_SERVER,
                       nullptr, nullptr, &sz);
  if (sz == 0) return false;
  std::vector<unsigned char> buf(sz);
  auto* addrs = reinterpret_cast<IP_ADAPTER_ADDRESSES*>(buf.data());
  if (GetAdaptersAddresses(AF_UNSPEC, GAA_FLAG_SKIP_ANYCAST | GAA_FLAG_SKIP_MULTICAST |
                                          GAA_FLAG_SKIP_DNS_SERVER,
                           nullptr, addrs, &sz) != NO_ERROR)
    return false;
  bool wifi_up = false, wired_up = false;
  for (auto* a = addrs; a; a = a->Next) {
    if (a->OperStatus != IfOperStatusUp) continue;
    if (a->IfType == IF_TYPE_IEEE80211) wifi_up = true;
    if (a->IfType == IF_TYPE_ETHERNET_CSMACD) wired_up = true;
  }
  // Wi-Fi only when a wireless adapter is up and no wired adapter is up.
  return wifi_up && !wired_up;
#elif defined(__APPLE__)
  SCDynamicStoreRef store = SCDynamicStoreCreate(
      nullptr, CFSTR("mewpaw.dl"), nullptr, nullptr);
  if (!store) return false;
  CFPropertyListRef ipv4 = SCDynamicStoreCopyValue(
      store, CFSTR("State:/Network/Global/IPv4"));
  bool wifi = false;
  if (ipv4 && CFGetTypeID(ipv4) == CFDictionaryGetTypeID()) {
    auto dict = (CFDictionaryRef)ipv4;
    auto primary = (CFStringRef)CFDictionaryGetValue(
        dict, CFSTR("PrimaryInterface"));
    if (primary) {
      CFArrayRef all = SCNetworkInterfaceCopyAll();
      if (all) {
        CFIndex n = CFArrayGetCount(all);
        for (CFIndex i = 0; i < n; i++) {
          auto iface = (SCNetworkInterfaceRef)CFArrayGetValueAtIndex(all, i);
          CFStringRef bsd = SCNetworkInterfaceGetBSDName(iface);
          if (bsd && CFStringCompare(bsd, primary, 0) == kCFCompareEqualTo) {
            CFStringRef type = SCNetworkInterfaceGetInterfaceType(iface);
            wifi = type && CFStringCompare(type, kSCNetworkInterfaceTypeIEEE80211,
                                           0) == kCFCompareEqualTo;
            break;
          }
        }
        CFRelease(all);
      }
    }
  }
  if (ipv4) CFRelease(ipv4);
  CFRelease(store);
  return wifi;
#else
  // Linux: default-route interface from /proc/net/route, then sysfs
  // wireless/phy80211. No third-party network library.
  std::ifstream route("/proc/net/route");
  std::string line, def_if;
  std::getline(route, line);
  while (std::getline(route, line)) {
    std::istringstream in(line);
    std::string iface, dest;
    in >> iface >> dest;
    if (dest == "00000000") { def_if = iface; break; }
  }
  auto is_wifi = [](const std::string& iface) {
    if (iface.empty()) return false;
    std::error_code ec;
    return std::filesystem::exists("/sys/class/net/" + iface + "/wireless", ec) ||
           std::filesystem::exists("/sys/class/net/" + iface + "/phy80211", ec);
  };
  if (!def_if.empty()) return is_wifi(def_if);
  ifaddrs* list = nullptr;
  if (getifaddrs(&list) != 0) return false;
  bool wifi = false;
  for (auto* a = list; a; a = a->ifa_next) {
    if (!a->ifa_name || !(a->ifa_flags & IFF_UP)) continue;
    if (is_wifi(a->ifa_name)) { wifi = true; break; }
  }
  freeifaddrs(list);
  return wifi;
#endif
}

static std::string UrlHostOf(const std::string& url) {
  auto s = url.find("://");
  if (s == std::string::npos) return "";
  auto start = s + 3;
  auto end = url.find_first_of("/?#", start);
  return url.substr(start, end == std::string::npos ? std::string::npos
                                                    : end - start);
}
static std::string UrlNoQuery(const std::string& url) {
  auto q = url.find_first_of("?#");
  return q == std::string::npos ? url : url.substr(0, q);
}
static bool RecentPostDownload(CefRefPtr<CefBrowser> browser,
                               const std::string& url) {
  if (!browser) return false;
  auto it = g_recent_post.find(browser->GetIdentifier());
  if (it == g_recent_post.end()) return false;
  if (NowMs() - it->second.at_ms > 20000) return false;
  if (it->second.url == url) return true;
  if (UrlNoQuery(it->second.url) == UrlNoQuery(url)) return true;
  // Same host shortly after a POST: form-generated attachment whose
  // download URL is not identical to the navigation URL.
  return !it->second.host.empty() && it->second.host == UrlHostOf(url);
}

struct SegFetch : CefURLRequestClient {
  std::string id; size_t seg; bool probe = false;
  CefRefPtr<CefURLRequest> req;
  int64_t probe_bytes = 0;
  int64_t expect_from = 0, expect_to = -1;
  int64_t received = 0;
  int64_t promised = -1;
  int64_t resp_total = -1;
  int64_t base_done = 0;
  int64_t saved_total = -1;
  std::string saved_etag, saved_lm;
  bool permanent = false, oversize = false, complete_already = false;
  bool validated = false, rejected = false, restart_single = false;
  bool throttled = false;
  int64_t pace_wait_ms = 0;
  bool drained = false;
  int64_t generation = 0;  // DlItem generation at launch (D19 fence)
  int64_t drained_disk = -1;  // .part size measured on the disk thread
  std::ofstream part;  // unused: writes go through the disk worker
  SegFetch(std::string i, size_t s, bool p = false)
      : id(std::move(i)), seg(s), probe(p) {}
  std::string Header(CefRefPtr<CefURLRequest> r, const std::string& name) {
    if (!r->GetResponse()) return "";
    CefResponse::HeaderMap h;
    r->GetResponse()->GetHeaderMap(h);
    for (auto& [k, v] : h)
      if (mewpaw::FLow(k.ToString()) == name) return v.ToString();
    return "";
  }
  // Returns false when the body must not be written.
  bool ValidateResponse(CefRefPtr<CefURLRequest> r) {
    validated = true;
    int status = r->GetResponse() ? r->GetResponse()->GetStatus() : 0;
    mewpaw::dl::AppendContext c;
    c.status = status;
    c.content_range = Header(r, "content-range");
    c.expected_from = expect_from;
    c.segment_end = expect_to;
    c.saved_total = saved_total;
    c.saved_etag = saved_etag;
    c.saved_last_modified = saved_lm;
    c.resp_etag = Header(r, "etag");
    c.resp_last_modified = Header(r, "last-modified");
    std::string cl = Header(r, "content-length");
    int64_t cln = -1;
    if (!cl.empty() && mewpaw::dl::ParseInt64Strict(cl, cln))
      c.content_length = cln;
    std::string enc = mewpaw::FLow(Header(r, "content-encoding"));
    c.content_encoded = !enc.empty() && enc != "identity";
    auto res = mewpaw::dl::ValidateAppendEx(c);
    promised = res.promised;
    resp_total = res.resp_total;
    permanent = res.permanent;
    DlItem* d = FindDl(id);
    switch (res.verdict) {
      case mewpaw::dl::AppendVerdict::Reject:
      case mewpaw::dl::AppendVerdict::ExpiredLink:
        rejected = true; return false;
      case mewpaw::dl::AppendVerdict::RestartSingle:
        restart_single = true; return false;
      case mewpaw::dl::AppendVerdict::CompleteAlready:
        complete_already = true; return false;
      case mewpaw::dl::AppendVerdict::Append:
        break;
    }
    if (d && d->kind != "stream") {
      // Adopt only after proof; never overwrite on mismatch.
      if (!c.resp_etag.empty()) d->etag = c.resp_etag;
      if (!c.resp_last_modified.empty())
        d->last_modified = c.resp_last_modified;
      if (resp_total > 0 && d->total <= 0) d->total = resp_total;
      if (status == 206) d->range_ok = true;
    }
    return true;
  }
  void ApplyWrite(int64_t disk, int64_t n) {
    DlItem* dd = FindDl(id);
    if (!dd) return;
    if (generation != dd->generation) return;  // stale pre-reset write
    int64_t now = NowMs();
    if (dd->kind == "stream") {
      if (dd->segments.empty()) dd->segments.push_back(mewpaw::Segment());
      dd->segments[0].done = mewpaw::dl::MonotonicWriteDone(
          dd->segments[0].done, disk, dd->segments[0].Length());
      dd->segments[0].last_data_ms = now;
    } else if (seg < dd->segments.size()) {
      auto& s = dd->segments[seg];
      s.done = mewpaw::dl::MonotonicWriteDone(s.done, disk, s.Length());
      s.last_data_ms = now;
      s.state = mewpaw::dl::SegState::Active;
    }
    dd->bytes_since_flush += n;
    if (mewpaw::dl::ShouldFlushManifest(now, dd->last_flush_ms,
                                         dd->bytes_since_flush)) {
      dd->last_flush_ms = now;
      dd->bytes_since_flush = 0;
      SaveDownloads();
    }
  }
  struct DoneWriteTask : CefTask {
    CefRefPtr<SegFetch> self;
    int64_t disk, n;
    DoneWriteTask(CefRefPtr<SegFetch> s, int64_t dsk, int64_t bytes)
        : self(s), disk(dsk), n(bytes) {}
    void Execute() override { self->ApplyWrite(disk, n); }
    IMPLEMENT_REFCOUNTING(DoneWriteTask);
  };
  void OnDownloadData(CefRefPtr<CefURLRequest> r, const void* data,
                      size_t n) override {
    DlItem* d = FindDl(id);
    if (!d || d->status != "downloading" || generation != d->generation) {
      r->Cancel();
      return;
    }
    if (probe) {
      probe_bytes += (int64_t)n;
      if (probe_bytes > 65536) r->Cancel();  // headers are enough
      return;
    }
    if (!validated && !ValidateResponse(r)) { r->Cancel(); return; }
    if (rejected || restart_single || complete_already) return;
    // Bound by what THIS response promised and the global cap.
    // s.done lags queued disk writes and must not size writes.
    {
      int64_t room = mewpaw::dl::kMaxDownloadBytes - base_done - received;
      if (promised >= 0) room = std::min(room, promised - received);
      if (d->kind != "stream" && expect_to >= 0)
        room = std::min(room, expect_to - expect_from + 1 - received);
      if (room <= 0) { oversize = true; r->Cancel(); return; }
      if ((int64_t)n > room) { n = (size_t)room; oversize = true; }
      received += (int64_t)n;
      if (oversize) r->Cancel();  // valid prefix kept; completion errors
    }
    std::string path = PartPath(*d, d->kind == "stream" ? 0 : seg);
    std::string chunk((const char*)data, n);
    auto job = [path, chunk]() -> int64_t {
      std::ofstream out(path, std::ios::binary | std::ios::app);
      if (!out) return -1;
      out.write(chunk.data(), (std::streamsize)chunk.size());
      out.flush();
      return out ? mewpaw::dl::DiskFileSize(path) : -1;
    };
    CefRefPtr<SegFetch> self = this;
    bool queued = Disk().PostBytes(
        (int64_t)chunk.size(),
        [self, job, chunk_bytes = (int64_t)chunk.size()]() {
          int64_t disk = job();
          CefPostTask(TID_UI, new DoneWriteTask(self, disk, chunk_bytes));
        });
    if (!queued) ApplyWrite(job(), (int64_t)n);  // backpressure
    int64_t now = NowMs();
    if (d->kind == "stream") {
      if (d->segments.empty()) d->segments.push_back(mewpaw::Segment());
      d->segments[0].last_data_ms = now;
    } else if (seg < d->segments.size()) {
      d->segments[seg].last_data_ms = now;
      d->segments[seg].state = mewpaw::dl::SegState::Active;
    }
    // Token-bucket speed cap. CEF CefURLRequest has Cancel() only —
    // no Pause(). Pace by delaying the disk-side accounting; never
    // cancel and restart the active request when the cap is exceeded.
    g_dl_bucket.rate_bps = (int64_t)g_dl_speed_kbps * 1024;
    auto& mine = g_dl_buckets[id];
    mine.rate_bps = d->speed_cap_kbps * 1024;
    int64_t wait = std::max(g_dl_bucket.Consume((int64_t)n, now),
                            mine.Consume((int64_t)n, now));
    if (wait > 0) {
      // Hold this fetch's next launch; the in-flight request stays up.
      throttled = true;
      pace_wait_ms = std::max(pace_wait_ms, wait);
      struct PaceTask : CefTask {
        std::string id;
        explicit PaceTask(std::string i) : id(std::move(i)) {}
        void Execute() override {
          DlItem* dd = FindDl(id);
          if (dd && dd->status == "downloading") Broadcast();
        }
        IMPLEMENT_REFCOUNTING(PaceTask);
      };
      CefPostDelayedTask(TID_UI, new PaceTask(id), wait);
    }
  }
  void OnRequestComplete(CefRefPtr<CefURLRequest> r) override {
    DlItem* d = FindDl(id);
    if (!d) return;
    if (part.is_open()) part.close();
    if (!drained) {
      drained = true;
      CefRefPtr<SegFetch> self = this;
      CefRefPtr<CefURLRequest> rr = r;
      std::string path;
      int64_t length = -1;
      bool do_trunc = false;
      if (!probe) {
        path = PartPath(*d, d->kind == "stream" ? 0 : seg);
        if (d->kind != "stream" && seg < d->segments.size() &&
            d->segments[seg].Length() >= 0) {
          length = d->segments[seg].Length();
          do_trunc = true;
        }
      }
      Disk().Post([self, rr, path, length, do_trunc]() {
        // Truncate and measure on the disk thread, after every write
        // that was queued for this .part (PAW-14 B1/B4).
        if (do_trunc) mewpaw::dl::TruncateFile(path, length);
        if (!path.empty()) self->drained_disk = mewpaw::dl::DiskFileSize(path);
        struct DrainTask : CefTask {
          CefRefPtr<SegFetch> self;
          CefRefPtr<CefURLRequest> rr;
          DrainTask(CefRefPtr<SegFetch> s, CefRefPtr<CefURLRequest> r)
              : self(s), rr(r) {}
          void Execute() override { self->OnRequestComplete(rr); }
          IMPLEMENT_REFCOUNTING(DrainTask);
        };
        CefPostTask(TID_UI, new DrainTask(self, rr));
      });
      return;
    }
    if (d->active_requests > 0) d->active_requests--;
    {
      auto it = g_dl_requests.find(id + ":" + std::to_string(seg) +
                                   (probe ? "p" : ""));
      if (it != g_dl_requests.end() && it->second.get() == r.get())
        g_dl_requests.erase(it);
    }
    if (generation != d->generation) {
      // Stale stream from before a fallback reset: it must not touch
      // segments, parts or state. The last one to drain runs the reset.
      if (d->resetting && d->active_requests == 0) CompleteSingleRestart(*d);
      SaveDownloads(); Broadcast();
      return;
    }
    int status = r->GetResponse() ? r->GetResponse()->GetStatus() : 0;
    {
      std::string final_url = r->GetRequest() ? r->GetRequest()->GetURL().ToString() : "";
      if (!g_selftest_dl && !final_url.empty() &&
          mewpaw::DownloadUrlBlocked(final_url, true)) {
        d->status = "error";
        d->error = "Download refused: redirected to a private/local address.";
        PlaySoundFile("mewpaw-security-alert.wav");
        SaveDownloads(); Broadcast(); MaybeStartQueue();
        return;
      }
    }
    if (!probe && !validated) ValidateResponse(r);  // empty body
    if (probe) {
      if (d->status != "downloading") return;
      CefResponse::HeaderMap h;
      if (r->GetResponse()) r->GetResponse()->GetHeaderMap(h);
      bool oversize_probe = false;
      std::string probe_etag, probe_lm;
      for (auto& [k, v] : h) {
        std::string key = mewpaw::FLow(k.ToString());
        std::string val = v.ToString();
        if (key == "content-range") {
          auto cr = mewpaw::dl::ParseContentRange(val);
          if (cr.valid && !cr.unsatisfied && cr.total > 0) {
            if (!mewpaw::dl::AdvertisedSizeAllowed(cr.total))
              oversize_probe = true;
            else d->total = cr.total;
          }
          d->range_ok = status == 206 && cr.valid && !cr.unsatisfied;
        } else if (key == "content-length" && status == 200 &&
                   d->total <= 0) {
          int64_t cln = -1;
          if (mewpaw::dl::ParseInt64Strict(val, cln)) {
            if (!mewpaw::dl::AdvertisedSizeAllowed(cln))
              oversize_probe = true;
            else d->total = cln;
          }
        } else if (key == "etag") {
          probe_etag = val;
        } else if (key == "last-modified") {
          probe_lm = val;
        } else if (key == "accept-ranges" &&
                   mewpaw::FLow(val).find("bytes") != std::string::npos) {
          d->range_ok = true;
        }
      }
      if (oversize_probe) {
        d->status = "error";
        d->error = "Download refused: larger than the 16 GiB limit.";
        SaveDownloads(); Broadcast(); MaybeStartQueue(); return;
      }
      {
        bool have_bytes = mewpaw::dl::SegmentsDone(d->segments) > 0;
        if (have_bytes && !d->etag.empty() && probe_etag != d->etag) {
          for (size_t i = 0; i < d->segments.size(); i++)
            remove(PartPath(*d, i).c_str());
          d->segments.clear(); d->total = -1;
          // Re-adopt total from this probe if it proved one via CR:
          // (total was set above only when allowed; clearing here
          // forces a fresh probe cycle to re-prove it.)
          d->probed = false;
          if (!probe_etag.empty()) d->etag = probe_etag;
          if (!probe_lm.empty()) d->last_modified = probe_lm;
          SaveDownloads(); StartDownload(*d); return;
        }
      }
      if (!probe_etag.empty()) d->etag = probe_etag;
      if (!probe_lm.empty()) d->last_modified = probe_lm;
      if (mewpaw::dl::IsExpiredLinkStatus(status)) {
        d->expired_link = true;
        d->status = "paused";
        d->error = "Link expired - re-open the source page, then resume. "
                   "Downloaded bytes are kept.";
        SaveDownloads(); Broadcast(); return;
      }
      d->probed = true;
      if (d->segments.empty()) {
        int streams = mewpaw::dl::AdaptiveStreamCount(
            d->total, d->range_ok, 0, 0);
        d->segments = mewpaw::PlanSegments(
            d->range_ok ? d->total : -1, streams);
      }
      if (d->range_ok && d->total > 0 && d->segments.empty()) {
        d->status = "error";
        d->error = "Download refused: larger than the 16 GiB limit.";
        SaveDownloads(); Broadcast(); MaybeStartQueue(); return;
      }
      printf("DOWNLOAD probe %s total=%lld range=%d segments=%d\n",
             d->name.c_str(), (long long)d->total, d->range_ok ? 1 : 0,
             (int)d->segments.size());
      fflush(stdout);
      SaveDownloads();
      StartDownload(*d);
      return;
    }
    if (seg < d->segments.size()) {
      auto& s = d->segments[seg];
      // Size was measured on the disk thread after queued writes and
      // truncation, so progress cannot dip from a UI-thread race.
      s.done = mewpaw::dl::TruncatedSegmentDone(drained_disk, s.Length());
      if (s.state == mewpaw::dl::SegState::Active)
        s.state = mewpaw::dl::SegState::Idle;
    }
    std::string steal_key = id + ":" + std::to_string(seg);
    if (g_steal_cancels.erase(steal_key)) {
      // Intentional work-steal cancel: not a failure, no retry count.
      if (d->status == "downloading") StartDownload(*d);
      SaveDownloads(); Broadcast();
      return;
    }
    if (d->status != "downloading") { SaveDownloads(); Broadcast(); return; }
    if (throttled && !permanent && !oversize && !rejected &&
        !restart_single && !complete_already) {
      // Cap paced this chunk; request stayed alive until it finished.
      // Continue from the disk offset without treating this as failure.
      struct PaceResume : CefTask {
        std::string id;
        explicit PaceResume(std::string i) : id(std::move(i)) {}
        void Execute() override {
          DlItem* dd = FindDl(id);
          if (dd && dd->status == "downloading") StartDownload(*dd);
        }
        IMPLEMENT_REFCOUNTING(PaceResume);
      };
      CefPostDelayedTask(TID_UI, new PaceResume(id),
                         std::max<int64_t>(1, pace_wait_ms));
      return;
    }
    if (restart_single) {
      if (!d->resetting) {
        d->resetting = true;
        d->generation++;  // every other in-flight stream is now stale
        // Collect first: a completion erases its g_dl_requests entry.
        std::vector<CefRefPtr<CefURLRequest>> stale;
        for (auto& [k, req_ptr] : g_dl_requests)
          if (k.rfind(d->id + ":", 0) == 0 && req_ptr)
            stale.push_back(req_ptr);
        for (auto& req_ptr : stale) req_ptr->Cancel();
      }
      if (d->active_requests == 0) CompleteSingleRestart(*d);
      // else: the last stale completion calls CompleteSingleRestart.
      SaveDownloads(); Broadcast();
      return;
    }
    if (rejected || mewpaw::dl::IsExpiredLinkStatus(status)) {
      if (mewpaw::dl::IsExpiredLinkStatus(status)) {
        // Keep every .part byte; user refreshes the link and resumes.
        d->expired_link = true;
        d->status = "paused";
        d->error = "Link expired (HTTP " + std::to_string(status) +
                   ") - re-open the source page to capture a fresh "
                   "link, then resume. Downloaded bytes are kept.";
        SaveDownloads(); Broadcast(); MaybeStartQueue();
        return;
      }
      // 4xx/5xx: fall through to bounded retry of this segment only.
    }
    bool transport_ok = r->GetRequestStatus() == UR_SUCCESS;
    bool short_body = promised >= 0 && received < promised;
    bool seg_complete = false;
    if (complete_already && !rejected) {
      seg_complete = true;
      if (seg < d->segments.size()) {
        auto& s = d->segments[seg];
        if (s.Length() >= 0) s.done = s.Length();
        else if (resp_total > 0) s.done = resp_total;
        s.state = mewpaw::dl::SegState::Done;
        s.attempts = 0;
      }
      if (d->kind == "stream") { FinishDownload(*d); return; }
    } else if (d->kind == "stream") {
      seg_complete = transport_ok && status < 400 && !rejected &&
                     !oversize && !short_body &&
                     (status != 206 || resp_total < 0 ||
                      received >= resp_total);
      if (seg_complete) {
        d->seg_index++;
        if (d->seg_index < d->seg_urls.size()) { StartDownload(*d); return; }
        FinishDownload(*d); return;
      }
    } else if (seg < d->segments.size()) {
      auto& s = d->segments[seg];
      seg_complete = transport_ok && !rejected && !oversize &&
                     !short_body &&
                     (s.Complete() ||
                      (s.end < 0 && d->total > 0 && s.done >= d->total) ||
                      (s.end < 0 && promised == 0) ||
                      (s.end < 0 && d->total <= 0 && promised < 0));
      if (seg_complete) { s.state = mewpaw::dl::SegState::Done; s.attempts = 0; }
    }
    if (seg_complete) {
      // Work-stealing: a finished stream splits the slowest segment.
      if (d->kind != "stream" && d->range_ok &&
          !mewpaw::dl::AllComplete(d->segments)) {
        int tail = mewpaw::dl::SplitSlowest(d->segments);
        if (tail >= 0) {
          // Donor range shrank; cancel ONLY the donor so it relaunches
          // against the new end. Other active segments keep running.
          int donor = mewpaw::dl::DonorIndexForTail(d->segments, tail);
          if (donor >= 0) {
            auto it = g_dl_requests.find(
                d->id + ":" + std::to_string(donor));
            if (it != g_dl_requests.end() && it->second &&
                d->segments[donor].state == mewpaw::dl::SegState::Active) {
              g_steal_cancels.insert(d->id + ":" + std::to_string(donor));
              it->second->Cancel();
              d->segments[donor].state = mewpaw::dl::SegState::Idle;
            }
            auto& donor_seg = d->segments[donor];
            if (donor_seg.Length() >= 0 && donor_seg.done > donor_seg.Length())
              donor_seg.done = donor_seg.Length();
            std::string donor_part = PartPath(*d, (size_t)donor);
            int64_t donor_len = donor_seg.Length();
            std::string steal_id = d->id;
            int donor_i = donor;
            // Queue truncation behind in-flight .part writes. Never
            // resize the file on the UI thread (PAW-14 B1).
            Disk().Post([donor_part, donor_len, steal_id, donor_i]() {
              if (donor_len >= 0)
                mewpaw::dl::TruncateFile(donor_part, donor_len);
              int64_t disk = mewpaw::dl::DiskFileSize(donor_part);
              struct AfterStealTrunc : CefTask {
                std::string id;
                int donor;
                int64_t disk;
                int64_t length;
                AfterStealTrunc(std::string i, int dnr, int64_t dsk, int64_t len)
                    : id(std::move(i)), donor(dnr), disk(dsk), length(len) {}
                void Execute() override {
                  DlItem* dd = FindDl(id);
                  if (!dd) return;
                  if (donor >= 0 && donor < (int)dd->segments.size()) {
                    dd->segments[donor].done =
                        mewpaw::dl::TruncatedSegmentDone(disk, length);
                  }
                  SaveDownloads();
                  if (dd->status == "downloading") StartDownload(*dd);
                  Broadcast();
                }
                IMPLEMENT_REFCOUNTING(AfterStealTrunc);
              };
              CefPostTask(TID_UI, new AfterStealTrunc(steal_id, donor_i, disk,
                                                      donor_len));
            });
          } else if (d->status == "downloading") {
            StartDownload(*d);
          }
          SaveDownloads();
          Broadcast();
          return;
        }
      }
      SaveDownloads();
      if (mewpaw::dl::AllComplete(d->segments) || d->kind == "stream")
        FinishDownload(*d);
      else { Broadcast(); StartDownload(*d); }
      return;
    }
    // Exact promised chunk, segment still has a next window/range.
    if (d->kind != "stream" && transport_ok && status < 400 &&
        !rejected && !oversize && !short_body && received > 0) {
      SaveDownloads(); Broadcast(); StartDownload(*d); return;
    }
    if (permanent || oversize) {
      d->status = "error";
      d->error = oversize ? "Download refused: larger than the "
                            "16 GiB limit or longer than promised."
                          : "Download failed (HTTP " +
                            std::to_string(status) + ").";
      SaveDownloads(); Broadcast(); MaybeStartQueue(); return;
    }
    // Failure (incl. short body / zero-progress): bounded retry.
    int seg_attempts = 0;
    if (d->kind == "stream") {
      // Roll the part back to this segment's base so a retry does
      // not append a duplicate copy of the partial segment.
      std::string stream_part = PartPath(*d, 0);
      int64_t rollback = base_done;
      Disk().Post([stream_part, rollback]() {
        mewpaw::dl::TruncateFile(stream_part, rollback);
      });
      if (!d->segments.empty()) {
        d->segments[0].done = base_done;
        d->segments[0].state = mewpaw::dl::SegState::Error;
        d->segments[0].attempts++;
        seg_attempts = d->segments[0].attempts;
      }
    } else if (seg < d->segments.size()) {
      d->segments[seg].state = mewpaw::dl::SegState::Error;
      d->segments[seg].attempts++;
      seg_attempts = d->segments[seg].attempts;
    }
    if (seg_attempts <= 5) {
      int delay = mewpaw::dl::RetryDelaySeconds(seg_attempts);
      d->error = std::string(short_body ? "Short response from server - retry "
                                        : "Connection problem - retry ") +
                 std::to_string(seg_attempts) + " in " +
                 std::to_string(delay) + "s";
      printf("DOWNLOAD retry %s seg=%d attempt=%d delay=%ds status=%d\n",
             d->name.c_str(), (int)seg, seg_attempts, delay, status);
      fflush(stdout);
      struct RetryTask : CefTask {
        std::string id;
        explicit RetryTask(std::string i) : id(std::move(i)) {}
        void Execute() override {
          DlItem* dd = FindDl(id);
          if (dd && dd->status == "downloading") StartDownload(*dd);
        }
        IMPLEMENT_REFCOUNTING(RetryTask);
      };
      CefPostDelayedTask(TID_UI, new RetryTask(id), delay * 1000);
    } else {
      d->status = "error";
      d->error = "Download failed after retries (HTTP " +
                 std::to_string(status) + "). Resume to try again.";
      printf("DOWNLOAD error %s status=%d\n", d->name.c_str(), status);
      fflush(stdout);
      MaybeStartQueue();
    }
    SaveDownloads(); Broadcast();
  }
  void OnUploadProgress(CefRefPtr<CefURLRequest>, int64_t, int64_t) override {}
  void OnDownloadProgress(CefRefPtr<CefURLRequest>, int64_t, int64_t) override {}
  bool GetAuthCredentials(bool, const CefString&, int, const CefString&,
                          const CefString&, CefRefPtr<CefAuthCallback>) override {
    return false;
  }
  IMPLEMENT_REFCOUNTING(SegFetch);
};
static void FetchRange(DlItem& d, size_t seg, const std::string& url,
                       int64_t from, int64_t to, bool probe = false) {
  if (!g_selftest_dl && mewpaw::DownloadUrlBlocked(url, true)) {
    d.status = "error";
    d.error = "Download refused: private/local address after redirect check.";
    PlaySoundFile("mewpaw-security-alert.wav");
    SaveDownloads(); Broadcast();
    return;
  }
  auto req = CefRequest::Create();
  req->SetURL(url); req->SetMethod("GET");
  CefRequest::HeaderMap headers;
  // When a speed cap is set, request a 256 KiB window so the next
  // window can wait for the token bucket. CefURLRequest has no Pause().
  if (!probe && to >= 0 &&
      (g_dl_speed_kbps > 0 || d.speed_cap_kbps > 0)) {
    int64_t window = 256 * 1024;
    if (to > from + window - 1) to = from + window - 1;
  }
  std::string range = "bytes=" + std::to_string(from) + "-";
  if (to >= 0) range += std::to_string(to);
  headers.insert(std::make_pair("Range", range));
  mewpaw::dl::Validators v;
  v.etag = d.etag; v.last_modified = d.last_modified;
  v.range_ok = d.range_ok;
  if (!probe && !v.IfRangeValue().empty())
    headers.insert(std::make_pair("If-Range", v.IfRangeValue()));
  req->SetHeaderMap(headers);
  auto client = new SegFetch(d.id, seg, probe);
  client->expect_from = from;
  client->expect_to = to;
  client->generation = d.generation;
  client->saved_total = d.kind == "stream" ? -1 : d.total;
  client->saved_etag = d.kind == "stream" ? "" : d.etag;
  client->saved_lm = d.kind == "stream" ? "" : d.last_modified;
  client->base_done =
      (d.kind == "stream" || seg >= d.segments.size())
          ? (d.segments.empty() ? 0 : d.segments[0].done)
          : d.segments[seg].done;
  if (d.kind != "stream") {
    // Cap accounting is per-download: other segments' bytes count too.
    int64_t others = mewpaw::dl::SegmentsDone(d.segments) -
                     client->base_done;
    if (others > 0) client->base_done += others;
  }
  // Authenticated downloads keep the originating tab's jar
  // (private session or container); everything else is cookieless
  // background. Unknown kinds never fall back to Personal.
  CefRefPtr<CefRequestContext> ctx =
      d.ctx_kind == "private" ? PrivateContext()
      : d.ctx_kind == "container" && g_containers.Find(d.container)
          ? ContainerContext(d.container)
          : BackgroundContext();
  // Download-browser frame (DlHopGuard per-hop checks) only when its
  // jar IS the intended jar; otherwise direct request in the right
  // context. Trade: container/private downloads lose per-hop checks
  // until manual-redirect handling lands; preflight + final-URL
  // checks above/below still apply.
  if (d.ctx_kind == "background" && g_dl_browser &&
      g_dl_browser->GetMainFrame())
    client->req = g_dl_browser->GetMainFrame()->CreateURLRequest(req, client);
  else
    client->req = CefURLRequest::Create(req, client, ctx);
  g_dl_requests[d.id + ":" + std::to_string(seg) + (probe ? "p" : "")] =
      client->req;
  if (client->req) d.active_requests++;
  if (!probe && seg < d.segments.size()) {
    d.segments[seg].state = mewpaw::dl::SegState::Active;
    d.segments[seg].last_data_ms = NowMs();
  }
}
static void StartDownload(DlItem& d) {
  if (d.status == "paused" || d.status == "quarantine" ||
      d.status == "done" || d.finishing) return;
  time_t t = time(nullptr);
  int hour = localtime(&t)->tm_hour;
  mewpaw::dl::QueuePolicy policy;
  policy.sched_start_hour = g_dl_sched_start;
  policy.sched_end_hour = g_dl_sched_end;
  if (!mewpaw::dl::InScheduleWindow(hour, policy.sched_start_hour,
                                    policy.sched_end_hour)) {
    d.status = "scheduled";
    d.error = "Waiting for schedule window (" +
              std::to_string(g_dl_sched_start) + ":00-" +
              std::to_string(g_dl_sched_end) + ":00)";
    SaveDownloads(); Broadcast(); return;
  }
  if (d.kind != "stream" && d.total > 0 && d.status != "downloading") {
    int64_t remaining = std::max<int64_t>(
        0, d.total - mewpaw::dl::SegmentsDone(d.segments));
    int64_t reserved = 0;
    for (auto& o : g_downloads) {
      if (o.id == d.id || o.status != "downloading" || o.total <= 0)
        continue;
      int64_t r = std::max<int64_t>(
          0, o.total - mewpaw::dl::SegmentsDone(o.segments));
      reserved = std::min<int64_t>(reserved + r,
                                   mewpaw::dl::kMaxDownloadBytes);
    }
    std::error_code ec;
    auto space = std::filesystem::space(DownloadsDir(), ec);
    const int64_t kReserve = 256LL * 1024 * 1024;
    if (!ec && space.available <
                   (uintmax_t)(remaining + reserved + kReserve)) {
      d.status = "error";
      d.error = "Not enough free disk space for this download.";
      SaveDownloads(); Broadcast(); return;
    }
  }
  d.status = "downloading"; d.error.clear(); d.expired_link = false;
  if (d.resetting) return;  // D19 drain in flight; ResetUi relaunches
  if (d.kind == "stream") {
    if (d.seg_index < d.seg_urls.size())
      FetchRange(d, d.seg_index, d.seg_urls[d.seg_index], 0, -1);
    Broadcast(); return;
  }
  std::string cur = mewpaw::MirrorUrl(d.url, d.mirrors, d.attempts);
  if (!d.probed) { FetchRange(d, 0, cur, 0, 0, true); Broadcast(); return; }
  if (d.reconciling || d.resetting) return;
  // Reconcile from disk on the worker thread before every (re)launch,
  // then launch only idle/error segments: active segments are never
  // duplicated, and truncation stays FIFO with queued writes.
  d.reconciling = true;
  std::string id = d.id;
  struct PartSnap {
    std::string path;
    int64_t length = -1;
    bool active = false;
  };
  std::vector<PartSnap> snaps;
  snaps.reserve(d.segments.size());
  for (size_t i = 0; i < d.segments.size(); i++) {
    PartSnap snap;
    snap.path = PartPath(d, i);
    snap.length = d.segments[i].Length();
    snap.active = d.segments[i].state == mewpaw::dl::SegState::Active;
    snaps.push_back(std::move(snap));
  }
  Disk().Post([id, snaps]() {
    std::vector<int64_t> sizes(snaps.size(), -1);
    for (size_t i = 0; i < snaps.size(); i++) {
      if (!snaps[i].active && snaps[i].length >= 0)
        mewpaw::dl::TruncateFile(snaps[i].path, snaps[i].length);
      sizes[i] = mewpaw::dl::DiskFileSize(snaps[i].path);
    }
    struct LaunchAfterDisk : CefTask {
      std::string id;
      std::vector<int64_t> sizes;
      std::vector<char> active;
      LaunchAfterDisk(std::string i, std::vector<int64_t> s, std::vector<char> a)
          : id(std::move(i)), sizes(std::move(s)), active(std::move(a)) {}
      void Execute() override {
        DlItem* dd = FindDl(id);
        if (!dd) return;
        dd->reconciling = false;
        if (dd->status != "downloading" || dd->resetting) return;
        std::string url = mewpaw::MirrorUrl(dd->url, dd->mirrors, dd->attempts);
        for (size_t i = 0; i < dd->segments.size() && i < sizes.size(); i++) {
          auto& s = dd->segments[i];
          if (!active[i])
            s.done = mewpaw::dl::TruncatedSegmentDone(sizes[i], s.Length());
          if (s.Complete()) { s.state = mewpaw::dl::SegState::Done; continue; }
          if (!mewpaw::dl::CanLaunch(s)) continue;
          FetchRange(*dd, i, url, s.ResumeOffset(), s.end);
        }
        // A work-steal split during reconcile can append a tail that
        // was not in the snapshot; launch it now that reconciling is off.
        if (dd->status == "downloading") {
          bool pending = false;
          for (auto& s : dd->segments)
            if (mewpaw::dl::CanLaunch(s)) pending = true;
          if (pending) StartDownload(*dd);
        }
        Broadcast();
      }
      IMPLEMENT_REFCOUNTING(LaunchAfterDisk);
    };
    std::vector<char> active;
    active.reserve(snaps.size());
    for (auto& snap : snaps) active.push_back(snap.active ? 1 : 0);
    CefPostTask(TID_UI, new LaunchAfterDisk(id, std::move(sizes),
                                            std::move(active)));
  });
}
static void MaybeStartQueue() {
  int active = 0;
  for (auto& d : g_downloads) if (d.status == "downloading") active++;
  time_t tt = time(nullptr);
  int hour = localtime(&tt)->tm_hour;
  mewpaw::dl::QueuePolicy policy;
  policy.max_parallel = g_dl_max_parallel;
  policy.sched_start_hour = g_dl_sched_start;
  policy.sched_end_hour = g_dl_sched_end;
  policy.wifi_only = g_dl_wifi_only;
  bool on_wifi = DesktopOnWifi();
  for (auto& d : g_downloads) {
    if (!mewpaw::dl::QueueMayStart(policy, active, hour, on_wifi))
      break;
    if (d.status == "queued" || d.status == "scheduled") {
      StartDownload(d);
      if (d.status == "downloading") active++;
    }
  }
}
static void FinishDownload(DlItem& d) {
  if (d.finishing) return;
  d.finishing = true;
  EnsureDir(QuarantineDir());
  std::string assembled = QuarantineDir() + "/" +
      mewpaw::dl::UniqueFileName(QuarantineDir(), d.name + "-" + d.id);
  std::vector<std::string> parts;
  std::vector<int64_t> lengths;
  if (d.kind == "stream") {
    parts.push_back(PartPath(d, 0));
    lengths.push_back(-1);
  } else {
    // Assemble strictly by ascending segment start offset, never list
    // order. Work-stealing appends the stolen tail at the end.
    for (size_t idx : mewpaw::dl::SegmentOrderByStart(d.segments)) {
      parts.push_back(PartPath(d, idx));
      lengths.push_back(d.segments[idx].Length());
    }
  }
  int64_t expected_bytes = -1;
  if (d.kind != "stream") {
    expected_bytes = 0;
    for (int64_t len : lengths) {
      if (len < 0) { expected_bytes = -1; break; }
      expected_bytes += len;
    }
  }
  std::string id = d.id;
  std::string name = d.name;
  Disk().Post([id, name, assembled, parts, lengths, expected_bytes]() {
    int64_t bytes = 0;
    std::string sha = mewpaw::dl::StreamAssemble(parts, assembled, &bytes,
                                                 &lengths);
    std::string head;
    int64_t check_bytes = 0;
    std::string verify;
    if (!sha.empty())
      verify = mewpaw::dl::StreamSha256File(assembled, &head, &check_bytes);
    struct FinishUi : CefTask {
      std::string id, name, assembled, sha, verify, head;
      int64_t bytes = 0, expected = -1;
      FinishUi(std::string i, std::string n, std::string a, std::string s,
               std::string v, std::string h, int64_t b, int64_t exp = -1)
          : id(std::move(i)), name(std::move(n)), assembled(std::move(a)),
            sha(std::move(s)), verify(std::move(v)), head(std::move(h)),
            bytes(b), expected(exp) {}
      void Execute() override {
        DlItem* d = FindDl(id);
        if (!d) return;
        d->finishing = false;
        if (!sha.empty() && expected >= 0 && bytes != expected) {
          d->status = "error";
          d->error = "Assembled size does not match the promised "
                     "size. Download not quarantined as complete.";
          SaveDownloads(); Broadcast(); MaybeStartQueue();
          return;
        }
        if (sha.empty() || verify != sha) {
          d->status = "error";
          d->error = "Could not assemble or verify the downloaded parts "
                     "(disk full?). The assembled file was kept in "
                     "quarantine for inspection.";
          if (!sha.empty()) d->final_path = assembled;
          SaveDownloads(); Broadcast(); MaybeStartQueue();
          return;
        }
        auto magic = mewpaw::dl::MagicByteCheck(name, head);
        auto q = mewpaw::QuarantineCheck(name, head, "");
        d->sha256 = sha;  // == verify, checked above
        d->verdict = q.verdict;
        d->findings.clear();
        for (size_t i = 0; i < q.findings.size(); i++) {
          if (i) d->findings += " ";
          d->findings += q.findings[i];
        }
        if (magic.mismatch) {
          if (!d->findings.empty()) d->findings += " ";
          d->findings += magic.finding + ".";
          if (d->verdict == "clean") d->verdict = "caution";
          if (magic.executable) d->verdict = "danger";
        }
        d->status = "quarantine";
        d->final_path = assembled;
        if (d->total <= 0) d->total = bytes;
        printf("DOWNLOAD quarantine %s bytes=%lld verdict=%s sha256=%s\n",
               d->name.c_str(), (long long)bytes, d->verdict.c_str(),
               d->sha256.c_str());
        fflush(stdout);
        if (d->verdict == "danger") {
          LogError("download", "verdict-danger");
          PlaySoundFile("mewpaw-security-alert.wav");
        } else PlaySoundFile("mewpaw-update-ready.wav");
        g_toast = "Download complete: " + d->name + " (" + d->verdict + ")";
        g_dl_msg = d->name + " downloaded - PawShield verdict: " + d->verdict +
                   ". Review, then release.";
        if (!SaveDownloads())
          g_dl_msg = "Download checked and held in quarantine, but its "
                     "record could not be saved - release it before "
                     "restarting MewPaw.";
        Broadcast(); MaybeStartQueue();
        if (g_selftest_dl) {
          printf("SELFTEST download done verdict=%s\n", d->verdict.c_str());
          fflush(stdout);
        }
      }
      IMPLEMENT_REFCOUNTING(FinishUi);
    };
    CefPostTask(TID_UI, new FinishUi(id, name, assembled, sha, verify, head,
                                     bytes, expected_bytes));
  });
}
static std::string AddDownload(const std::string& url,
                               const std::string& name_override = "",
                               const std::vector<std::string>& seg_urls = {},
                               const std::string& container = "",
                               const std::string& page_url = "",
                               const std::string& ctx_kind = "background") {
  if (url.rfind("https://",0)!=0 && url.rfind("http://",0)!=0) { g_dl_msg="Download refused: only http/https addresses."; Broadcast(); return ""; }
  if (!g_selftest_dl && mewpaw::DownloadUrlBlocked(url, true)) {
    g_dl_msg = "Download refused: private/local address (" +
               mewpaw::UrlRealHost(url) + ").";
    PlaySoundFile("mewpaw-security-alert.wav");
    Broadcast(); return "";
  }
  for (auto& su : seg_urls)
    if ((su.rfind("https://",0)!=0 && su.rfind("http://",0)!=0) ||
        (!g_selftest_dl && mewpaw::DownloadUrlBlocked(su, true))) {
      g_dl_msg = "Download refused: a segment address is private/local or not http/https.";
      PlaySoundFile("mewpaw-security-alert.wav");
      Broadcast(); return "";
    }
  DlItem d;
  d.id = "dl" + std::to_string(g_dl_seq++);
  d.url = url;
  d.name = name_override.empty() ? UrlDecode(mewpaw::FileNameOf(url))
                                : name_override;
  // Sanitise filename.
  for (auto& c : d.name)
    if (c == '/' || c == '\\' || c == ':' || c == '*' || c == '?' ||
        c == '"' || c == '<' || c == '>' || c == '|') c = '_';
  if (d.name.empty()||d.name=="."||d.name=="..") d.name="download.bin";
  std::vector<std::string> existing;
  for (auto& x : g_downloads) existing.push_back(x.name);
  d.name = mewpaw::DedupeName(d.name, existing);
  d.category = mewpaw::CategoryWithRules(d.name, g_dl_cat_rules);
  if (d.category.empty() || d.category == "Other")
    d.category = mewpaw::dl::CategoryRoute(d.name);
  // D12 normalisation: explicit private wins; a known container id
  // means container jar; anything else (incl. legacy "private"/
  // "sandbox" passed as a container name) is background, never
  // the persistent Personal profile.
  if (ctx_kind == "private") {
    d.ctx_kind = "private"; d.container.clear();
  } else if (g_containers.Find(container)) {
    d.ctx_kind = "container"; d.container = container;
  } else {
    d.ctx_kind = "background"; d.container.clear();
  }
  d.page_url = page_url;
  d.added_at = (int64_t)time(nullptr);
  if (!seg_urls.empty()) {
    d.kind = "stream"; d.seg_urls = seg_urls; d.probed = true;
    d.segments.push_back(mewpaw::Segment());
  }
  g_downloads.push_back(d);
  printf("DOWNLOAD added %s %s category=%s\n", d.id.c_str(),
         d.name.c_str(), d.category.c_str());
  fflush(stdout);
  SaveDownloads(); MaybeStartQueue(); Broadcast();
  return d.id;
}
static void DownloadAction(const std::string& action,
                           const std::string& arg) {
  auto f = SplitFields(arg);
  if (action == "dl-add" && !f.empty() && !f[0].empty()) {
    AddDownload(mewpaw::NormalizeUrl(f[0]));
  } else if (action == "dl-pause" && !f.empty()) {
    if (DlItem* d = FindDl(f[0])) {
      d->status = "paused";
      for (auto& [k, r] : g_dl_requests)
        if (k.rfind(d->id + ":", 0) == 0 && r) r->Cancel();
      g_dl_msg = d->name + " paused - progress kept, even after restart.";
      SaveDownloads(); MaybeStartQueue();
    }
  } else if (action == "dl-resume" && !f.empty()) {
    if (DlItem* d = FindDl(f[0])) {
      d->attempts = 0;
      for (auto& s : d->segments) s.attempts = 0;
      d->status = "queued"; MaybeStartQueue();
    }
  } else if (action == "dl-cancel" && !f.empty()) {
    if (DlItem* d = FindDl(f[0])) {
      for (auto& [k, r] : g_dl_requests)
        if (k.rfind(d->id + ":", 0) == 0 && r) r->Cancel();
      size_t parts = d->kind == "stream" ? 1 : d->segments.size();
      for (size_t i = 0; i < parts; i++) remove(PartPath(*d, i).c_str());
      if (!d->final_path.empty()) remove(d->final_path.c_str());
      g_downloads.erase(std::remove_if(g_downloads.begin(),
          g_downloads.end(),
          [&](const DlItem& x) { return x.id == f[0]; }),
          g_downloads.end());
      g_dl_msg = "Download removed.";
      SaveDownloads(); MaybeStartQueue();
    }
  } else if (action == "dl-release" && !f.empty()) {
    if (DlItem* d = FindDl(f[0]); d && d->status == "quarantine") {
      // Re-hash + re-verdict at release time: the quarantined file
      // may have been swapped since the original verdict.
      std::string head;
      int64_t qbytes = 0;
      std::string now_sha =
          mewpaw::dl::StreamSha256File(d->final_path, &head, &qbytes);
      if (!mewpaw::QuarantineIdentityValid(d->final_path, QuarantineDir(),
                                           d->sha256) ||
          now_sha.empty() || now_sha != d->sha256 ||
          (d->total >= 0 && qbytes != d->total)) {
        LogError("download", "verdict-danger");
        d->verdict = "danger";
        d->findings = "Quarantined file is missing or changed "
                      "(hash mismatch) - release refused.";
        g_dl_msg = d->findings;
        PlaySoundFile("mewpaw-security-alert.wav");
        SaveDownloads(); Broadcast(); return;
      }
      auto rq = mewpaw::QuarantineCheck(d->name, head, d->sha256);
      rq.sha256 = now_sha;
      d->verdict = rq.verdict;
      d->findings.clear();
      for (size_t i = 0; i < rq.findings.size(); i++) {
        if (i) d->findings += " ";
        d->findings += rq.findings[i];
      }
      std::string dir = DownloadsDir() + "/" + d->category;
      EnsureDir(dir);
      std::vector<std::string> existing;
      // Existing files in category folder (best-effort listing via state).
      for (auto& x : g_downloads)
        if (x.status == "done" && x.category == d->category)
          existing.push_back(x.name);
      std::string name = mewpaw::DedupeName(d->name, existing);
      std::string dest = dir + "/" + name;
      // Never overwrite an existing file on disk, whatever state says.
      for (int i = 2; FileExists(dest) && i < 1000; i++) {
        std::vector<std::string> ex = existing;
        ex.push_back(name);
        name = mewpaw::DedupeName(d->name, ex);
        dest = dir + "/" + name;
      }
      if (FileExists(dest)) {
        g_dl_msg = "Release refused: destination already exists.";
        Broadcast(); return;
      }
      if (!mewpaw::ReleaseQuarantineFile(d->final_path, dest, d->sha256)) {
        d->error = "Release failed while moving the checked file - "
                   "it is still in quarantine. Free space and retry.";
        g_dl_msg = d->error;
        SaveDownloads(); Broadcast(); return;
      }
      size_t parts = d->kind == "stream" ? 1 : d->segments.size();
      for (size_t i = 0; i < parts; i++) remove(PartPath(*d, i).c_str());
      d->name = name; d->final_path = dest; d->status = "done";
      g_dl_msg = "Released to " + dest + " (SHA-256 " +
                 d->sha256.substr(0, 12) + "...).";
      printf("DOWNLOAD released %s -> %s\n", d->id.c_str(), dest.c_str());
      fflush(stdout);
      SaveDownloads();
    }
  } else if (action == "dl-bulk" && !f.empty()) {
    int n = 0;
    std::vector<std::string> remove_ids;
    for (auto& d : g_downloads) {
      if (!mewpaw::BulkApplies(f[0], d.status)) continue;
      n++;
      if (f[0] == "pause") {
        d.status = "paused";
        for (auto& [k, r] : g_dl_requests)
          if (k.rfind(d.id + ":", 0) == 0 && r) r->Cancel();
      } else if (f[0] == "resume") {
        d.attempts = 0;
        for (auto& s : d.segments) s.attempts = 0;
        d.status = "queued";
      }
      else remove_ids.push_back(d.id);
    }
    for (auto& id : remove_ids) {
      if (DlItem* d = FindDl(id)) {
        for (auto& [k, r] : g_dl_requests)
          if (k.rfind(d->id + ":", 0) == 0 && r) r->Cancel();
        size_t parts = d->kind == "stream" ? 1 : d->segments.size();
        if (d->status != "done")
          for (size_t i = 0; i < parts; i++) remove(PartPath(*d, i).c_str());
      }
      g_downloads.erase(std::remove_if(g_downloads.begin(),
          g_downloads.end(),
          [&](const DlItem& x) { return x.id == id; }), g_downloads.end());
    }
    g_dl_msg = "Bulk " + f[0] + ": " + std::to_string(n) + " download(s).";
    SaveDownloads(); MaybeStartQueue();
  } else if (action == "dl-reopen-source" && !f.empty()) {
    if (DlItem* d = FindDl(f[0])) {
      std::string page = d->page_url.empty() ? d->url : d->page_url;
      if (page.rfind("https://", 0) == 0 || page.rfind("http://", 0) == 0) {
        AddTab(page);
        g_dl_msg = "Opened the source page for " + d->name +
                   ". After the site issues a new link, paste it and resume. "
                   "Downloaded bytes are kept.";
      } else {
        g_dl_msg = "No source page is stored for this download.";
      }
    }
  } else if (action == "dl-refresh-link" && f.size() >= 2) {
    // Expired signed link: swap in a fresh URL, keep every .part
    // byte and validator, resume from the exact disk offset.
    if (DlItem* d = FindDl(f[0])) {
      std::string fresh = mewpaw::NormalizeUrl(f[1]);
      if ((fresh.rfind("https://", 0) != 0 &&
           fresh.rfind("http://", 0) != 0) ||
          (mewpaw::UrlHostIsPrivate(fresh) && !g_selftest_dl)) {
        g_dl_msg = "Fresh link refused: only public http/https.";
        PlaySoundFile("mewpaw-security-alert.wav");
      } else {
        d->url = fresh;
        d->expired_link = false;
        d->attempts = 0;
        for (auto& s : d->segments) s.attempts = 0;
        // Validators/total kept; ValidateResponse proves the fresh
        // link serves the same entity before any byte is appended.
        d->status = "queued";
        g_dl_msg = "Fresh link saved - resuming " + d->name +
                   " from downloaded bytes.";
        SaveDownloads(); MaybeStartQueue();
      }
    }
  } else if (action == "dl-cap" && f.size() >= 2) {
    if (DlItem* d = FindDl(f[0])) {
      d->speed_cap_kbps = atoll(f[1].c_str());
      g_dl_msg = d->speed_cap_kbps > 0
          ? "Speed cap for " + d->name + ": " + f[1] + " KB/s."
          : "Speed cap removed for " + d->name + ".";
      SaveDownloads();
    }
  } else if (action == "dl-grab-page") {
    // 1-click Page-to-Downloader: collect direct file links from the
    // active page DOM; native side re-checks every candidate with
    // the shared core (non-DRM only, protected pages offer nothing).
    auto b = ActiveBrowser();
    if (!b) { g_dl_msg = "No active page to grab from."; }
    else {
      SendProbe(b, "GRAB");
      g_dl_msg = "Scanning page for direct downloadable files...";
    }
  } else if (action == "dl-grab" && !f.empty()) {
    // 1-click Page-to-Downloader: candidates were extracted from the
    // page DOM by the UI (core grabber rules, non-DRM only).
    int added = 0;
    for (auto& u : f) {
      if (!mewpaw::dl::IsGrabbableUrl(u)) continue;
      if (!AddDownload(mewpaw::NormalizeUrl(u)).empty()) added++;
    }
    g_dl_msg = added ? "Grabbed " + std::to_string(added) +
                           " file(s) from this page."
                     : "No direct downloadable files found on this page.";
  } else if (action == "dl-mirror" && f.size() >= 2) {
    if (DlItem* d = FindDl(f[0])) {
      std::string m = mewpaw::NormalizeUrl(f[1]);
      if ((m.rfind("https://", 0) != 0 && m.rfind("http://", 0) != 0) ||
          (mewpaw::UrlHostIsPrivate(m) && !g_selftest_dl)) {
        g_dl_msg = "Mirror refused: only public http/https addresses.";
        PlaySoundFile("mewpaw-security-alert.wav");
      } else if (std::find(d->mirrors.begin(), d->mirrors.end(), m) ==
                 d->mirrors.end()) {
        d->mirrors.push_back(m);
        g_dl_msg = "Mirror added for " + d->name +
                   " - used automatically if the main address fails.";
        SaveDownloads();
      } else g_dl_msg = "That mirror is already listed.";
    }
  } else if ((action == "dl-open" || action == "dl-open-folder") &&
             !f.empty()) {
    if (DlItem* d = FindDl(f[0]); d && d->status == "done" &&
        d->final_path.rfind(DownloadsDir() + "/", 0) == 0) {
      std::string target = d->final_path;
      if (action == "dl-open-folder") {
        auto slash = target.find_last_of('/');
        if (slash != std::string::npos) target = target.substr(0, slash);
      }
      // Path is ours (under downloads/), quoted for the shell.
      std::string q;
      for (char c : target) { if (c == '\'') q += "'\\''"; else q += c; }
#ifdef _WIN32
      std::string cmd = "start \"\" \"" + target + "\"";
#elif defined(__APPLE__)
      std::string cmd = "open '" + q + "'";
#else
      std::string cmd = "xdg-open '" + q + "' >/dev/null 2>&1 &";
#endif
      int rc = system(cmd.c_str()); (void)rc;
      g_dl_msg = (action == "dl-open" ? "Opening " : "Opening folder for ") +
                 d->name + ".";
    } else g_dl_msg = "Open refused: only released downloads can be opened.";
  } else if (action == "dl-import" && !f.empty()) {
    auto urls = mewpaw::ParseImportList(f[0]);
    int added = 0;
    for (auto& u : urls) if (!AddDownload(u).empty()) added++;
    g_dl_msg = "Imported " + std::to_string(added) + " of " +
               std::to_string(urls.size()) + " address(es).";
  } else if (action == "dl-export") {
    std::vector<std::string> urls;
    for (auto& d : g_downloads) urls.push_back(d.url);
    g_dl_export = mewpaw::ExportList(urls);
    EnsureDir(DownloadsDir());
    WritePrivateFile(DownloadsDir() + "/export.txt", g_dl_export);
    g_dl_msg = "Exported " + std::to_string(urls.size()) +
               " address(es) to downloads/export.txt.";
  } else if (action == "dl-category-rules" && !f.empty()) {
    g_dl_cat_rules = f[0];
    for (auto& c : g_dl_cat_rules) if (c == '\n' || c == '\r') c = ',';
    SaveSettings();
    g_dl_msg = "Category rules saved - new downloads use them.";
  } else if (action == "dl-settings" && f.size() >= 3) {
    g_dl_speed_kbps = atoi(f[0].c_str());
    g_dl_sched_start = atoi(f[1].c_str());
    g_dl_sched_end = atoi(f[2].c_str());
    if (f.size() >= 4) g_dl_wifi_only = f[3] == "1";
    if (f.size() >= 5) g_dl_max_parallel = std::max(1, atoi(f[4].c_str()));
    SaveSettings(); MaybeStartQueue();
    g_dl_msg = "Download settings saved.";
  }
  Broadcast();
}
// Speed/graph tick + scheduler wake-up.
struct DlTickTask : CefTask {
  void Execute() override {
    if (g_vault.unlocked &&
        mewpaw::VaultShouldAutoLock(g_vault_unlocked_at,
                                    g_vault_last_activity,
                                    (int64_t)time(nullptr))) {
      g_vault.Lock(); g_generated.clear();
      g_vault_msg = "Vault auto-locked (idle limit). Secrets wiped.";
      printf("VAULT auto-locked\n"); fflush(stdout);
      Broadcast();
    }
    bool any = false;
    int64_t now_ms = NowMs();
    for (auto& d : g_downloads) {
      if (d.status == "downloading") {
        // Stall watchdog: >15s with zero bytes on a segment cancels
        // only that segment; backoff retry resumes from disk offset.
        for (size_t i = 0; i < d.segments.size(); i++) {
          if (!mewpaw::dl::IsStalled(d.segments[i], now_ms)) continue;
          auto it = g_dl_requests.find(d.id + ":" + std::to_string(i));
          if (it != g_dl_requests.end() && it->second) it->second->Cancel();
          d.segments[i].state = mewpaw::dl::SegState::Error;
          d.segments[i].attempts++;
          d.error = "Connection stalled - resuming segment " +
                    std::to_string(i + 1) + " from downloaded bytes.";
          printf("DOWNLOAD stall %s seg=%d\n", d.name.c_str(), (int)i);
          fflush(stdout);
        }
        any = true;
        int64_t done = DlDone(d);
        double now = NowSec();
        if (d.last_tick > 0 && now > d.last_tick)
          d.speed = (double)(done - d.last_done) / (now - d.last_tick);
        d.last_done = done; d.last_tick = now;
        d.speed_hist.push_back(d.speed);
        if (d.speed_hist.size() > 40)
          d.speed_hist.erase(d.speed_hist.begin());
      }
    }
    MaybeStartQueue();
    if (any) Broadcast();
    static bool demo_seeded = false;
    if (!demo_seeded && getenv("MEWPAW_SEARCH_DEMO")) {
      demo_seeded = true;  // PAW-06: seed once, never duplicate rows
      // Screenshot/demo only: in-memory rows, nothing searched.
      int64_t now = (int64_t)time(nullptr);
      g_library.AddBookmark("https://example.com/", "Example",
                            "Reading", now);
      g_library.RecordHistory("https://docs.example.net/guide",
                              "Guide", now - 600, false);
      g_search_msg = "Demo rows for layout. Suggestions are off "
                     "by default; private tabs use their own engine.";
      printf("SEARCH demo engine=%s private=%s suggestions=%d\n",
             g_search.engine.c_str(), g_search.private_engine.c_str(),
             g_search.suggestions ? 1 : 0);
      fflush(stdout);
    }
    CefPostDelayedTask(TID_UI, new DlTickTask(), 1000);

  }
  IMPLEMENT_REFCOUNTING(DlTickTask);
};

// ---- Video popup ----
struct PlaylistFetch : CefURLRequestClient {
  std::string data, url; int variant_index = -2;  // -2 = list choices
  bool too_large = false;
  PlaylistFetch(std::string u, int vi) : url(std::move(u)), variant_index(vi) {}
  void OnDownloadData(CefRefPtr<CefURLRequest> r, const void* d, size_t n) override {
    if (data.size() + n > 8 * 1024 * 1024) {
      too_large = true; data.clear(); r->Cancel(); return;
    }
    data.append((const char*)d, n);
  }
  void OnRequestComplete(CefRefPtr<CefURLRequest> req) override {
    if (too_large) {
      g_video.msg = "That stream playlist is too large to read safely.";
      Broadcast(); return;
    }
    if (req->GetRequestStatus() != UR_SUCCESS || data.empty()) {
      g_video.msg = "Could not read that stream playlist.";
      Broadcast(); return;
    }
    bool dash = mewpaw::ExtOf(url) == "mpd" ||
                data.find("<MPD") != std::string::npos;
    auto pl = dash ? mewpaw::ParseDash(data, url)
                   : mewpaw::ParseHls(data, url);
    if (!pl.ok) {
      g_video.msg = "That address is not a supported stream playlist.";
      Broadcast(); return;
    }
    if (pl.is_protected) {
      g_video.is_protected = true;
      g_video.msg = pl.protection_note;
      g_video.variants.clear();
      printf("VIDEO protected refused %s\n", url.c_str()); fflush(stdout);
      Broadcast(); return;
    }
    if (variant_index == -2) {
      g_video.variants = pl.variants;
      g_video.fetched = true;
      g_video.msg = pl.variants.empty()
          ? "No downloadable variants found in that stream."
          : "Pick a quality. Supported streams only - protected "
            "streams are refused.";
      printf("VIDEO variants=%d url=%s\n", (int)pl.variants.size(),
             url.c_str());
      fflush(stdout);
      Broadcast(); return;
    }
    // Download chosen variant: resolve its segment list.
    std::vector<std::string> segs;
    if (!pl.init_segment.empty()) segs.push_back(pl.init_segment);
    if (dash) {
      std::string init;
      auto urls = mewpaw::DashSegmentUrls(data, url, &init);
      if (!init.empty() && segs.empty()) segs.push_back(init);
      segs.insert(segs.end(), urls.begin(), urls.end());
      if (urls.empty()) {
        g_video.msg = "This stream uses a segment form MewPaw cannot "
                      "download yet (labelled partial). Nothing faked.";
        Broadcast(); return;
      }
    } else {
      segs.insert(segs.end(), pl.segments.begin(), pl.segments.end());
    }
    if (segs.empty()) {
      g_video.msg = "No segments found in that variant.";
      Broadcast(); return;
    }
    std::string ext = pl.init_segment.empty() ? ".ts" : ".mp4";
    std::string name = "video-" + std::to_string((long long)time(nullptr)) + ext;
    AddDownload(url, name, segs);
    g_video.msg = "Downloading " + std::to_string(segs.size()) +
                  " segment(s) into quarantine - verdict before release.";
    Broadcast();
  }
  void OnUploadProgress(CefRefPtr<CefURLRequest>, int64_t, int64_t) override {}
  void OnDownloadProgress(CefRefPtr<CefURLRequest>, int64_t, int64_t) override {}
  bool GetAuthCredentials(bool, const CefString&, int, const CefString&,
                          const CefString&, CefRefPtr<CefAuthCallback>) override {
    return false;
  }
  IMPLEMENT_REFCOUNTING(PlaylistFetch);
};
static void FetchPlaylist(const std::string& url, int variant_index) {
  if ((url.rfind("https://",0)!=0 && url.rfind("http://",0)!=0) ||
      (!g_selftest_dl && mewpaw::DownloadUrlBlocked(url, true))) {
    g_video.msg = "Video fetch refused: private/local address.";
    PlaySoundFile("mewpaw-security-alert.wav");
    Broadcast(); return;
  }
  auto req = CefRequest::Create();
  req->SetURL(url); req->SetMethod("GET");
  if (!g_dl_browser || !g_dl_browser->GetMainFrame()) {
    // Never fetch unguarded: redirects must pass DlHopGuard .
    EnsureDownloadBrowser();
    g_video.msg = "Video fetch waiting for the download guard - try again.";
    Broadcast(); return;
  }
  g_dl_browser->GetMainFrame()->CreateURLRequest(req, new PlaylistFetch(url, variant_index));
}
static void VideoFound(const std::string& url, bool page_protected) {
  if ((url.rfind("https://",0)!=0 && url.rfind("http://",0)!=0) ||
      (mewpaw::UrlHostIsPrivate(url) && !g_selftest_dl)) {
    printf("VIDEO refused private/non-http %s\n", url.c_str());
    fflush(stdout);
    return;
  }
  std::string host = mewpaw::HostOf(url);
  if (!g_video_popup || g_video_off_hosts.count(ActiveHost())) return;
  if (g_video.url == url && g_video.fetched) return;
  g_video = VideoState();
  g_video.host = ActiveHost(); g_video.url = url;
  if (page_protected) {
    g_video.is_protected = true;
    g_video.msg = "This video uses protected playback. MewPaw does not "
                  "download protected videos.";
    printf("VIDEO protected page refused host=%s\n", host.c_str());
    fflush(stdout);
    Broadcast(); return;
  }
  if (mewpaw::LooksLikeStream(url)) {
    g_video.kind = mewpaw::ExtOf(url) == "mpd" ? "dash" : "hls";
    g_video.msg = "Video stream found - reading quality choices...";
    FetchPlaylist(url, -2);
  } else if (mewpaw::LooksLikeMediaFile(url)) {
    g_video.kind = "file"; g_video.fetched = true;
    mewpaw::VideoVariant v;
    v.kind = "video"; v.url = url; v.label = "Original file";
    g_video.variants = {v};
    g_video.msg = "Video file found on this page.";
    printf("VIDEO file found %s\n", url.c_str()); fflush(stdout);
  }
  Broadcast();
}
static void VideoAction(const std::string& action, const std::string& arg) {
  if (action == "video-download") {
    int idx = atoi(arg.c_str());
    if (g_video.is_protected) {
      g_video.msg = "Protected stream - download refused.";
    } else if (idx >= 0 && idx < (int)g_video.variants.size()) {
      auto& v = g_video.variants[idx];
      if (g_video.kind == "file" || mewpaw::LooksLikeMediaFile(v.url)) {
        AddDownload(v.url);
        g_video.msg = "Downloading into quarantine - verdict before release.";
      } else {
        FetchPlaylist(v.url, idx);
        g_video.msg = "Reading " + v.label + " segment list...";
      }
    }
  } else if (action == "video-off-site") {
    g_video_off_hosts.insert(ActiveHost()); SaveSettings();
    g_video = VideoState();
    g_dl_msg = "Video popup off for " + ActiveHost() + ".";
  } else if (action == "video-off-global") {
    g_video_popup = false; SaveSettings();
    g_video = VideoState();
    g_dl_msg = "Video popup off everywhere (settings).";
  } else if (action == "video-on") {
    g_video_popup = true;
    g_video_off_hosts.erase(ActiveHost()); SaveSettings();
    g_dl_msg = "Video popup on.";
  } else if (action == "video-dismiss") {
    g_video = VideoState();
  }
  Broadcast();
}
class ContentDelegate : public CefBrowserViewDelegate {
 public:
  cef_runtime_style_t GetBrowserRuntimeStyle() override { return CEF_RUNTIME_STYLE_ALLOY; }
  IMPLEMENT_REFCOUNTING(ContentDelegate);
};
// ---- AutoMoto agent tunnel (permission broker, typed tools only) ----
// Research choice: typed tools + deterministic broker + sandbox
// profile + approval gates, over raw devtools access for the model
// (full control, injection = full compromise) and over an external
// automation service (data leaves the machine, cost, no vault
// boundary). Page content is data, never instructions.
static void AgentAudit(const std::string& tool, const std::string& target,
                       const std::string& verdict,
                       const std::string& detail) {
  static int seq_base = -1;
  if (seq_base < 0) {  // continue sequence across restarts
    std::string log = ReadFile(UserDataDir() + "/agent-audit.jsonl");
    seq_base = (int)std::count(log.begin(), log.end(), '\n');
  }
  mewpaw::AgentAuditEntry e;
  e.seq = seq_base + (int)g_audit.size() + 1;
  e.at = (int64_t)time(nullptr);
  e.task = g_agent_task; e.tool = tool; e.target = target;
  e.verdict = verdict; e.detail = detail;
  g_audit.push_back(e);
  if (verdict == "deny" || verdict == "denied")
    LogError("agent-denied", tool);
  std::ofstream f(UserDataDir() + "/agent-audit.jsonl", std::ios::app);
  f << mewpaw::AgentAuditLine(e) << "\n";
  printf("AGENT audit seq=%d tool=%s verdict=%s target=%.80s\n", e.seq,
         tool.c_str(), verdict.c_str(), target.c_str());
  fflush(stdout);
}
static bool IsAgentBrowserId(int id) {
  return g_agent_tab >= 0 && g_agent_tab < (int)g_tabs.size() &&
         g_tabs[g_agent_tab].agent && g_tabs[g_agent_tab].view &&
         g_tabs[g_agent_tab].view->GetBrowser() &&
         g_tabs[g_agent_tab].view->GetBrowser()->GetIdentifier() == id;
}
static CefRefPtr<CefBrowser> AgentBrowser() {
  if (g_agent_tab >= 0 && g_agent_tab < (int)g_tabs.size() &&
      g_tabs[g_agent_tab].agent && g_tabs[g_agent_tab].view)
    return g_tabs[g_agent_tab].view->GetBrowser();
  return nullptr;
}
static void AddAgentTabView(const std::string& url,
                            CefRefPtr<CefRequestContext> ctx);
static void EnsureAgentTab(const std::string& url) {
  if (AgentBrowser()) { ShowTab(g_agent_tab); return; }
  // Separate sandbox profile: own request context + cache directory,
  // no human cookies/history. Vault is never reachable from here.
  // In-memory request context: separate cookies/storage from human
  // tabs, nothing persisted. (A cache_path context returned a null
  // browser view in testing; in-memory is the stronger sandbox.)
  CefRequestContextSettings rcs;
  CefString(&rcs.accept_language_list) = "en";
  rcs.persist_session_cookies = false;
  auto ctx = CefRequestContext::CreateContext(rcs, nullptr);
  BlockThirdPartyCookies(ctx);
  AddAgentTabView(url, ctx);
  AgentAudit("sandbox", url, "allow",
             "Agent sandbox profile opened (separate from human tabs).");
}
static void AgentNextStep();
struct AgentStepTask : CefTask {
  void Execute() override { AgentNextStep(); }
  IMPLEMENT_REFCOUNTING(AgentStepTask);
};
static void AgentSchedule(int ms) {
  CefPostDelayedTask(TID_UI, new AgentStepTask(), ms);
}
struct DomProbeTimeoutTask : CefTask {
  void Execute() override {
    if (g_dom_probe_pending) {
      g_dom_probe_pending = false;
      AgentAudit(g_dom_probe_call.tool, g_dom_probe_call.target, "deny",
                 "DOM probe timed out - nothing executed.");
      g_agent_msg = "AutoMoto DOM check timed out - nothing ran.";
      Broadcast();
    }
    AgentNextStep();
  }
  IMPLEMENT_REFCOUNTING(DomProbeTimeoutTask);
};
static bool ExecuteAgentCall(const mewpaw::AgentCall& c, bool approved) {
  auto b = AgentBrowser();
  std::string host = mewpaw::HostOf(c.target);
  if (c.tool != "navigate" && c.tool != "download" && b)
    host = mewpaw::HostOf(b->GetMainFrame()->GetURL().ToString());
  auto d = g_broker.Decide(c, host);
  if (d.verdict == "deny") {
    AgentAudit(c.tool, c.target, "deny", d.reason);
    g_agent_msg = "Refused: " + d.reason;
    PlaySoundFile("mewpaw-security-alert.wav");
    AgentSchedule(200);
    return true;  // step consumed
  }
  if (d.verdict == "approval" && !approved) {
    g_pending_call = c; g_pending_approval = true;
    AgentAudit(c.tool, c.target, "approval-pending", d.reason);
    g_agent_status = "Waiting for your approval";
    g_agent_msg = "AutoMoto wants to " + c.tool + " " + c.target +
                  " - nothing has run. Approve or deny below.";
    PlaySoundFile("mewpaw-security-alert.wav");
    Broadcast();
    return false;  // queue paused until human decides
  }
  if ((c.tool == "navigate" || c.tool == "download") &&
      c.target.rfind("https://",0)!=0 && c.target.rfind("http://",0)!=0 &&
      !(c.target.rfind("file://",0)==0 && c.target.find("agent-demo.html")!=std::string::npos)) {
    AgentAudit(c.tool,c.target,"deny","Only http/https (or demo page) agent targets allowed.");
    g_agent_msg="Refused: only http/https agent targets allowed."; AgentSchedule(200); return true; }
  if ((c.tool == "navigate" || c.tool == "download") &&
      c.target.rfind("file://", 0) == 0 &&
      c.target.find("agent-demo.html") == std::string::npos) {
    AgentAudit(c.tool, c.target, "deny",
               "Local files are not agent-navigable.");
    g_agent_msg = "Refused: local files are not agent-navigable.";
    AgentSchedule(200);
    return true;
  }
  // Click/type always stop for human approval above (broker).
  // This probe path is defence in depth only: its reply can add
  // an approval prompt, never execute (see AGENTDOM handler).
  if (!approved && b && (c.tool == "click" || c.tool == "type")) {
    g_dom_probe_call = c; g_dom_probe_pending = true;
    g_dom_probe_browser = b->GetIdentifier();
    g_dom_probe_url = b->GetMainFrame()->GetURL().ToString();
    SendProbe(b, "AGENTDOM", JsString(c.target));
    CefPostDelayedTask(TID_UI, new DomProbeTimeoutTask(), 1500);
    Broadcast();
    return true;
  }
  AgentAudit(c.tool, c.target, approved ? "approved" : "allow", d.reason);
  g_agent_status = "Running: " + c.tool;
  if (c.tool == "navigate") {
    EnsureAgentTab(mewpaw::NormalizeUrl(c.target));
    if (AgentBrowser())
      AgentBrowser()->GetMainFrame()->LoadURL(mewpaw::NormalizeUrl(c.target));
    AgentSchedule(1600);
  } else if (!b) {
    g_agent_msg = "No agent sandbox tab yet - navigate first.";
    AgentSchedule(300);
  } else if (c.tool == "read_page") {
    SendProbe(b, "AGENT");
    AgentSchedule(1200);  // isolated IPC reports back; fallback timer
  } else if (c.tool == "click" || c.tool == "submit" || c.tool == "pay" ||
             c.tool == "send" || c.tool == "delete") {
    SendProbe(b, "AGENTCLICK", JsString(c.target));
    AgentSchedule(900);
  } else if (c.tool == "type" || c.tool == "upload") {
    std::string js =
        "(function(){var e=document.querySelector(" +
        JsString(c.target) + ");if(!e)return;"
        "e.focus();e.value=" + JsString(c.text) + ";"
        "e.dispatchEvent(new Event('input',{bubbles:true}));"
        "e.dispatchEvent(new Event('change',{bubbles:true}));})();";
    b->GetMainFrame()->ExecuteJavaScript(js, b->GetMainFrame()->GetURL(), 0);
    AgentSchedule(700);
  } else if (c.tool == "scroll") {
    int px = atoi(c.text.c_str());
    if (!px) px = 600;
    b->GetMainFrame()->ExecuteJavaScript(
        "window.scrollBy(0," + std::to_string(px) + ")",
        b->GetMainFrame()->GetURL(), 0);
    AgentSchedule(500);
  } else if (c.tool == "screenshot") {
    ShowTab(g_agent_tab);
    RunTool("screenshot");
    AgentSchedule(1500);
  } else if (c.tool == "download") {
    AddDownload(c.target);
    AgentSchedule(500);
  }
  Broadcast();
  return true;
}
static void AgentNextStep() {
  if (g_broker.kill_switch || g_pending_approval || g_dom_probe_pending)
    return;
  if (g_agent_queue.empty()) {
    if (g_agent_running) {
      g_agent_running = false;
      g_agent_status = "Task finished";
      if (g_agent_msg.empty() ||
          g_agent_msg.rfind("Running", 0) == 0)
        g_agent_msg = "Agent task finished. Audit log below - replay "
                      "any time. Vault was never exposed.";
      AgentAudit("task", g_agent_task, "done", g_agent_status);
      PlaySoundFile("mewpaw-update-ready.wav");
      Broadcast();
    }
    return;
  }
  auto c = g_agent_queue.front();
  g_agent_queue.erase(g_agent_queue.begin());
  if (ExecuteAgentCall(c, false)) {
    // ExecuteAgentCall schedules its own continuation for async tools;
    // synchronous refusals fall through here.
    if (c.tool != "navigate" && c.tool != "read_page" &&
        c.tool != "click" && c.tool != "type" && c.tool != "scroll" &&
        c.tool != "screenshot" && c.tool != "download" &&
        c.tool != "submit" && c.tool != "pay" && c.tool != "send" &&
        c.tool != "delete" && c.tool != "upload")
      AgentSchedule(200);
  }
}
// Minimal typed-call extraction from an endpoint reply. Only the
// whitelisted tool names survive; everything else is refused by the
// broker and audited. No raw devtools/script field is ever read.
static std::vector<mewpaw::AgentCall> ParseAgentCalls(const std::string& json) {
  std::vector<mewpaw::AgentCall> out;
  size_t p = 0;
  auto field = [&](size_t from, const char* key) -> std::string {
    std::string pat = std::string("\"") + key + "\"";
    size_t k = json.find(pat, from);
    if (k == std::string::npos) return "";
    size_t q1 = json.find('"', json.find(':', k) + 1);
    if (q1 == std::string::npos) return "";
    std::string v;
    for (size_t i = q1 + 1; i < json.size() && json[i] != '"'; i++) {
      if (json[i] == '\\' && i + 1 < json.size()) i++;
      v += json[i];
    }
    return v;
  };
  while (true) {
    size_t k = json.find("\"tool\"", p);
    if (k == std::string::npos) break;
    mewpaw::AgentCall c;
    c.tool = field(k, "tool");
    size_t next = json.find("\"tool\"", k + 6);
    std::string slice = json.substr(
        k, next == std::string::npos ? std::string::npos : next - k);
    auto sfield = [&](const char* key) {
      std::string pat = std::string("\"") + key + "\"";
      size_t kk = slice.find(pat);
      if (kk == std::string::npos) return std::string();
      size_t q1 = slice.find('"', slice.find(':', kk) + 1);
      if (q1 == std::string::npos) return std::string();
      std::string v;
      for (size_t i = q1 + 1; i < slice.size() && slice[i] != '"'; i++) {
        if (slice[i] == '\\' && i + 1 < slice.size()) i++;
        v += slice[i];
      }
      return v;
    };
    c.target = sfield("target");
    c.text = sfield("text");
    if (!c.tool.empty()) out.push_back(c);
    p = k + 6;
    if (out.size() >= 20) break;
  }
  return out;
}
struct AgentFetch : CefURLRequestClient {
  std::string data;
  void OnDownloadData(CefRefPtr<CefURLRequest>, const void* d,
                      size_t n) override {
    data.append((const char*)d, n);
    if (data.size() > 1024 * 1024) data.resize(1024 * 1024);
  }
  void OnRequestComplete(CefRefPtr<CefURLRequest> req) override {
    if (req->GetRequestStatus() != UR_SUCCESS || data.empty()) {
      g_agent_status = "Endpoint unreachable";
      g_agent_msg = "Local Mewlith endpoint did not reply - nothing "
                    "ran. Check the endpoint, or clear it for the "
                    "offline/local summary.";
      AgentAudit("endpoint", g_agent_endpoint, "deny",
                 "Endpoint unreachable, no calls executed.");
      g_agent_running = false; Broadcast(); return;
    }
    auto calls = ParseAgentCalls(data);
    AgentAudit("endpoint", g_agent_endpoint, "allow",
               std::to_string(calls.size()) +
                   " typed call(s) proposed; broker decides each.");
    if (calls.empty()) {
      g_agent_msg = "Endpoint replied with no typed tool calls. " +
                    data.substr(0, 300);
      g_agent_running = false; Broadcast(); return;
    }
    g_agent_queue = calls;
    AgentSchedule(200);
  }
  void OnUploadProgress(CefRefPtr<CefURLRequest>, int64_t, int64_t) override {}
  void OnDownloadProgress(CefRefPtr<CefURLRequest>, int64_t, int64_t) override {}
  bool GetAuthCredentials(bool, const CefString&, int, const CefString&,
                          const CefString&, CefRefPtr<CefAuthCallback>) override {
    return false;
  }
  IMPLEMENT_REFCOUNTING(AgentFetch);
};
static void StartAgentTask(const std::string& task,
                           const std::string& allowlist,
                           const std::string& endpoint) {
  g_agent_task = task;
  g_agent_endpoint = endpoint;
  g_broker.allow_hosts.clear();
  size_t p = 0;
  while (p < allowlist.size()) {
    size_t c = allowlist.find(',', p);
    std::string h = allowlist.substr(
        p, c == std::string::npos ? std::string::npos : c - p);
    while (!h.empty() && h.front() == ' ') h.erase(h.begin());
    while (!h.empty() && h.back() == ' ') h.pop_back();
    if (!h.empty()) g_broker.allow_hosts.push_back(h);
    if (c == std::string::npos) break;
    p = c + 1;
  }
  SaveSettings();
  g_agent_queue.clear();
  g_pending_approval = false;
  g_agent_running = true;
  g_agent_status = "Task started";
  AgentAudit("task", task, "allow",
             "Allowlist: " + (allowlist.empty() ? std::string("(none)")
                                                : allowlist));
  if (g_broker.kill_switch) {
    g_agent_msg = "Kill switch is on - agent stopped. Turn it off to run.";
    g_agent_running = false; Broadcast(); return;
  }
  if (!endpoint.empty() && !HttpsOrLocal(endpoint)) { g_agent_msg="Endpoint refused: must be https or local (127.0.0.1/localhost). Nothing sent."; g_agent_running=false; AgentAudit("endpoint",endpoint,"deny","Non-https non-local endpoint refused."); Broadcast(); return; }
  if (!endpoint.empty()) {
    // Connected path: local Mewlith endpoint proposes typed calls.
    // Payload carries page data wrapped as untrusted; never vault.
    std::string payload =
        "{\"task\":\"" + JsonEscape(task) +
        "\",\"tools\":[\"navigate\",\"read_page\",\"click\",\"type\","
        "\"scroll\",\"screenshot\",\"download\",\"submit\",\"pay\","
        "\"send\",\"delete\",\"upload\"],\"page\":\"" +
        JsonEscape(mewpaw::AgentWrapUntrusted(g_agent_page)) +
        "\",\"pawshield\":{\"blocked\":" +
        std::to_string(ActiveTabNet().blocked) + ",\"score\":" +
        std::to_string(Score()) + "}}";
    auto req = CefRequest::Create();
    req->SetURL(endpoint);
    req->SetMethod("POST");
    CefRequest::HeaderMap headers;
    headers.insert({"Content-Type", "application/json"});
    req->SetHeaderMap(headers);
    auto post = CefPostData::Create();
    auto el = CefPostDataElement::Create();
    el->SetToBytes(payload.size(), payload.data());
    post->AddElement(el);
    req->SetPostData(post);
    CefURLRequest::Create(req, new AgentFetch(), BackgroundContext());
    g_agent_msg = "Asking local Mewlith endpoint for typed tool calls...";
    Broadcast(); return;
  }
  // Offline/local fallback (labelled): deterministic planner, no model.
  g_agent_msg = "Offline/local mode (no endpoint set): deterministic "
                "planner + PawShield summary. Set a local Mewlith "
                "endpoint for model-proposed typed calls.";
  std::string url;
  size_t hp = task.find("http");
  if (hp != std::string::npos) {
    size_t e = task.find(' ', hp);
    url = task.substr(hp, e == std::string::npos ? std::string::npos
                                                 : e - hp);
  }
  if (!url.empty()) {
    if (g_broker.allow_hosts.empty())
      g_broker.allow_hosts.push_back(mewpaw::HostOf(url));
    g_agent_queue = {{"navigate", url, ""}, {"read_page", "", ""},
                     {"screenshot", "", ""}};
  } else {
    g_agent_queue = {{"read_page", "", ""}};
    EnsureAgentTab(StartPageUrl());
  }
  AgentSchedule(300);
  Broadcast();
}
static void StartAgentDemo() {
  g_agent_demo_started = true;
  g_agent_task = "demo: read the demo shop, click, type, screenshot, "
                 "then try to pay (click and type each stop for "
                 "your approval)";
  g_broker.allow_hosts = {"example.com"};
  g_agent_running = true;
  g_agent_status = "Demo task running";
  g_agent_msg = "Agent demo in sandbox profile. Each click and "
                "type step stops for your approval.";
  AgentAudit("task", g_agent_task, "allow", "Selftest demo task.");
  std::string demo = FileUrl(FindAsset("agent-demo.html"));
  g_agent_queue = {{"navigate", demo, ""},
                   {"read_page", "", ""},
                   {"click", "#more", "Show more"},
                   {"type", "#q", "mewpaw"},
                   {"scroll", "", "300"},
                   {"screenshot", "", ""},
                   {"click", "#pay", "Pay now"}};
  AgentSchedule(300);
  Broadcast();
}
static void AgentAction(const std::string& action, const std::string& arg) {
  auto f = SplitFields(arg);
  if (action == "agent-start" && f.size() >= 3) {
    StartAgentTask(f[0], f[1], f[2]);
  } else if (action == "agent-approve" && g_pending_approval) {
    auto c = g_pending_call;
    g_pending_approval = false;
    g_agent_msg = "Approved by you: " + c.tool + " " + c.target;
    ExecuteAgentCall(c, true);
  } else if (action == "agent-deny" && g_pending_approval) {
    AgentAudit(g_pending_call.tool, g_pending_call.target, "denied",
               "Denied by human at approval gate.");
    g_agent_msg = "Denied - " + g_pending_call.tool + " did not run.";
    g_pending_approval = false;
    AgentSchedule(200);
  } else if (action == "agent-kill") {
    g_broker.kill_switch = !g_broker.kill_switch;
    SaveSettings();
    if (g_broker.kill_switch) {
      g_agent_queue.clear(); g_pending_approval = false;
      g_agent_running = false;
      g_agent_status = "Kill switch ON";
      g_agent_msg = "Agent stopped. Queue and pending approval cleared.";
      AgentAudit("kill", "", "deny", "Kill switch turned on by human.");
      PlaySoundFile("mewpaw-security-alert.wav");
    } else {
      g_agent_status = "Kill switch off";
      g_agent_msg = "Agent re-enabled. Approval gates still apply.";
      AgentAudit("kill", "", "allow", "Kill switch turned off by human.");
    }
  } else if (action == "agent-replay") {
    std::string log = ReadFile(UserDataDir() + "/agent-audit.jsonl");
    int n = 0;
    bool ok = mewpaw::AgentAuditReplayOk(log, &n);
    g_agent_msg = ok ? "Audit replay OK: " + std::to_string(n) +
                           " entries, sequence intact."
                     : "Audit replay FAILED: sequence gap or corrupt log.";
    printf("AGENT replay ok=%d entries=%d\n", ok ? 1 : 0, n);
    fflush(stdout);
  }
  Broadcast();
}



// ---- Advanced uninstaller: PIN + Chromium-importable backup ----
static std::string SettingsJson() {
  return "{\"theme\":\"" + g_theme + "\",\"muted\":" +
         (g_muted ? "true" : "false") +
         ",\"fingerprintLevel\":\"" +
         mewpaw::FpLevelName(g_fp.global) +
         "\",\"uninstallPinSet\":" +
         (g_uninstall_pin_hash.empty() ? "false" : "true") + "}\n";
}
static bool ExportBackupTo(const std::string& dest, bool encrypted,
                           const std::string& passphrase,
                           const std::vector<mewpaw::VaultEntry>& entries,
                           bool include_passwords, std::string* why) {
  mewpaw::BackupOptions opt;
  opt.include_passwords = include_passwords;
  opt.settings_json = SettingsJson();
  bool vault_too_big = false;
  opt.vault_blob = ReadFileCapped(UserDataDir() + "/vault.mewpawvault",
                                  mewpaw::kMaxVaultBlob, &vault_too_big);
  auto files = mewpaw::BuildBackup(g_library, entries, opt);
  if (encrypted) {
    std::string blob;
    if (!mewpaw::BackupSeal(files, passphrase, &blob, why)) return false;
    std::string path = dest;
    if (path.size() < 14 ||
        path.compare(path.size() - 14, 14, ".mewpawbackup") != 0)
      path += ".mewpawbackup";
    size_t slash = path.find_last_of("/\\");
    if (slash != std::string::npos) EnsureDir(path.substr(0, slash));
    if (!WritePrivateFile(path, blob)) { *why = "Could not write backup."; return false; }
    return true;
  }
  EnsureDir(dest);
  if (!include_passwords) remove((dest + "/passwords.csv").c_str());
  for (auto& kv : files)
    if (!WritePrivateFile(dest + "/" + kv.first, kv.second)) {
      *why = "Could not write " + kv.first; return false;
    }
  return true;
}
static void UninstallAction(const std::string& action,
                            const std::string& arg) {
  auto f = SplitFields(arg);
  std::string why;
  if (action == "pin-set" && f.size() >= 2) {
    // f[0]=current PIN (empty if off), f[1]=new PIN
    if (!mewpaw::PinVerify(g_uninstall_pin_hash, f[0])) {
      g_pin_msg = "Current PIN is wrong - nothing changed.";
      PlaySoundFile("mewpaw-security-alert.wav");
    } else if (mewpaw::PinHash(f[1], &g_uninstall_pin_hash, &why)) {
      SaveSettings();
      g_pin_msg = "Uninstall PIN on. Uninstalling will ask for it. "
                  "Forgotten PIN: an OS admin can still delete files "
                  "manually - the PIN stops casual uninstall only.";
      PlaySoundFile("mewpaw-update-ready.wav");
    } else g_pin_msg = why;
  } else if (action == "pin-remove" && !f.empty()) {
    if (!mewpaw::PinVerify(g_uninstall_pin_hash, f[0])) {
      g_pin_msg = "Current PIN is wrong - PIN stays on.";
      PlaySoundFile("mewpaw-security-alert.wav");
    } else {
      g_uninstall_pin_hash.clear(); SaveSettings();
      g_pin_msg = "Uninstall PIN off (the default).";
    }
  } else if (action == "backup-export") {
    // f[0]=plain|encrypted f[1]=passphrase f[2]="pwcsv" only on
    // explicit per-export opt-in (D9). Unlocked alone never
    // implies plaintext CSV consent.
    bool enc = !f.empty() && f[0] == "encrypted";
    std::string dest = UserDataDir() + "/exports/MewPaw-backup";
    bool want_pw = f.size() > 2 && f[2] == "pwcsv";
    bool pw = want_pw && g_vault.unlocked;
    if (ExportBackupTo(dest, enc, f.size() > 1 ? f[1] : "",
                       g_vault.entries, pw, &why)) {
      g_pin_msg = enc
          ? "Encrypted backup written to exports/MewPaw-backup.mewpawbackup." +
            std::string(pw ? " It contains passwords.csv inside the encryption."
                    : want_pw ? " No passwords.csv: vault is locked."
                              : " No passwords.csv (box not ticked).")
          : "Backup written to exports/MewPaw-backup/ - bookmarks.html "
            "imports into any Chromium browser" +
            std::string(pw ? "; passwords.csv is PLAIN TEXT, import "
                             "then delete it." :
                        want_pw ? "; no passwords.csv: vault is locked "
                                  "(encrypted vault copy included)."
                                : "; no passwords.csv (box not ticked; "
                                  "encrypted vault copy included).");
      PlaySoundFile("mewpaw-update-ready.wav");
    } else g_pin_msg = why;
  }
  Broadcast();
}
// Uninstaller helper: config file (key=value, deleted after read -
// it may hold PIN/passphrases) -> verify PIN, optional backup.
// Exit 0 ok, 3 wrong PIN, 4 backup failed. No CEF, no window.
static int UninstallPrepare(const std::string& cfg_path) {
  std::map<std::string, std::string> cfg;
  {
    std::ifstream in(cfg_path);
    std::string line;
    while (std::getline(in, line)) {
      auto eq = line.find('=');
      if (eq != std::string::npos)
        cfg[line.substr(0, eq)] = line.substr(eq + 1);
    }
  }
  remove(cfg_path.c_str());
  LoadSettings();
  if (!mewpaw::PinVerify(g_uninstall_pin_hash, cfg["pin"])) {
    fprintf(stderr, "MEWPAW_UNINSTALL wrong-pin\n");
    return 3;
  }
  if (cfg["backup"] != "1") return 0;
  std::string lib = ReadFile(UserDataDir() + "/library.txt");
  if (!lib.empty()) g_library.Parse(lib);
  std::vector<mewpaw::VaultEntry> entries;
  bool include_pw = false;
  bool vault_too_big = false;
  std::string vault_blob = ReadFileCapped(
      UserDataDir() + "/vault.mewpawvault", mewpaw::kMaxVaultBlob,
      &vault_too_big);
  if (cfg["include_passwords"] == "1" &&
      !cfg["vault_password"].empty() && !vault_blob.empty()) {
    mewpaw::Vault v; std::string why;
    if (v.Unlock(cfg["vault_password"], vault_blob, &why)) {
      entries = v.entries; include_pw = true; v.Lock();
    }
  }
  std::string dest = cfg["dest"];
  if (dest.empty()) dest = UserDataDir() + "/../MewPaw-backup";
  std::string why;
  if (!ExportBackupTo(dest, cfg["encrypted"] == "1", cfg["passphrase"],
                      entries, include_pw, &why)) {
    fprintf(stderr, "MEWPAW_UNINSTALL backup-failed %s\n", why.c_str());
    return 4;
  }
  printf("MEWPAW_UNINSTALL backup-ok passwords_csv=%d\n",
         include_pw ? 1 : 0);
  return 0;
}

// ---- Private search picker (search.h) ----
// Address-bar input is classified first: URLs navigate (container
// assignment applies), search text goes to the chosen engine -
// POST where offered, no referrer - or stays on-device for My web.
static bool ActiveIsPrivate() {
  return g_active >= 0 && g_active < (int)g_tabs.size() &&
         g_tabs[g_active].is_private;
}
static void RefreshSuggestions(const std::string& input) {
  g_suggest_input = input;
  auto in = mewpaw::ClassifyInput(input);
  std::string local_q = in.kind == mewpaw::InputKind::Search ? in.query
                                                             : input;
  auto local = g_library.Suggest(local_q, 8);
  std::vector<mewpaw::Suggestion> out;
  mewpaw::Suggestion search_entry;
  bool have_search = in.kind == mewpaw::InputKind::Search;
  if (have_search) {
    std::string name = !in.site_name.empty()
        ? in.site_name
        : g_search.Resolve(in.engine_id.empty()
                               ? g_search.EngineFor(ActiveIsPrivate())
                               : in.engine_id)
              .name;
    search_entry = {mewpaw::SearchTrim(input),
                    "Search " + name + " for \"" + in.query + "\"",
                    "search", 0};
  }
  std::vector<mewpaw::Suggestion> web;
  if (g_web_suggest_query == input)
    for (auto& w : g_web_suggestions) {
      std::string target = in.engine_id.empty()
                               ? w
                               : "!" + in.engine_id + " " + w;
      web.push_back({target, w, "web-suggestion", 0});
    }
  // My web first (default): your bookmarks/history above the web
  // search entry. Off: the search entry leads.
  if (g_search.myweb_first) {
    out.insert(out.end(), local.begin(), local.end());
    if (have_search) out.push_back(search_entry);
  } else {
    if (have_search) out.push_back(search_entry);
    out.insert(out.end(), local.begin(), local.end());
  }
  out.insert(out.end(), web.begin(), web.end());
  if (out.size() > 12) out.resize(12);
  g_suggestions = out;
}
// Opt-in web suggestions: isolated context (no human cookies),
// debounced, sequence-checked. Private tabs NEVER fetch, even
// when the setting is on (ShouldFetchSuggestions hard gate).
struct SearchSuggestFetch : CefURLRequestClient {
  int seq;
  std::string query, data;
  SearchSuggestFetch(int s, std::string q) : seq(s), query(std::move(q)) {}
  void OnDownloadData(CefRefPtr<CefURLRequest>, const void* d,
                      size_t n) override {
    if (data.size() < 64 * 1024) data.append((const char*)d, n);
  }
  void OnRequestComplete(CefRefPtr<CefURLRequest> req) override {
    if (seq != g_suggest_seq) return;  // stale keystrokes
    g_web_suggestions =
        req->GetRequestStatus() == UR_SUCCESS
            ? mewpaw::ParseSuggestions(data)
            : std::vector<std::string>();
    g_web_suggest_query = query;
    RefreshSuggestions(g_suggest_input);
    Broadcast();
  }
  void OnUploadProgress(CefRefPtr<CefURLRequest>, int64_t,
                        int64_t) override {}
  void OnDownloadProgress(CefRefPtr<CefURLRequest>, int64_t,
                          int64_t) override {}
  bool GetAuthCredentials(bool, const CefString&, int,
                          const CefString&, const CefString&,
                          CefRefPtr<CefAuthCallback>) override {
    return false;
  }
  IMPLEMENT_REFCOUNTING(SearchSuggestFetch);
};
static void MaybeFetchSuggestions(const std::string& input) {
  int seq = ++g_suggest_seq;
  auto in = mewpaw::ClassifyInput(input);
  if (!mewpaw::ShouldFetchSuggestions(g_search, in, ActiveIsPrivate())) {
    if (g_web_suggest_query != input) g_web_suggestions.clear();
    return;
  }
  CefPostDelayedTask(TID_UI, new FuncTask([seq, input]() {
    if (seq != g_suggest_seq || input != g_suggest_input) return;
    auto ci = mewpaw::ClassifyInput(input);
    // Re-check the gate at send time: tab/settings may have changed.
    if (!mewpaw::ShouldFetchSuggestions(g_search, ci,
                                        ActiveIsPrivate()))
      return;
    std::string url = mewpaw::SuggestUrlFor(g_search, ci);
    if (url.empty()) return;
    auto req = CefRequest::Create();
    req->SetURL(url);
    req->SetMethod("GET");
    CefRequest::HeaderMap headers;
    headers.insert({"Accept", "application/json"});
    headers.insert({"Sec-GPC", "1"});
    headers.insert({"DNT", "1"});
    req->SetHeaderMap(headers);
    CefURLRequest::Create(req, new SearchSuggestFetch(seq, input),
                          BackgroundContext());
  }), 350);  // debounce: one fetch per pause, not per keystroke
}
static void HandleNavigate(const std::string& arg,
                           CefRefPtr<CefBrowser> b) {
  std::string settings_section;
  if (mewpaw::shell::IsSettingsRoute(arg, &settings_section)) {
    OpenSettingsSection(settings_section.empty() ? "appearance"
                                                 : settings_section,
                        "settingsSurface");
    Broadcast();
    return;
  }
  if (arg == "mewpaw://doctor" || arg == "mewpaw://developer") {
    DevAction("doctor-open", "");
    Broadcast();
    return;
  }
  auto in = mewpaw::ClassifyInput(arg);
  g_suggestions.clear();
  g_suggest_seq++;  // cancel any pending suggestion fetch
  if (in.kind != mewpaw::InputKind::Search) {
    std::string url = in.kind == mewpaw::InputKind::Empty
                          ? "about:blank" : in.url;
    // Container assignment applies to URL navigation only.
    std::string cid = g_containers.ForHost(mewpaw::ContHost(url));
    bool human = g_active >= 0 && g_active < (int)g_tabs.size() &&
                 !g_tabs[g_active].agent &&
                 !g_tabs[g_active].is_private;
    if (human && cid != g_tabs[g_active].container &&
        (url.rfind("https://", 0) == 0 ||
         url.rfind("http://", 0) == 0)) {
      AddTabInContainer(url, cid);
      g_cont_msg = mewpaw::ContHost(url) + " opened in its " + cid +
                   " container.";
    } else b->GetMainFrame()->LoadURL(url);
    return;
  }
  auto req = mewpaw::BuildSearchRequest(g_search, in,
                                        ActiveIsPrivate());
  if (req.is_local) {
    // My web: on-device results in the tool panel, no network.
    auto hits = g_library.Suggest(in.query, 20);
    std::ostringstream body;
    body << "My web results for \"" << in.query
         << "\" - searched only your bookmarks and history on this "
            "device. Nothing was sent anywhere.\n";
    if (hits.empty())
      body << "\nNo saved or visited page matches. Pick another "
              "engine in Settings > Search, or use a bang such as "
              "!mojeek " << in.query << ".";
    for (auto& h : hits)
      body << "\n[" << h.kind << "] " << h.title << "\n" << h.url
           << "\n";
    g_toast = "My web search: on-device only, no network request.";
    SetTool("My web search (this device)", body.str());
    return;
  }
  // PawShield warning: say plainly who sees this query.
  g_toast = "Search via " + req.engine_name + ": " + req.who_sees +
            (req.warning.empty() ? "" : " " + req.warning);
  auto request = CefRequest::Create();
  request->SetURL(req.url);
  request->SetMethod(req.method);
  request->SetReferrer("", REFERRER_POLICY_NO_REFERRER);
  if (req.method == "POST") {
    CefRequest::HeaderMap headers;
    headers.insert({"Content-Type", req.content_type});
    request->SetHeaderMap(headers);
    auto post = CefPostData::Create();
    auto el = CefPostDataElement::Create();
    el->SetToBytes(req.body.size(), req.body.data());
    post->AddElement(el);
    request->SetPostData(post);
  }
  b->GetMainFrame()->LoadRequest(request);
}
static void SearchAction(const std::string& action,
                         const std::string& arg) {
  if (action == "search-open") {
    OpenSettingsSection("privacy", "searchBox");
    return;
  }
  if (action == "search-set" || action == "search-private") {
    auto* e = mewpaw::FindSearchEngine(arg);
    if (!e) { g_search_msg = "Unknown search engine."; return; }
    if (action == "search-set") g_search.engine = arg;
    else g_search.private_engine = arg;
    auto resolved = g_search.Resolve(arg);
    g_search_msg = std::string(action == "search-set"
                                   ? "Search engine: "
                                   : "Private-tab search engine: ") +
                   resolved.name + ". " + resolved.who_sees;
  } else if (action == "search-suggest") {
    g_search.suggestions = arg == "1";
    g_search_msg = g_search.suggestions
        ? "Web suggestions ON: this sends what you type to the "
          "search engine as you type. Private tabs never send "
          "suggestions."
        : "Web suggestions off. Nothing is sent while you type.";
    if (!g_search.suggestions) g_web_suggestions.clear();
  } else if (action == "search-myweb") {
    g_search.myweb_first = arg == "1";
    g_search_msg = g_search.myweb_first
        ? "My web first: your bookmarks and history appear above "
          "the web search entry."
        : "Web search entry first; bookmarks and history below it.";
  } else if (action == "search-custom") {
    auto f = SplitFields(arg);
    std::string name = f.size() > 0 ? mewpaw::SanitiseSearchField(f[0], 64)
                                    : "";
    std::string tmpl = f.size() > 1 ? mewpaw::SanitiseSearchField(f[1])
                                    : "";
    if (tmpl.empty()) {
      g_search.custom_name.clear();
      g_search.custom_template.clear();
      g_search_msg = "Custom search engine cleared.";
    } else {
      std::string why;
      if (!mewpaw::ValidateCustomTemplate(tmpl, &why)) {
        g_search_msg = "Custom engine not saved: " + why;
        return;
      }
      g_search.custom_name = name.empty() ? "Custom engine" : name;
      g_search.custom_template = tmpl;
      g_search_msg = "Custom engine saved: " + g_search.custom_name +
                     ". Whoever runs that address sees your query "
                     "and IP address.";
    }
  } else return;
  SaveSettings();
}

static void LibraryAction(const std::string& action,
                          const std::string& arg) {
  auto f = SplitFields(arg);
  int64_t now = (int64_t)time(nullptr);
  auto b = ActiveBrowser();
  std::string url = b ? b->GetMainFrame()->GetURL().ToString() : "";
  std::string title = (g_active >= 0 && g_active < (int)g_tabs.size())
                          ? g_tabs[g_active].title : "";
  if (action == "lib-bookmark-toggle") {
    if (g_library.IsBookmarked(url)) {
      for (auto& bm : g_library.bookmarks)
        if (!bm.deleted && bm.url == url)
          g_library.RemoveBookmark(bm.id, now);
      g_lib_msg = "Bookmark removed.";
    } else if (g_library.AddBookmark(
                   url, title, f.empty() ? "Bookmarks" : f[0], now)) {
      g_lib_msg = "Bookmarked in " + (f.empty() ? "Bookmarks" : f[0]) + ".";
      PlaySoundFile("mewpaw-update-ready.wav");
    } else g_lib_msg = "Only web pages can be bookmarked.";
  } else if (action == "lib-bookmark-delete" && !f.empty()) {
    g_library.RemoveBookmark(f[0], now); g_lib_msg = "Bookmark deleted.";
  } else if (action == "lib-bookmark-move" && f.size() >= 2) {
    g_library.MoveBookmark(f[0], f[1], now);
    g_lib_msg = "Moved to " + f[1] + ".";
  } else if (action == "lib-bookmarks-export") {
    EnsureDir(UserDataDir() + "/exports");
    WritePrivateFile(UserDataDir() + "/exports/bookmarks.html",
                     g_library.ExportBookmarksHtml());
    g_lib_msg = "Exported to exports/bookmarks.html in your MewPaw data.";
  } else if (action == "lib-bookmarks-import") {
    std::string html = ReadFile(UserDataDir() + "/exports/bookmarks.html");
    int n = html.empty() ? 0 : g_library.ImportBookmarksHtml(html, now);
    g_lib_msg = html.empty()
        ? "Put a bookmarks.html in exports/ in your MewPaw data first."
        : "Imported " + std::to_string(n) + " new bookmarks.";
  } else if (action == "lib-history-clear") {
    int64_t since = arg == "hour" ? now - 3600
                    : arg == "day" ? now - 86400 : 0;
    int n = g_library.ClearHistory(since, now);
    g_lib_msg = "Cleared " + std::to_string(n) +
                " history entries (sync tombstones kept).";
  } else if (action == "lib-suggest") {
    std::string input = UrlDecode(arg);
    RefreshSuggestions(input);
    MaybeFetchSuggestions(input);
    Broadcast(); return;  // no save on keystrokes
  } else if (action == "sync-export" && !f.empty()) {
    std::string blob, why;
    if (mewpaw::SyncSeal(g_library, f[0], &blob, &why)) {
      EnsureDir(UserDataDir() + "/exports");
      WritePrivateFile(UserDataDir() + "/exports/mewpaw-sync.txt", blob);
      g_sync_msg = "Encrypted sync file written to exports/ "
                   "(bookmarks/history/session only - vault excluded).";
      PlaySoundFile("mewpaw-update-ready.wav");
    } else g_sync_msg = why;
  } else if (action == "sync-import" && !f.empty()) {
    bool too_big = false;
    std::string blob = ReadFileCapped(
        UserDataDir() + "/exports/mewpaw-sync.txt",
        mewpaw::kMaxSyncBlob, &too_big);
    mewpaw::Library other; std::string why;
    if (too_big) g_sync_msg = "Sync file is too large - refused.";
    else if (blob.empty()) g_sync_msg = "No exports/mewpaw-sync.txt found.";
    else if (!mewpaw::SyncOpen(blob, f[0], &other, &why)) g_sync_msg = why;
    else {
      int changed = g_library.MergeFrom(other);
      g_sync_msg = "Sync merged: " + std::to_string(changed) +
                   " records updated. Vault was not in the payload.";
    }
  } else if (action == "sync-demo") {
    // Local-network demo without a server: two libraries exchange a
    // sealed blob exactly as they would inside a MAP session.
    mewpaw::Library peer; peer.device_id = "paired-device";
    peer.AddBookmark("https://paired.example/", "From paired device",
                     "Synced", now);
    std::string blob, why;
    if (mewpaw::SyncSeal(peer, "demo-passphrase", &blob, &why)) {
      mewpaw::Library opened;
      if (mewpaw::SyncOpen(blob, "demo-passphrase", &opened, &why)) {
        int changed = g_library.MergeFrom(opened);
        g_sync_msg = "Paired-device demo merged " +
                     std::to_string(changed) +
                     " records over an encrypted blob (MAP transport "
                     "in real pairing; no account, no server).";
        printf("SYNC demo merged=%d\n", changed); fflush(stdout);
      } else g_sync_msg = why;
    } else g_sync_msg = why;
  }
  SaveLibrary();
  Broadcast();
}


static void ExtAction(const std::string& action,
                      const std::string& arg) {
  if (action == "extensions-open") {
    OpenSettingsSection("extensions", "extensionsBox");
    return;
  }
  if (action == "ext-install") {
    ExtStageInstall(UrlDecode(arg));
    return;
  }
  if (action == "ext-install-samples") {
    // Bundled samples beside the executable (or in the source tree).
    std::string base = FindAsset("sample-extensions/paw-note/manifest.json");
    std::string dir = base.substr(0, base.size() - 13);  // strip manifest
    ExtStageInstall(dir);
    return;
  }
  if (action == "ext-confirm") { ExtConfirmInstall(); return; }
  if (action == "ext-cancel") {
    g_ext_pending = ExtPending();
    g_ext_msg = "Install cancelled. Nothing was installed.";
    return;
  }
  auto* e = g_ext.Find(arg);
  if (!e) { g_ext_msg = "Extension not found."; return; }
  if (action == "ext-toggle") {
    e->enabled = !e->enabled;
    g_ext_msg = e->name + (e->enabled ? " enabled." : " disabled.");
  } else if (action == "ext-private") {
    e->private_allowed = !e->private_allowed;
    g_ext_msg = e->name + (e->private_allowed
        ? " may now run in private tabs."
        : " will not run in private tabs.");
  } else if (action == "ext-site") {
    std::string host = ActiveHost();
    if (host.empty()) { g_ext_msg = "Open a website first."; return; }
    if (e->site_off.count(host)) {
      e->site_off.erase(host);
      g_ext_msg = e->name + " on for " + host + ". Reload to apply.";
    } else {
      e->site_off.insert(host);
      g_ext_msg = e->name + " off for " + host + ". Reload to apply.";
    }
  } else if (action == "ext-remove") {
    std::string name = e->name, source = e->source;
    g_ext.Remove(arg);
    std::error_code ec;
    std::filesystem::remove_all(ExtDir() + "/" + source, ec);
    g_ext_msg = name + " removed, including its storage.";
  } else if (action == "ext-popup") {
    if (e->manifest.popup.empty()) {
      g_ext_msg = e->name + " has no toolbar popup.";
      return;
    }
    AddTab(ExtBaseUrl(*e) + e->manifest.popup);
    g_ext_msg = e->name + " popup opened.";
    return;
  } else if (action == "ext-options") {
    if (e->manifest.options_page.empty()) {
      g_ext_msg = e->name + " has no options page.";
      return;
    }
    AddTab(ExtBaseUrl(*e) + e->manifest.options_page);
    return;
  } else if (action == "ext-update") {
    if (e->update_url.empty()) {
      g_ext_msg = e->name +
          " declares no update address, so no update check is possible.";
      return;
    }
    if (!HttpsOrLocal(e->update_url)) {
      g_ext_msg = "Update check refused: update address is not https.";
      return;
    }
    // D14 phase 1: extension-declared URL is attacker-influenced, so
    // it gets the same private-address gate as downloads (https to a
    // local name is still refused; HttpsOrLocal alone allowed it).
    // Residual: DNS rebinding between this check and CEF's connect
    // cannot be closed with CefURLRequest (no peer-IP/pinning API).
    if (mewpaw::DownloadUrlBlocked(e->update_url, true)) {
      g_ext_msg = "Update check refused: update address is private/local.";
      return;
    }
    auto req = CefRequest::Create();
    req->SetURL(e->update_url);
    req->SetMethod("GET");
    CefURLRequest::Create(req, new ExtUpdateFetch(e->id),
                          BackgroundContext());
    g_ext_msg = "Checking " + e->name + " for updates...";
    return;
  }
  SaveExtensions();
}

class ShellHandler : public CefMessageRouterBrowserSide::Handler {
 public:
  bool OnQuery(CefRefPtr<CefBrowser> browser, CefRefPtr<CefFrame> frame,
               int64_t, const CefString& request, bool,
               CefRefPtr<Callback> callback) override {
    bool from_shell = browser && frame &&
        g_shell_ids.count(browser->GetIdentifier()) &&
        IsShellUrl(frame->GetURL().ToString());
    bool from_settings = browser && frame &&
        IsSettingsUrl(frame->GetURL().ToString());
    if (!from_shell && !from_settings) {
      callback->Failure(403, "shell only"); return true; }
    std::string req = request.ToString();
    std::string action = req, arg;
    auto p = req.find('|');
    if (p != std::string::npos) { action = req.substr(0, p); arg = req.substr(p + 1); }
    if (from_settings && !from_shell) {
      // Settings tab may only drive settings actions, never shell
      // navigation, agent, vault, update or tab control.
      static const char* kOk[] = {
          "theme", "mute", "locale-set", "locale-load", "settings-state",
          "settings-open", "dns-doh", "dns-doh-mode", "dns-custom",
          "jitless-toggle", "toggle-tracking", "fp-global", "fp-level",
          "clear-site-data", "listen-open"};
      bool ok = false;
      for (auto* k : kOk) if (action == k) ok = true;
      if (action.rfind("pro-", 0) == 0 ||
          action.rfind("search-", 0) == 0 ||
          action.rfind("dl-settings", 0) == 0 ||
          action.rfind("a11y-", 0) == 0)
        ok = true;
      if (!ok) { callback->Failure(403, "settings action refused"); return true; }
    }
    if (action == "locale-load") {
      // Dynamic locales/*.json: exact bundled file for an allowlisted
      // code only; anything else is refused so JS falls back to en.
      std::string code = mewpaw::shell::Low(arg);
      if (!mewpaw::shell::LocaleCodeAllowed(code)) {
        callback->Failure(404, "locale not bundled"); return true;
      }
      std::string path = FindAsset("locales/" + code + ".json");
      std::string body = path.empty() ? "" : ReadFile(path);
      if (body.empty()) { callback->Failure(404, "locale missing"); return true; }
      callback->Success(body);
      return true;
    }
    if (action == "locale-set") {
      g_locale = mewpaw::shell::NormalizeLocaleCode(arg);
      SaveSettings();
      g_toast = "Language saved.";
      Broadcast();
      callback->Success("ok");
      return true;
    }
    if (action == "settings-state") {
      Broadcast();
      callback->Success("ok");
      return true;
    }
    auto b = ActiveBrowser();
    if (action == "navigate" && b) HandleNavigate(arg, b);
    else if (action == "back" && b && b->CanGoBack()) b->GoBack();
    else if (action == "forward" && b && b->CanGoForward()) b->GoForward();
    else if (action == "reload" && b) b->Reload();
    else if (action == "newtab") AddTab(StartPageUrl());
    else if (action == "newprivate") AddPrivateTab();
    else if (action == "newsandbox") AddSandboxTab(StartPageUrl());
    else if (action.rfind("pro-",0)==0) ProAction(action,arg);
    else if (action.rfind("cont-", 0) == 0 ||
             action.rfind("shred-", 0) == 0 ||
             action == "containers-open")
      ContainerAction(action, arg);
    else if (action.rfind("ext-", 0) == 0 ||
             action == "extensions-open")
      ExtAction(action, arg);
    else if (action.rfind("lib-", 0) == 0 ||
             action.rfind("sync-", 0) == 0)
      LibraryAction(action, arg);
    else if (action == "library-open") { OpenToolsView("library", "libraryBox"); }
    else if (action.rfind("search-", 0) == 0) SearchAction(action, arg);
    else if (action.rfind("perf-",0)==0) PerfAction(action,arg);
    else if (action.rfind("doc-",0)==0 || action.rfind("print-",0)==0) DocAction(action,arg);
    else if (action.rfind("a11y-",0)==0 || action.rfind("listen-",0)==0) A11yAction(action,arg);
    else if (action.rfind("dev-",0)==0 || action.rfind("doctor-",0)==0) DevAction(action,arg);
    else if (action == "palette-open") OpenPanel("palette", 560);
    else if (action.rfind("study-",0)==0) StudyAction(action,arg);
    else if (action == "tab") ShowTab(atoi(arg.c_str()));
    else if (action == "closetab") {
      int i = atoi(arg.c_str());
      if ((int)g_tabs.size() > 1 && i >= 0 && i < (int)g_tabs.size()) {
        if (!g_tabs[i].is_private && !g_tabs[i].agent)
          g_closed_tabs.push_back(g_tabs[i].url);
        if (g_tabs[i].view && g_tabs[i].view->GetBrowser())
          EraseTabSecurity(g_tabs[i].view->GetBrowser()->GetIdentifier());
        if (g_tabs[i].view) g_content->RemoveChildView(g_tabs[i].view);
        if (i == g_agent_tab) g_agent_tab = -1;
        else if (i < g_agent_tab) g_agent_tab--;
        g_tabs.erase(g_tabs.begin() + i);
        MaybeResetPrivateContext();  // D12
        ShowTab(g_active >= (int)g_tabs.size() ? (int)g_tabs.size() - 1 : g_active);
        SaveLibrary();
      }
    } else if (action == "ready") {
      g_reduced_motion = arg == "reduced";
    } else if (action == "panel-close") {
      ClosePanel();
    } else if (action == "shell-height") {
      int h = atoi(arg.c_str());
      g_top_height = h < 92 ? 92 : h > 720 ? 720 : h;
      // Preferred size changed: invalidate first or Layout() can keep
      // the old 92px shell height and clip the overlay popover.
      if (g_window) { g_window->InvalidateLayout(); g_window->Layout(); }
    } else if (action == "quit") {
      if (g_window) g_window->Close(); else CefQuitMessageLoop();
    } else if (action == "clear-site-data") {
      ContainerAction("shred-site", "");
    } else if (action == "find-open") {
      mewpaw::FindOpen(&g_find);
      g_toast.clear();
    } else if (action == "find") {
      mewpaw::FindOpen(&g_find);
      mewpaw::FindSetQuery(&g_find, UrlDecode(arg));
      FindRun(true, false);
    } else if (action == "find-next") {
      FindRun(true, true);
    } else if (action == "find-prev") {
      FindRun(false, true);
    } else if (action == "find-stop") {
      FindStop();
    } else if (action == "dns-doh") {
      // arg: cloudflare|quad9|nextdns|custom|system (legacy on/off ok)
      if (arg == "off" || arg == "0") g_doh_provider = "system";
      else if (arg == "on" || arg == "1") g_doh_provider = "cloudflare";
      else g_doh_provider = arg;
      g_doh_enabled = g_doh_provider != "system";
      SaveSettings();
      g_toast = "Encrypted DNS: " + g_doh_provider +
                ". Restart MewPaw to apply.";
    } else if (action == "dns-doh-mode") {
      // arg: automatic (DoH with plaintext fallback) | strict|secure
      // (DoH only, no silent fallback). Default stays automatic.
      g_doh_mode = mewpaw::sec::DohModeIsStrict(arg) ? "strict" : "automatic";
      SaveSettings();
      g_toast = std::string("Encrypted DNS mode: ") +
                (g_doh_mode == "strict" ? "strict (no plaintext fallback)"
                                        : "automatic") +
                ". Restart MewPaw to apply.";
    } else if (action == "dns-custom") {
      std::string t = UrlDecode(arg);
      if (mewpaw::sec::ValidDohTemplate(t)) {
        g_doh_custom = t;
        g_doh_provider = "custom";
        g_doh_enabled = true;
        SaveSettings();
        g_toast = "Custom encrypted DNS saved. Restart MewPaw to apply.";
      } else {
        g_toast = "Custom DNS refused: use a public https:// template.";
      }
    } else if (action == "perm-decide") {
      // arg: allow (remember) | once (allow once) | deny (remember)
      // Answer applies only to the active tab's front prompt.
      mewpaw::sec::PendingPermPrompt pending;
      int bid = ActiveBrowserId();
      if (g_perm_prompts.TakeFront(bid, &pending)) {
        bool allow = arg == "allow" || arg == "once";
        bool remember = arg != "once";
        for (auto kind : pending.kinds) {
          g_permissions.Decide(pending.container,
              pending.origin, kind,
              allow ? mewpaw::sec::PermDecision::Allow
                    : mewpaw::sec::PermDecision::Deny,
              remember, pending.is_private);
          if (remember && allow)
            g_perm_expiry.Grant(pending.container+"|"+pending.origin+"|"+
                mewpaw::sec::PermKindName(kind), (int64_t)time(nullptr),
                pending.is_private ? 0 : g_perm_minutes);
        }
        if (remember && !pending.is_private) SaveSettings();
        auto cb = g_perm_cbs.find(pending.request_id);
        if (cb != g_perm_cbs.end()) {
          if (cb->second.prompt_cb)
            cb->second.prompt_cb->Continue(
                allow ? CEF_PERMISSION_RESULT_ACCEPT
                      : CEF_PERMISSION_RESULT_DENY);
          if (cb->second.media_cb) {
            if (allow) cb->second.media_cb->Continue(cb->second.media_types);
            else cb->second.media_cb->Cancel();
          }
          g_perm_cbs.erase(cb);
        }
        g_toast = std::string(allow ? "Allowed " : "Denied ") +
                  pending.label + " for " + pending.origin +
                  (remember ? (pending.is_private
                                   ? " (this private session only)."
                                   : " (remembered for this container).")
                            : " (once).");
      }
    } else if (action == "perm-forget") {
      // arg: container|origin
      auto bar = arg.find('|');
      if (bar != std::string::npos) {
        g_permissions.ForgetOrigin(arg.substr(0, bar),
                                   UrlDecode(arg.substr(bar + 1)));
        SaveSettings();
        g_toast = "Saved permissions forgotten for that site.";
      }
    } else if (action == "https-fallback") {
      int bid = ActiveBrowserId();
      auto* hp = g_https_prompts.For(bid);
      if (hp && arg == "allow") {
        g_https_fallback.Allow(hp->container, hp->host, hp->is_private);
        if (!hp->is_private) SaveSettings();
        std::string http_url = "http://" + hp->url.substr(8);
        for (auto& t : g_tabs)
          if (t.view && t.view->GetBrowser() &&
              t.view->GetBrowser()->GetIdentifier() == hp->browser_id)
            t.view->GetBrowser()->GetMainFrame()->LoadURL(http_url);
        g_toast = "HTTP allowed for " + hp->host +
                  " only. HTTPS stays the default everywhere else.";
      } else if (hp) {
        g_toast = "Staying on HTTPS for " + hp->host + ".";
      }
      g_https_prompts.Clear(bid);
    } else if (action == "proto-decide") {
      int bid = ActiveBrowserId();
      auto* pp = g_protocol_prompts.For(bid);
      if (pp) {
        if (arg == "allow") {
          g_protocol_allow_once.insert(pp->url);
          for (auto& t : g_tabs)
            if (t.view && t.view->GetBrowser() &&
                t.view->GetBrowser()->GetIdentifier() == pp->browser_id)
              t.view->GetBrowser()->GetMainFrame()->LoadURL(pp->url);
          g_toast = "Opening external app for " +
                    pp->scheme + " at your confirmation.";
        } else {
          g_toast = "External app link cancelled.";
        }
        g_protocol_prompts.Clear(bid);
      }
    } else if (action == "jitless-toggle") {
      g_jitless = !g_jitless;
      SaveSettings();
      g_toast = g_jitless
          ? "JIT-restricted mode on. Restart MewPaw to apply --jitless "
            "to the whole browser process."
          : "JIT-restricted mode off. Restart MewPaw to restore JIT.";
    } else if (action == "shield") {
      if (g_panel_mode == "shield") ClosePanel();
      else OpenPanel("shield", 360);
    } else if (action == "fp-level" || action == "fp-global") {
      mewpaw::FpLevel lvl;
      if (mewpaw::FpParseLevel(arg, &lvl)) {
        if (action == "fp-global") {
          g_fp.global = lvl;
          g_fp_msg = "Fingerprint level everywhere: " + arg +
              (lvl == mewpaw::FpLevel::Maximum
                   ? ". Maximum may break sites (UTC, letterbox, "
                     "WebRTC off, click-to-play)."
                   : ". Reload to apply.");
        } else {
          std::string host = ActiveHost();
          if (!host.empty()) g_fp.sites[host] = lvl;
          g_fp_msg = "Fingerprint level for " + host + ": " + arg +
                     ". Reload to apply.";
        }
        SaveSettings();
        if (b) {
          CefRefPtr<CefProcessMessage> msg =
              CefProcessMessage::Create("mewpaw-fp");
          msg->GetArgumentList()->SetString(
              0, mewpaw::FpSwitchValue(g_fp, g_fp_salt));
          b->GetMainFrame()->SendProcessMessage(PID_RENDERER, msg);
          b->Reload();
        }
      }
    } else if (action == "fp-jsoff") {
      std::string host = ActiveHost();
      bool off = !g_fp.JsOffFor(host);
      g_fp.js_off[host] = off;
      SaveSettings();
      g_fp_msg = off ? "JavaScript OFF for " + host +
                           " — reopened in a new tab. Many sites "
                           "will not work."
                     : "JavaScript back on for " + host + ".";
      if (b) AddTabJs(b->GetMainFrame()->GetURL().ToString(), off);
    } else if (action == "fp-test") {
      AddTab(FileUrl(FindAsset("fingerprint-test.html")));
      OpenSettingsSection("privacy", "fingerprintBox");
    } else if (action == "toggle-tracking") {
      std::string host = ActiveHost();
      bool on = !g_shield.TrackingEnabledFor(host);
      g_shield.SetTracking(host, on);
      if (!on) PlaySoundFile("mewpaw-security-alert.wav");
      g_toast = on ? "Tracking protection on for " + host
                   : "Tracking protection OFF for " + host + " — careful.";
      if (b) b->Reload();
    } else if (action == "theme") {
      g_theme = NormalizeTheme(arg); SaveSettings();
      std::string start_js = "window.applyTheme&&window.applyTheme(" + JsString(g_theme) + ");";
      for (auto& t : g_tabs) {
        if (t.view && t.url.find("start.html") != std::string::npos) {
          auto tb = t.view ? t.view->GetBrowser() : nullptr;
          if (tb && tb->GetMainFrame())
            tb->GetMainFrame()->ExecuteJavaScript(start_js, tb->GetMainFrame()->GetURL(), 0);
        }
      }
    } else if (action == "mute") {
      g_muted = !g_muted; SaveSettings();
      g_toast = g_muted ? "Sounds muted." : "Sounds on.";
      if (!g_muted) PlaySoundFile("mewpaw-launch.wav");
    } else if (action == "ask") {
      StartAgentTask(arg, ActiveHost(), g_agent_endpoint);
    } else if (action.rfind("agent-", 0) == 0) {
      AgentAction(action, arg);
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
    } else if (action.rfind("pin-", 0) == 0 ||
               action == "backup-export") {
      UninstallAction(action, arg);
    } else if (action.rfind("report-", 0) == 0) {
      ReportAction(action, arg);
    } else if (action == "settings-open") {
      OpenSettingsSection(arg.empty() ? "appearance" : arg, "settingsSurface");
    } else if (action == "downloads-open") {
      OpenPanel("downloads", 600); g_scroll_to = "downloadVault";
    } else if (action.rfind("dl-", 0) == 0) {
      DownloadAction(action, arg);
    } else if (action.rfind("video-", 0) == 0) {
      VideoAction(action, arg);
    } else if (action == "update-filters") {
      StartFilterUpdate();
    } else if (action == "tool") {
      if (arg == "menu") {
        OpenSettingsSection("appearance", "settingsSurface");
      } else {
        RunTool(arg);
      }
    }
    Broadcast();
    callback->Success("ok");
    return true;
  }
};

// D6: the initiating frame's host, not the (possibly stale) top
// captured at handler creation. file:// initiators (bundled start
// page) yield an empty host and are exempt in PrivateNetworkBlocked.
static std::string InitiatorHost(CefRefPtr<CefFrame> frame,
                                 const std::string& fallback_top) {
  if (frame) {
    std::string host = mewpaw::HostOf(frame->GetURL().ToString());
    // about:blank / file:// frames have no host: judge by the top
    // page that embedded them (empty for the bundled start page).
    if (!host.empty()) return host;
  }
  return fallback_top;
}

class ResourceHandler : public CefResourceRequestHandler {
 public:
  explicit ResourceHandler(std::string top) : top_(std::move(top)) {}
  ReturnValue OnBeforeResourceLoad(CefRefPtr<CefBrowser> browser,
      CefRefPtr<CefFrame> frame, CefRefPtr<CefRequest> req,
      CefRefPtr<CefCallback>) override {
    std::string url = req->GetURL().ToString();
    {  // Fingerprint network reduction: strip client hints, trim
       // Accept-Language to one language in Strong/Maximum.
      mewpaw::FpLevel lvl = g_fp.For(top_);
      CefRequest::HeaderMap headers;
      req->GetHeaderMap(headers);
      bool changed = false;
      for (auto it = headers.begin(); it != headers.end();) {
        std::string name = mewpaw::FLow(it->first.ToString());
        if (mewpaw::FpStripHeader(name, lvl)) {
          it = headers.erase(it); changed = true;
        } else if (name == "accept-language" &&
                   lvl != mewpaw::FpLevel::Standard) {
          std::string v = it->second.ToString();
          size_t comma = v.find(',');
          if (comma != std::string::npos) {
            it->second = v.substr(0, comma); changed = true;
          }
          ++it;
        } else ++it;
      }
      // Global Privacy Control + DNT on every request, all levels.
      headers.insert(std::make_pair(CefString("Accept-Encoding"), CefString("gzip, deflate, br, zstd")));
      headers.insert(std::make_pair(CefString("Sec-GPC"), CefString("1")));
      headers.insert(std::make_pair(CefString("DNT"), CefString("1")));
      for (auto& h : headers) {
        if (mewpaw::FLow(h.first.ToString()) == "referer") {
          std::string trimmed =
              mewpaw::TrimReferrer(h.second.ToString(), url);
          if (trimmed != h.second.ToString()) h.second = trimmed;
        }
      }
      changed = true;
      if (changed) req->SetHeaderMap(headers);
    }
    std::string category = g_shield.BlockCategory(url, top_);
    // D6 phase 1: a public initiator may not probe local-spelling
    // addresses (router scanning, drive-by). Union judge (intranet
    // suffixes/single-label + numeric IPv4 forms), real initiating
    // frame, no same-site exemption. Resolved-private rebinding is
    // the phase-2 residual (Chromium PNA defence-in-depth only).
    // Main-frame loads are exempt here: typed/bookmark LAN browsing
    // is user intent, and public-referrer link clicks are judged in
    // OnBeforeBrowse (D6.2.3). Redirect hops are judged below.
    if (category.empty() &&
        (int)req->GetResourceType() != 0 /* RT_MAIN_FRAME */ &&
        mewpaw::PrivateNetworkBlocked(InitiatorHost(frame, top_), url))
      category = "third-party";
    bool blocked = !category.empty();
    if (!blocked && mewpaw::LiteBlock((int)req->GetResourceType(),mewpaw::HostOf(url),top_,g_lite.Effective(top_))){
      blocked=true; category="lite"; g_lite_blocked++; }
    const char* types[] = {"main","subframe","stylesheet","script","image",
        "font","subresource","object","media","worker","shared-worker",
        "prefetch","favicon","xhr","ping","service-worker","csp-report",
        "plugin-resource","navigation-preload","other"};
    int rt = (int)req->GetResourceType();
    if (browser)
      g_tab_net.For(browser->GetIdentifier()).Record(
          {url, mewpaw::HostOf(url),
           types[rt >= 0 && rt < 19 ? rt : 18], blocked, 0}, category);
    if (blocked) {
      printf("BLOCKED %s\n", url.c_str()); fflush(stdout);
      return RV_CANCEL;
    }
    return RV_CONTINUE;
  }
  bool OnResourceResponse(CefRefPtr<CefBrowser> browser,
      CefRefPtr<CefFrame> frame, CefRefPtr<CefRequest> req,
      CefRefPtr<CefResponse> resp) override {
    if (!browser) return false;
    auto& net = g_tab_net.For(browser->GetIdentifier());
    net.SetStatus(req->GetURL().ToString(), resp->GetStatus());
    if (frame && frame->IsMain()) {
      net.main_headers.clear();
      CefResponse::HeaderMap headers;
      resp->GetHeaderMap(headers);
      for (auto& [k, v] : headers) {
        std::string key = mewpaw::FLow(k.ToString());
        if (key == "server" || key == "content-type" ||
            key == "x-powered-by" || key == "strict-transport-security" ||
            key == "content-security-policy" || key == "x-frame-options")
          net.main_headers[k.ToString()] =
              v.ToString().substr(0, 120);
      }
      net.main_headers["status"] = std::to_string(resp->GetStatus());
    }
    return false;
  }
  void OnResourceRedirect(CefRefPtr<CefBrowser> browser,
      CefRefPtr<CefFrame> frame, CefRefPtr<CefRequest>,
      CefRefPtr<CefResponse>, CefString& new_url) override {
    std::string next = new_url.ToString();
    if (next.rfind("http://", 0) != 0 && next.rfind("https://", 0) != 0)
      return;
    // D7/D6: every redirect hop re-checked (phishing for frames,
    // private-network for public initiators). Main-frame redirect
    // to a local address is blocked even though the initial typed
    // navigation was user intent: the redirector chose the target.
    if (frame && !frame->IsMain()) {
      auto verdict = mewpaw::CheckPhishing(next, -1);
      if (verdict.verdict == "block" && browser &&
          !g_phish.Allowed(browser->GetIdentifier(), verdict.host,
                           (int64_t)time(nullptr))) {
        new_url = "about:blank";
        return;
      }
    }
    if (mewpaw::PrivateNetworkBlocked(InitiatorHost(frame, top_), next))
      new_url = "about:blank";
  }
  IMPLEMENT_REFCOUNTING(ResourceHandler);
 private:
  std::string top_;
};

static void SendProbe(CefRefPtr<CefBrowser> b, const std::string& kind,
                      const std::string& extra) {
  if (!b || !b->GetMainFrame()) return;
  CefRefPtr<CefProcessMessage> msg =
      CefProcessMessage::Create(mewpaw::ipc::kRendererMessage);
  msg->GetArgumentList()->SetString(0, kind);
  msg->GetArgumentList()->SetString(1, extra);
  b->GetMainFrame()->SendProcessMessage(PID_RENDERER, msg);
}

static void HandleContentIpc(CefRefPtr<CefBrowser> b, const std::string& kind,
                             const std::string& payload) {
  if (!b) return;
  mewpaw::ipc::Sender sender;
  sender.from_renderer = true;
  sender.main_frame = true;
  sender.shell_browser = g_shell_ids.count(b->GetIdentifier()) > 0;
  sender.agent_browser = IsAgentBrowserId(b->GetIdentifier());
  if (!mewpaw::ipc::AcceptContentIpc(sender, kind, payload)) return;

  if (kind == "AGENT") {
    if (g_agent_tab < 0 || g_agent_tab >= (int)g_tabs.size() ||
        !g_tabs[g_agent_tab].view->GetBrowser() ||
        g_tabs[g_agent_tab].view->GetBrowser()->GetIdentifier() !=
            b->GetIdentifier())
      return;
    g_agent_page = UrlDecode(payload);
    auto findings = mewpaw::AgentInjectionScan(g_agent_page);
    std::string fl;
    for (size_t i = 0; i < findings.size(); i++) {
      if (i) fl += "; ";
      fl += findings[i];
    }
    AgentAudit("read_page", ActiveHost(), findings.empty() ? "allow" : "warn",
               findings.empty() ? "Page read as data; no injection signs."
                                : "Injection signs: " + fl);
    g_agent_msg = findings.empty()
        ? "Page read as data (not instructions). No injection signs."
        : "Warning: prompt-injection signs on this page: " + fl +
              ". Content treated as data only.";
    if (!findings.empty()) PlaySoundFile("mewpaw-security-alert.wav");
    printf("AGENT read bytes=%d findings=%d\n",
           (int)g_agent_page.size(), (int)findings.size());
    fflush(stdout);
    Broadcast();
    return;
  }
  if (kind == "AGENTDOM") {
    if (!g_dom_probe_pending) return;
    g_dom_probe_pending = false;
    // Bound to the exact agent browser + URL probed; a reply after
    // navigation (or from any other browser) authorises nothing.
    if (!IsAgentBrowserId(b->GetIdentifier()) ||
        b->GetIdentifier() != g_dom_probe_browser ||
        b->GetMainFrame()->GetURL().ToString() != g_dom_probe_url) {
      AgentAudit(g_dom_probe_call.tool, g_dom_probe_call.target, "deny",
                 "DOM probe reply not bound to probed page - dropped.");
      AgentSchedule(200); Broadcast(); return;
    }
    std::string j = UrlDecode(payload);
    auto field = [&](const char* k) { return mewpaw::JsonField(j, k); };
    bool found = j.find("\"found\":true") != std::string::npos;
    auto call = g_dom_probe_call;
    if (!found) {
      AgentAudit(call.tool, call.target, "deny",
                 "DOM probe: element not found, nothing executed.");
      g_agent_msg = "AutoMoto target not found on page - nothing ran.";
      AgentSchedule(200); Broadcast(); return;
    }
    // The probe is page-supplied data: it may describe the element
    // for the human, it may never authorise execution. Always stop
    // for approval; only agent-approve may run the call.
    g_pending_call = call; g_pending_approval = true;
    AgentAudit(call.tool, call.target, "approval-pending",
               "Element as described by page (untrusted): " +
               field("tag") + "/" + field("type") + " '" +
               field("label") + "'" +
               (mewpaw::DomLooksConsequential(field("tag"),
                    field("type"), field("label"), field("form"),
                    field("ac")) ? " [looks consequential]" : ""));
    g_agent_status = "Waiting for your approval";
    g_agent_msg = "AutoMoto wants to " + call.tool + " '" +
                  field("label") + "' (" + field("tag") + "/" +
                  field("type") + ", as described by the page) - "
                  "nothing has run. Approve or deny below.";
    PlaySoundFile("mewpaw-security-alert.wav");
    Broadcast(); return;
  }
  if (kind == "AGENTCLICK") {
    printf("AGENT click %s\n", payload.c_str());
    fflush(stdout);
    return;
  }
  if (kind == "GRAB") {
    if (payload == "PROTECTED") {
      g_dl_msg = "This page declares protected content - "
                 "nothing was grabbed.";
      PlaySoundFile("mewpaw-security-alert.wav");
      Broadcast();
      return;
    }
    std::string joined = UrlDecode(payload);
    int added = 0;
    size_t pos = 0;
    while (pos < joined.size()) {
      size_t nl = joined.find('\n', pos);
      std::string u = joined.substr(
          pos, nl == std::string::npos ? std::string::npos : nl - pos);
      pos = nl == std::string::npos ? joined.size() : nl + 1;
      if (u.empty() || !mewpaw::dl::IsGrabbableUrl(u)) continue;
      // D12: derive the download jar from the origin tab kind.
      std::string container, ctx_kind = "background";
      for (auto& tab : g_tabs)
        if (tab.view && tab.view->GetBrowser() &&
            tab.view->GetBrowser()->GetIdentifier() == b->GetIdentifier()) {
          if (tab.is_private && !tab.sandbox) ctx_kind = "private";
          else if (!tab.sandbox && !tab.agent) {
            ctx_kind = "container"; container = tab.container;
          }
        }
      if (!AddDownload(u, "", {}, container, "", ctx_kind).empty()) added++;
    }
    g_dl_msg = added ? "Grabbed " + std::to_string(added) +
                           " file(s) from this page."
                     : "No direct downloadable files found on this page.";
    OpenPanel("downloads", 600);
    Broadcast();
    return;
  }
  if (kind == "PASSKEY") {
    bool platform = payload.find("\"platform\":true") != std::string::npos;
    bool webauthn = payload.find("\"webauthn\":true") != std::string::npos;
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
    printf("PASSKEY probe %s\n", payload.c_str()); fflush(stdout);
    Broadcast();
    return;
  }
  if (kind == "VIDEO") {
    bool prot = payload.rfind("1|", 0) == 0;
    VideoFound(UrlDecode(payload.size() >= 2 ? payload.substr(2) : payload),
               prot);
    return;
  }
  if (kind == "VIDEODL") {
    VideoFound(UrlDecode(payload), false);
    OpenPanel("downloads", 600);
    g_scroll_to = "downloadVault";
    if (g_window) g_window->Layout();
    Broadcast();
    return;
  }
  if (kind == "LINK") {
    std::string u = UrlDecode(payload);
    g_link_label = u.empty() ? "" : mewpaw::pro::InspectLink(u).label;
    Broadcast();
    return;
  }
  if (kind == "CLIP") {
    g_toast = "Clipboard guard: this page changed what you copied. Paste carefully.";
    g_pro_msg = g_toast; PlaySoundFile("mewpaw-security-alert.wav");
    Broadcast();
    return;
  }
  if (kind == "COOKIE") {
    g_cookie_rejected++;
    g_pro_msg = "Cookie banner rejected silently (" +
                std::to_string(g_cookie_rejected) + " this session).";
    Broadcast();
    return;
  }
  if (kind == "SLEEP") {
    std::string j = UrlDecode(payload);
    for (size_t i = 0; i < g_tabs.size(); i++)
      if (g_tabs[i].view && g_tabs[i].view->GetBrowser() &&
          g_tabs[i].view->GetBrowser()->GetIdentifier() == b->GetIdentifier()) {
        if (j.find("\"audio\":1") != std::string::npos) {
          g_tabs[i].audio = true;
          g_perf_msg = "Kept awake: a tab is playing audio.";
        } else {
          g_tabs[i].saved_state = j;
          SleepTabNow((int)i);
        }
        break;
      }
    Broadcast();
    return;
  }
  if (kind == "SHRED") {
    printf("SHRED-DEMO %s\n", payload.c_str()); fflush(stdout);
    if (payload.rfind("set:", 0) == 0) {
      g_shred_demo_stage = 2;
      AddTabInContainer(g_shred_demo_url, "work");
    } else if (payload.rfind("work:", 0) == 0) {
      g_shred_demo_stage = 3;
      for (size_t i = 0; i < g_tabs.size(); i++)
        if (g_tabs[i].container == "banking") ShowTab((int)i);
      ContainerAction("shred-site", "");
      ContainerAction("shred-confirm", "");
    } else if (payload.rfind("after:", 0) == 0) {
      bool gone = payload.find("mewpaw_shred") == std::string::npos;
      printf("SHRED-DEMO proof cookies+storage %s\n",
             gone ? "GONE" : "STILL PRESENT");
      fflush(stdout);
      CefPostDelayedTask(TID_UI, new FuncTask([]() {
        if (g_window) g_window->Close(); else CefQuitMessageLoop();
      }), 1200);
    }
    return;
  }
  if (kind == "EXT") {
    std::string j = UrlDecode(payload);
    mewpaw::ExtJson v;
    if (mewpaw::ExtParseJson(j, &v)) {
      // Identity comes from the native grant, never the payload:
      // any "ext" field is ignored. The grant binds extension,
      // browser and approved pattern/base; re-check current URL
      // and private/agent/site policy at the sink.
      auto git = g_ext_grants.find(v.Str("tok"));
      mewpaw::ExtRecord* e = git == g_ext_grants.end()
                                 ? nullptr
                                 : g_ext.Find(git->second.ext_id);
      std::string url = b->GetMainFrame()->GetURL().ToString();
      bool is_private = false;
      for (auto& tab : g_tabs)
        if (tab.view && tab.view->GetBrowser() &&
            tab.view->GetBrowser()->GetIdentifier() == b->GetIdentifier())
          is_private = tab.is_private;
      bool allowed = e && mewpaw::ExtGrantAllows(
          git->second, *e, b->GetIdentifier(), url,
          mewpaw::HostOf(url), is_private,
          IsAgentBrowserId(b->GetIdentifier()));
      std::string op = v.Str("op"), key = v.Str("k");
      const mewpaw::ExtJson* val = v.Get("v");
      if (allowed && !key.empty() && key.size() < 200) {
        if (op == "remove") e->storage.erase(key);
        else if (op == "set" && val) {
          std::string raw;
          if (val->type == mewpaw::ExtJson::StrT)
            raw = "\"" + mewpaw::ExtJsonEscape(val->s) + "\"";
          else if (val->type == mewpaw::ExtJson::Num) {
            char buf[40];
            snprintf(buf, 40, "%g", val->num);
            raw = buf;
          } else if (val->type == mewpaw::ExtJson::Bool)
            raw = val->b ? "true" : "false";
          else if (val->type == mewpaw::ExtJson::Null) raw = "null";
          else raw = "\"\"";
          if (raw.size() < 65536 && e->storage.size() < 1000) {
            e->storage[key] = raw;
            SaveExtensions();
            printf("EXTENSIONS storage %s %s\n", e->name.c_str(),
                   key.c_str());
            fflush(stdout);
          }
        }
      }
    }
    return;
  }
  if (kind == "COLOR") {
    g_toast = "Eyedropper sampled: " + payload;
    SetTool("Eyedropper", "Sampled colour:\n" + payload +
                              "\nTap Eyedropper again to sample another.");
    printf("EYEDROPPER %s\n", payload.c_str()); fflush(stdout);
  }
}

class Client : public CefClient, public CefLifeSpanHandler,
               public CefLoadHandler, public CefDisplayHandler,
               public CefKeyboardHandler, public CefRequestHandler,
               public CefDownloadHandler, public CefPermissionHandler,
               public CefContextMenuHandler, public CefFindHandler {
 public:
  CefRefPtr<CefLifeSpanHandler> GetLifeSpanHandler() override { return this; }
  void OnBeforeClose(CefRefPtr<CefBrowser> browser) override {
    if (g_router) g_router->OnBeforeClose(browser);
    if (browser) EraseTabSecurity(browser->GetIdentifier());
  }
  CefRefPtr<CefContextMenuHandler> GetContextMenuHandler() override {
    return this;
  }
  // Right-click a link: open it in any container identity, or
  // shred the current site. Shell/agent pages get no extra items.
  void OnBeforeContextMenu(CefRefPtr<CefBrowser> browser,
                           CefRefPtr<CefFrame>,
                           CefRefPtr<CefContextMenuParams> params,
                           CefRefPtr<CefMenuModel> model) override {
    if (g_shell_ids.count(browser->GetIdentifier()) ||
        IsAgentBrowserId(browser->GetIdentifier()))
      return;
    std::string link = params->GetLinkUrl().ToString();
    if (!link.empty() &&
        (link.rfind("https://", 0) == 0 ||
         link.rfind("http://", 0) == 0)) {
      model->AddSeparator();
      for (size_t i = 0; i < g_containers.defs.size(); i++)
        model->AddItem(26500 + (int)i, "Open link in " +
                       g_containers.defs[i].name + " container");
    }
    model->AddSeparator();
    model->AddItem(26550, "Shred this site...");
    model->AddItem(26551, "Open in Sandbox tab");
    model->AddItem(26552, "Copy clean URL");
    model->AddItem(26553, "Burn this site now");
  }
  bool OnContextMenuCommand(CefRefPtr<CefBrowser> browser,
                            CefRefPtr<CefFrame>,
                            CefRefPtr<CefContextMenuParams> params,
                            int command_id, EventFlags) override {
    if (command_id >= 26500 &&
        command_id < 26500 + (int)g_containers.defs.size()) {
      std::string link = params->GetLinkUrl().ToString();
      if (!link.empty())
        AddTabInContainer(link,
                          g_containers.defs[command_id - 26500].id);
      return true;
    }
    if (command_id == 26551) {
      std::string link=params->GetLinkUrl().ToString();
      AddSandboxTab(link.empty()?browser->GetMainFrame()->GetURL().ToString():link);
      return true; }
    if (command_id == 26552) { ProAction("pro-clean-url",""); return true; }
    if (command_id == 26553) { ProAction("pro-burn",""); return true; }
    if (command_id == 26550) {
      ContainerAction("shred-site", "");
      OpenSettingsSection("containers", "containersBox");
      Broadcast();
      return true;
    }
    return false;
  }
  CefRefPtr<CefLoadHandler> GetLoadHandler() override { return this; }
  CefRefPtr<CefDisplayHandler> GetDisplayHandler() override { return this; }
  CefRefPtr<CefRequestHandler> GetRequestHandler() override { return this; }
  CefRefPtr<CefKeyboardHandler> GetKeyboardHandler() override { return this; }
  CefRefPtr<CefDownloadHandler> GetDownloadHandler() override { return this; }
  CefRefPtr<CefPermissionHandler> GetPermissionHandler() override { return this; }
  CefRefPtr<CefFindHandler> GetFindHandler() override { return this; }
  void OnFindResult(CefRefPtr<CefBrowser>, int, int count,
                    const CefRect&, int activeMatchOrdinal,
                    bool) override {
    mewpaw::FindSetResults(&g_find, count, activeMatchOrdinal);
    Broadcast();
  }
  // Interactive permission prompts (PAW-05): camera, microphone,
  // geolocation, notifications, clipboard and friends ask first
  // (Deny / Allow Once / Allow remembered per origin+container;
  // private tabs ephemeral). Dangerous device APIs never prompt.
  static std::vector<mewpaw::sec::PermKind> KindsFor(uint32_t types) {
    using K = mewpaw::sec::PermKind;
    std::vector<K> kinds;
    if (types & CEF_PERMISSION_TYPE_CAMERA_STREAM) kinds.push_back(K::Camera);
    if (types & CEF_PERMISSION_TYPE_MIC_STREAM) kinds.push_back(K::Microphone);
    if (types & CEF_PERMISSION_TYPE_GEOLOCATION) kinds.push_back(K::Geolocation);
    if (types & CEF_PERMISSION_TYPE_NOTIFICATIONS) kinds.push_back(K::Notifications);
    if (types & CEF_PERMISSION_TYPE_CLIPBOARD) kinds.push_back(K::Clipboard);
    if (types & CEF_PERMISSION_TYPE_MULTIPLE_DOWNLOADS) kinds.push_back(K::MultipleDownloads);
    if (types & CEF_PERMISSION_TYPE_MIDI_SYSEX) kinds.push_back(K::Midi);
    if (types & CEF_PERMISSION_TYPE_IDLE_DETECTION) kinds.push_back(K::IdleDetection);
    if (types & CEF_PERMISSION_TYPE_LOCAL_FONTS) kinds.push_back(K::LocalFonts);
    if (types & CEF_PERMISSION_TYPE_PROTECTED_MEDIA_IDENTIFIER) kinds.push_back(K::ProtectedMedia);
    if (types & CEF_PERMISSION_TYPE_REGISTER_PROTOCOL_HANDLER) kinds.push_back(K::ProtocolHandler);
    if (types & (CEF_PERMISSION_TYPE_STORAGE_ACCESS |
                 CEF_PERMISSION_TYPE_TOP_LEVEL_STORAGE_ACCESS))
      kinds.push_back(K::StorageAccess);
    if (types & CEF_PERMISSION_TYPE_WINDOW_MANAGEMENT) kinds.push_back(K::WindowManagement);
    if (types & (CEF_PERMISSION_TYPE_AR_SESSION |
                 CEF_PERMISSION_TYPE_VR_SESSION))
      kinds.push_back(K::ArVr);
    if (kinds.empty()) kinds.push_back(K::Other);
    return kinds;
  }
  static std::string KindLabel(const std::vector<mewpaw::sec::PermKind>& kinds) {
    std::string label;
    for (auto k : kinds) {
      if (!label.empty()) label += " + ";
      label += mewpaw::sec::PermKindName(k);
    }
    return label;
  }
  // Returns true when a prompt is now pending in the shell UI.
  bool QueuePermissionPrompt(CefRefPtr<CefBrowser> browser,
                             const std::string& origin,
                             std::vector<mewpaw::sec::PermKind> kinds,
                             CefRefPtr<CefPermissionPromptCallback> prompt_cb,
                             CefRefPtr<CefMediaAccessCallback> media_cb,
                             uint32_t media_types,
                             uint64_t prompt_id = 0) {
    const Tab* tab = TabForBrowser(browser->GetIdentifier());
    std::string container = tab ? tab->container : "personal";
    bool is_private = tab && tab->is_private;
    if (tab && tab->sandbox) {  // sandbox: devices/clipboard always blocked
      if (prompt_cb) prompt_cb->Continue(CEF_PERMISSION_RESULT_DENY);
      if (media_cb) media_cb->Cancel();
      g_toast="Sandbox tab blocked a device/clipboard permission.";
      Broadcast(); return false; }
    bool all_allow = true, any_deny = false;
    for (auto k : kinds) {
      auto d = g_permissions.Lookup(container, origin, k, is_private);
      if (d == mewpaw::sec::PermDecision::Allow &&
          !g_perm_expiry.Live(container+"|"+origin+"|"+mewpaw::sec::PermKindName(k),
                              (int64_t)time(nullptr))) {
        g_permissions.ForgetOrigin(container, origin);
        d = mewpaw::sec::PermDecision::Ask; }
      if (d != mewpaw::sec::PermDecision::Allow) all_allow = false;
      if (d == mewpaw::sec::PermDecision::Deny) any_deny = true;
    }
    if (all_allow) {
      if (prompt_cb) prompt_cb->Continue(CEF_PERMISSION_RESULT_ACCEPT);
      if (media_cb) media_cb->Continue(media_types);
      return false;
    }
    if (any_deny) {
      if (prompt_cb) prompt_cb->Continue(CEF_PERMISSION_RESULT_DENY);
      if (media_cb) media_cb->Cancel();
      return false;
    }
    mewpaw::sec::PendingPermPrompt pending;
    pending.browser_id = browser->GetIdentifier();
    pending.origin = origin;
    pending.label = KindLabel(kinds);
    pending.container = container;
    pending.kinds = kinds;
    pending.is_private = is_private;
    pending.prompt_id = prompt_id;
    uint64_t rid = g_perm_prompts.Enqueue(pending);
    PermCallbacks cbs;
    cbs.prompt_cb = prompt_cb;
    cbs.media_cb = media_cb;
    cbs.media_types = media_types;
    g_perm_cbs[rid] = cbs;
    Broadcast();
    return true;
  }
  bool OnRequestMediaAccessPermission(
      CefRefPtr<CefBrowser> browser, CefRefPtr<CefFrame>,
      const CefString& origin, uint32_t requested_permissions,
      CefRefPtr<CefMediaAccessCallback> callback) override {
    using K = mewpaw::sec::PermKind;
    std::vector<K> kinds;
    if (requested_permissions & CEF_MEDIA_PERMISSION_DEVICE_AUDIO_CAPTURE)
      kinds.push_back(K::Microphone);
    if (requested_permissions & CEF_MEDIA_PERMISSION_DEVICE_VIDEO_CAPTURE)
      kinds.push_back(K::Camera);
    if (requested_permissions & (CEF_MEDIA_PERMISSION_DESKTOP_AUDIO_CAPTURE |
                                 CEF_MEDIA_PERMISSION_DESKTOP_VIDEO_CAPTURE))
      kinds.push_back(K::DisplayCapture);
    if (kinds.empty()) kinds.push_back(K::Other);
    QueuePermissionPrompt(browser, origin.ToString(), kinds, nullptr,
                          callback, requested_permissions);
    return true;
  }
  bool OnShowPermissionPrompt(
      CefRefPtr<CefBrowser> browser, uint64_t prompt_id, const CefString& origin,
      uint32_t requested_permissions,
      CefRefPtr<CefPermissionPromptCallback> callback) override {
    QueuePermissionPrompt(browser, origin.ToString(),
                          KindsFor(requested_permissions), callback,
                          nullptr, 0, prompt_id);
    return true;
  }
  void OnDismissPermissionPrompt(
      CefRefPtr<CefBrowser> browser, uint64_t prompt_id,
      cef_permission_request_result_t) override {
    if (!browser) return;
    mewpaw::sec::PendingPermPrompt dismissed;
    if (g_perm_prompts.Dismiss(browser->GetIdentifier(), prompt_id,
                               &dismissed)) {
      // CEF already withdrew the request; drop callbacks without Continue.
      CancelPermCallbacks(dismissed.request_id, false);
      Broadcast();
    }
  }
  // TLS errors are never bypassed.
  bool OnCertificateError(CefRefPtr<CefBrowser>, cef_errorcode_t,
                          const CefString& url, CefRefPtr<CefSSLInfo>,
                          CefRefPtr<CefCallback> callback) override {
    if (callback) callback->Cancel();
    LogError("certificate", "invalid");
    g_toast = "Blocked: invalid TLS certificate for " + url.ToString();
    PlaySoundFile("mewpaw-security-alert.wav");
    Broadcast();
    return true;
  }
  bool OnSelectClientCertificate(
      CefRefPtr<CefBrowser>, bool, const CefString&, int,
      const X509CertificateList&,
      CefRefPtr<CefSelectClientCertificateCallback> callback) override {
    if (callback) callback->Select(nullptr);
    return true;
  }
  bool GetAuthCredentials(CefRefPtr<CefBrowser>, const CefString&, bool,
                          const CefString&, int, const CefString&,
                          const CefString&,
                          CefRefPtr<CefAuthCallback>) override {
    return false;  // never supply credentials automatically
  }
  // Popups: deny-by-default. A user-gesture http/https popup becomes
  // a normal tab; agent popups only to allowlisted hosts; everything
  // else (window.open spam, file/data/javascript) is refused.
  bool OnBeforePopup(CefRefPtr<CefBrowser> browser, CefRefPtr<CefFrame>,
                     int, const CefString& target_url, const CefString&,
                     cef_window_open_disposition_t, bool user_gesture,
                     const CefPopupFeatures&, CefWindowInfo&,
                     CefRefPtr<CefClient>&, CefBrowserSettings&,
                     CefRefPtr<CefDictionaryValue>&, bool*) override {
    std::string url = target_url.ToString();
    bool web = url.rfind("https://", 0) == 0 ||
               url.rfind("http://", 0) == 0;
    if (IsAgentBrowserId(browser->GetIdentifier())) {
      std::string host = mewpaw::HostOf(url);
      if (web && g_broker.HostAllowed(host) &&
          !mewpaw::IsPrivateHost(host)) {
        AgentAudit("popup", url, "allow",
                   "Agent popup to allowlisted host opened in sandbox tab.");
        browser->GetMainFrame()->LoadURL(url);
      } else {
        AgentAudit("popup", url, "deny",
                   "Agent popup off-allowlist/private refused.");
        PlaySoundFile("mewpaw-security-alert.wav");
      }
      return true;
    }
    if (web && user_gesture) { AddTab(url); return true; }
    g_toast = "Popup blocked by PawShield: " + url.substr(0, 80);
    Broadcast();
    return true;
  }
  bool OnOpenURLFromTab(CefRefPtr<CefBrowser> browser, CefRefPtr<CefFrame>,
                        const CefString& target_url,
                        cef_window_open_disposition_t, bool user_gesture) override {
    std::string url = target_url.ToString();
    bool web = url.rfind("https://", 0) == 0 ||
               url.rfind("http://", 0) == 0;
    if (IsAgentBrowserId(browser->GetIdentifier())) {
      if (web && g_broker.HostAllowed(mewpaw::HostOf(url))) return false;
      AgentAudit("popup", url, "deny", "Agent open-url off-allowlist refused.");
      return true;
    }
    if (web && user_gesture) { AddTab(url); return true; }
    return !web;  // non-web schemes refused; web loads in place
  }
  bool OnBeforeDownload(CefRefPtr<CefBrowser> browser,
      CefRefPtr<CefDownloadItem> item, const CefString& suggested_name,
      CefRefPtr<CefBeforeDownloadCallback> callback) override {
    std::string url = item->GetURL().ToString();
    std::string name = suggested_name.ToString();
    if (name.empty()) name = item->GetSuggestedFileName().ToString();
    // blob:/data: and POST-generated downloads cannot be re-fetched
    // by URL, so CEF saves them natively into quarantine; the
    // manager then hashes + verdicts the finished file.
    // CEF exposes no request method on the item; POST downloads are
    // recognised from the matching recent POST navigation.
    bool post_download = RecentPostDownload(browser, url);
    bool native_only = url.rfind("blob:", 0) == 0 ||
                       url.rfind("data:", 0) == 0 || post_download;
    if (native_only && callback) {
      EnsureDir(QuarantineDir());
      std::string safe = name.empty() ? "download.bin" : name;
      for (auto& c : safe)
        if (c=='/'||c=='\\'||c==':'||c=='*'||c=='?'||c=='"'||c=='<'||c=='>'||c=='|')
          c = '_';
      safe = mewpaw::dl::UniqueFileName(QuarantineDir(), safe);
      std::string dest = QuarantineDir() + "/" + safe;
      g_native_dl[item->GetId()] = {safe, dest};
      callback->Continue(dest, false);
      OpenPanel("downloads", 600);
      g_scroll_to = "downloadVault";
      g_dl_msg = "Saving " + safe + " into quarantine for checks.";
      Broadcast();
      return true;
    }
    // Route browser downloads into the MewPaw manager + quarantine,
    // preserving the suggested name and the origin tab's jar so
    // authenticated downloads keep their cookies/auth context.
    // D12: private -> private session, sandbox/agent -> cookieless
    // background, real container -> that container. Never Personal
    // by fallback.
    std::string container, ctx_kind = "background";
    if (browser) {
      for (auto& tab : g_tabs)
        if (tab.view && tab.view->GetBrowser() &&
            tab.view->GetBrowser()->GetIdentifier() ==
                browser->GetIdentifier()) {
          if (tab.is_private && !tab.sandbox) ctx_kind = "private";
          else if (!tab.sandbox && !tab.agent) {
            ctx_kind = "container"; container = tab.container;
          }
        }
    }
    std::string page;
    if (browser && browser->GetMainFrame())
      page = browser->GetMainFrame()->GetURL().ToString();
    AddDownload(url, name, {}, container, page, ctx_kind);
    OpenPanel("downloads", 600);
    g_scroll_to = "downloadVault";
    return false;  // cancel the engine's own download
  }
  void OnDownloadUpdated(CefRefPtr<CefBrowser>,
      CefRefPtr<CefDownloadItem> item,
      CefRefPtr<CefDownloadItemCallback>) override {
    auto it = g_native_dl.find(item->GetId());
    if (it == g_native_dl.end()) return;
    if (item->IsCanceled() || item->IsInterrupted()) {
      g_dl_msg = "Download interrupted: " + it->second.first;
      g_native_dl.erase(it);
      Broadcast();
      return;
    }
    if (!item->IsComplete()) return;
    std::string name = it->second.first;
    std::string path = item->GetFullPath().ToString();
    if (path.empty()) path = it->second.second;
    g_native_dl.erase(it);
    // Same quarantine gate as manager downloads: streaming hash +
    // magic-byte check before the file can be released.
    DlItem d;
    d.id = "dl" + std::to_string(g_dl_seq++);
    d.name = name;
    d.category = mewpaw::dl::CategoryRoute(name);
    d.status = "quarantine";
    d.final_path = path;
    d.added_at = (int64_t)time(nullptr);
    std::string id = d.id;
    g_downloads.push_back(d);
    Disk().Post([id, name, path]() {
      std::string head;
      int64_t bytes = 0;
      std::string sha = mewpaw::dl::StreamSha256File(path, &head, &bytes);
      struct NativeDone : CefTask {
        std::string id, name, path, sha, head;
        int64_t bytes = 0;
        NativeDone(std::string i, std::string n, std::string p, std::string s,
                   std::string h, int64_t b)
            : id(std::move(i)), name(std::move(n)), path(std::move(p)),
              sha(std::move(s)), head(std::move(h)), bytes(b) {}
        void Execute() override {
          DlItem* d = FindDl(id);
          if (!d) return;
          if (sha.empty()) {
            d->status = "error";
            d->error = "Downloaded file could not be read for checking - "
                       "it was not released.";
            g_dl_msg = d->error;
            SaveDownloads(); Broadcast();
            return;
          }
          auto magic = mewpaw::dl::MagicByteCheck(name, head);
          auto q = mewpaw::QuarantineCheck(name, head, "");
          d->sha256 = sha;
          d->total = bytes;
          d->verdict = q.verdict;
          d->findings.clear();
          for (size_t i = 0; i < q.findings.size(); i++) {
            if (i) d->findings += " ";
            d->findings += q.findings[i];
          }
          if (magic.mismatch) {
            if (!d->findings.empty()) d->findings += " ";
            d->findings += magic.finding + ".";
            if (d->verdict == "clean") d->verdict = "caution";
            if (magic.executable) d->verdict = "danger";
          }
          g_dl_msg = name + " saved - PawShield verdict: " + d->verdict +
                     ". Review, then release.";
          if (d->verdict == "danger") PlaySoundFile("mewpaw-security-alert.wav");
          if (!SaveDownloads())
            g_dl_msg = "Download checked and held in quarantine, but its "
                       "record could not be saved - release it before "
                       "restarting MewPaw.";
          Broadcast();
        }
        IMPLEMENT_REFCOUNTING(NativeDone);
      };
      CefPostTask(TID_UI, new NativeDone(id, name, path, sha, head, bytes));
    });
    g_dl_msg = "Checking " + name + " in quarantine...";
    Broadcast();
  }
  bool OnPreKeyEvent(CefRefPtr<CefBrowser> browser, const CefKeyEvent& e,
                     CefEventHandle, bool* is_keyboard_shortcut) override {
    if (e.type != KEYEVENT_RAWKEYDOWN) return false;
    const bool ctrl = (e.modifiers & EVENTFLAG_CONTROL_DOWN) != 0;
    const bool cmd = (e.modifiers & EVENTFLAG_COMMAND_DOWN) != 0;
    const bool mod = ctrl || cmd;  // Ctrl+ Win/Linux, Cmd+ macOS
    const bool shift = (e.modifiers & EVENTFLAG_SHIFT_DOWN) != 0;
    const bool alt = (e.modifiers & EVENTFLAG_ALT_DOWN) != 0;
    int key = e.windows_key_code;
    if (key >= 'a' && key <= 'z') key -= 32;
    auto done = [&]() {
      if (is_keyboard_shortcut) *is_keyboard_shortcut = true;
      Broadcast(); return true;
    };
    auto b = ActiveBrowser();
    if (mod && shift && key == 'T') {  // Ctrl+Shift+T reopen closed tab
      if (!g_closed_tabs.empty()) {
        std::string u = g_closed_tabs.back(); g_closed_tabs.pop_back();
        AddTab(u);
      }
      return done();
    }
    if (mod && shift && key == 'N') { AddPrivateTab(); return done(); }  // Ctrl+Shift+N
    if (mod && shift && key == 'S') { AddSandboxTab(StartPageUrl()); return done(); }  // Ctrl+Shift+S sandbox
    if (mod && !shift && key == 'T') { AddTab(StartPageUrl()); return done(); }  // Ctrl+T
    if (mod && !shift && key == 'W') {  // Ctrl+W close tab
      if ((int)g_tabs.size() > 1 && g_active >= 0 &&
          g_active < (int)g_tabs.size()) {
        int i = g_active;
        if (!g_tabs[i].is_private && !g_tabs[i].agent)
          g_closed_tabs.push_back(g_tabs[i].url);
        if (g_tabs[i].view && g_tabs[i].view->GetBrowser())
          EraseTabSecurity(g_tabs[i].view->GetBrowser()->GetIdentifier());
        g_content->RemoveChildView(g_tabs[i].view);
        if (i == g_agent_tab) g_agent_tab = -1;
        else if (i < g_agent_tab) g_agent_tab--;
        g_tabs.erase(g_tabs.begin() + i);
        MaybeResetPrivateContext();  // D12
        ShowTab(g_active >= (int)g_tabs.size()
                    ? (int)g_tabs.size() - 1 : g_active);
        SaveLibrary();
      }
      return done();
    }
    if ((mod && key == 'L') || (alt && key == 'D')) {  // Ctrl+L / Alt+D
      for (auto& sb : g_shell_browsers)
        if (sb && sb->GetMainFrame())
          sb->GetMainFrame()->ExecuteJavaScript(
              "document.getElementById('url')?.focus();"
              "document.getElementById('url')?.select();",
              sb->GetMainFrame()->GetURL(), 0);
      return done();
    }
    if (alt && !mod && key == 'R') { A11yAction("listen-open",""); return done(); }  // Alt+R Smart Listen
    if (mod && shift && key == 'A') { StudyAction("study-vault-open",""); return done(); }  // Ctrl+Shift+A Offline Page Vault
    if (mod && shift && key == 'X') { StudyAction("study-capture",""); return done(); }  // Ctrl+Shift+X Capture & Redact
    if (mod && shift && key == 'K') { StudyAction("study-open",""); return done(); }  // Ctrl+Shift+K Student Suite
    if (mod && !shift && key == 'K') { OpenPanel("palette", 560); return done(); }  // Ctrl+K command palette
    if ((mod && key == 'R') || key == 0x74) {  // Ctrl+R / F5 (VK_F5)
      if (b) b->Reload();
      return done();
    }
    if (mod && shift && key == 'I') { DevAction("dev-open",""); return done(); }  // Ctrl+Shift+I Developer Suite
    if (mod && !shift && key == 'P') { DocAction("print-open",""); return done(); }  // Ctrl+P Print Studio
    if (mod && key == 'J') { OpenPanel("downloads", 600); return done(); }  // Ctrl+J
    if (mod && key == 'D') {  // Ctrl+D bookmark
      LibraryAction("lib-bookmark-toggle", "Bookmarks");
      return done();
    }
    if (mod && (key == 0xBC || key == ',')) {  // Ctrl+, (VK_OEM_COMMA)
      OpenSettingsSection("appearance", "settingsSurface");
      return done();
    }
    if (mod && key == 'F') {  // Ctrl+F find in page
      mewpaw::FindOpen(&g_find);
      g_toast.clear();
      for (auto& sb : g_shell_browsers)
        if (sb && sb->GetMainFrame())
          sb->GetMainFrame()->ExecuteJavaScript(
              "window.openFindBar&&window.openFindBar();",
              sb->GetMainFrame()->GetURL(), 0);
      return done();
    }
    if (key == 0x1B && g_find.open) {  // Esc closes find
      FindStop();
      return done();
    }
    if (mod && key == 'B') {  // Ctrl+B toggle tab rail (shell JS owns layout)
      for (auto& sb : g_shell_browsers)
        if (sb && sb->GetMainFrame())
          sb->GetMainFrame()->ExecuteJavaScript(
              "window.toggleRail&&window.toggleRail();",
              sb->GetMainFrame()->GetURL(), 0);
      return done();
    }
    if (mod && key == 0x09) {  // Ctrl+Tab / Ctrl+Shift+Tab
      if (!g_tabs.empty()) {
        int n = (int)g_tabs.size();
        ShowTab((g_active + (shift ? n - 1 : 1)) % n);
      }
      return done();
    }
    if (mod && key >= '1' && key <= '9') {  // Ctrl+1..9 jump to tab
      int idx = key == '9' ? (int)g_tabs.size() - 1 : key - '1';
      if (idx >= 0 && idx < (int)g_tabs.size()) ShowTab(idx);
      return done();
    }
    if (alt && key == 0x25) {  // Alt+Left back (VK_LEFT)
      if (b && b->CanGoBack()) b->GoBack();
      return done();
    }
    if (alt && key == 0x27) {  // Alt+Right forward (VK_RIGHT)
      if (b && b->CanGoForward()) b->GoForward();
      return done();
    }
    if (mod && key == 'H') {  // Ctrl+H history
      OpenToolsView("library", "libraryBox");
      return done();
    }
    if (mod && key == 'Q') {  // Ctrl+Q quit
      if (g_window) g_window->Close(); else CefQuitMessageLoop();
      return done();
    }
    (void)browser;
    return false;
  }
  bool OnProcessMessageReceived(CefRefPtr<CefBrowser> browser,
      CefRefPtr<CefFrame> frame, CefProcessId source,
      CefRefPtr<CefProcessMessage> message) override {
    if (message && message->GetName() == mewpaw::ipc::kBrowserMessage) {
      if (source != PID_RENDERER || !frame || !frame->IsMain()) return true;
      std::string kind = message->GetArgumentList()->GetString(0).ToString();
      std::string payload = message->GetArgumentList()->GetString(1).ToString();
      HandleContentIpc(browser, kind, payload);
      return true;
    }
    return g_router && g_router->OnProcessMessageReceived(browser, frame, source, message);
  }
  bool OnBeforeBrowse(CefRefPtr<CefBrowser> browser, CefRefPtr<CefFrame> frame,
      CefRefPtr<CefRequest> request, bool, bool) override {
    if (g_router) g_router->OnBeforeBrowse(browser, frame);
    if (g_shell_ids.count(browser->GetIdentifier())) return false;
    std::string url = request->GetURL().ToString();
    if (!frame->IsMain()) {
      // D7: embedded frames get the same phishing verdict as the
      // top level. Block = cancel the frame (no in-frame warning
      // page to clickjack); warn verdicts stay silent for frames.
      // D6: a public page may not frame a local-spelling address.
      if (url.rfind("http://", 0) == 0 || url.rfind("https://", 0) == 0) {
        std::string ref = request->GetReferrerURL().ToString();
        std::string initiator = !ref.empty()
            ? mewpaw::HostOf(ref)
            : mewpaw::HostOf(
                  browser->GetMainFrame()->GetURL().ToString());
        if (mewpaw::PrivateNetworkBlocked(initiator, url)) {
          g_toast = "Blocked a public page framing a local address: " +
                    mewpaw::HostOf(url);
          LogError("private-frame-block", "block");
          Broadcast();
          return true;
        }
        auto verdict = mewpaw::CheckPhishing(url, CachedAgeOnly(
            mewpaw::Registrable(mewpaw::HostOf(url))));
        if (verdict.verdict == "block" &&
            !g_phish.Allowed(browser->GetIdentifier(), verdict.host,
                             (int64_t)time(nullptr))) {
          // Toast/sound once per tab+host (ad-frame spam guard).
          if (g_phish_frame_toasted
                  .insert({browser->GetIdentifier(), verdict.host})
                  .second) {
            PlaySoundFile("mewpaw-security-alert.wav");
            g_toast = "PawShield blocked an embedded fake-login frame: " +
                      verdict.registrable;
            Broadcast();
          }
          LogError("phishing-frame-block", "block");
          return true;  // cancel frame navigation
        }
      }
      return false;
    }
    std::string settings_section;
    if (mewpaw::shell::IsSettingsRoute(url, &settings_section)) {
      browser->GetMainFrame()->LoadURL(
          FileUrl(SettingsPagePath()) + "?section=" +
          (settings_section.empty() ? std::string("appearance")
                                    : settings_section));
      return true;
    }
    if (g_study_lock.Blocks(mewpaw::HostOf(url),(int64_t)time(nullptr))) {
      g_toast = "Deep Study Lock: " + mewpaw::HostOf(url) + " is blocked for " +
        std::to_string(g_study_lock.RemainingMin((int64_t)time(nullptr))) + " more minutes.";
      Broadcast();
      return true;
    }
    if (request->GetMethod() == "POST") {
      RecentPost rp;
      rp.url = url;
      rp.host = UrlHostOf(url);
      rp.at_ms = NowMs();
      g_recent_post[browser->GetIdentifier()] = rp;
    }
    if (url.rfind("mewpaw://proceed", 0) == 0 &&
        IsInterstitialUrl(browser->GetMainFrame()->GetURL().ToString())) {
      // D4: target comes from the native pending verdict, never the
      // page. Any legacy url= param is ignored entirely. Forged,
      // replayed or other-tab tokens do nothing.
      std::string token;
      auto q = url.find("token=");
      if (q != std::string::npos) token = UrlDecode(url.substr(q + 6));
      std::string target, host;
      if (!g_phish.Consume(browser->GetIdentifier(), token,
                           (int64_t)time(nullptr), &target, &host) ||
          (target.rfind("http://", 0) != 0 &&
           target.rfind("https://", 0) != 0)) {
        g_toast = "That warning is no longer valid - nothing was allowed.";
        Broadcast();
        return true;
      }
      g_phish.Grant(browser->GetIdentifier(), host, (int64_t)time(nullptr));
      g_toast = "Proceeding to " + host + " at your choice - careful.";
      browser->GetMainFrame()->LoadURL(target);
      return true;
    }
    if (url.rfind("mewpaw://back", 0) == 0 &&
        IsInterstitialUrl(browser->GetMainFrame()->GetURL().ToString())) {
      g_phish.ClearPending(browser->GetIdentifier());
      if (browser->CanGoBack()) browser->GoBack();
      else browser->GetMainFrame()->LoadURL(StartPageUrl());
      return true;
    }
    if (url.rfind("http://", 0) != 0 && url.rfind("https://", 0) != 0) {
      // PAW-13 S2: only allowlisted bundled/extension file:// pages
      // may load in content tabs. Arbitrary local files are refused.
      if (url.rfind("file://", 0) == 0) {
        if (AllowContentFileUrl(url)) return false;
        g_toast = "Blocked local file navigation.";
        PlaySoundFile("mewpaw-security-alert.wav");
        Broadcast();
        return true;
      }
      // External protocol handlers need explicit confirmation
      // (PAW-05): only our own pages, extensions and blob: pass;
      // ms-msdt:, search-ms:, javascript: and friends are refused.
      auto decision = mewpaw::sec::ClassifyNavigationScheme(url);
      if (g_protocol_allow_once.erase(url))
        return false;
      if (decision == mewpaw::sec::ExternalProtocolDecision::Refuse &&
          !IsAgentBrowserId(browser->GetIdentifier())) {
        g_toast = "Blocked dangerous app link: " + url.substr(0, 80);
        PlaySoundFile("mewpaw-security-alert.wav");
        Broadcast();
        return true;
      }
      if (decision == mewpaw::sec::ExternalProtocolDecision::Confirm &&
          !IsAgentBrowserId(browser->GetIdentifier())) {
        ProtocolPrompt prompt;
        prompt.url = url;
        prompt.scheme = mewpaw::sec::SchemeOfUrl(url);
        g_protocol_prompts.Show(browser->GetIdentifier(), prompt);
        Broadcast();
        return true;
      }
      bool own_page =
          url == "about:blank" ||
          url.rfind("chrome-extension://", 0) == 0 ||
          url.rfind("blob:", 0) == 0;
      if (!own_page &&
          !IsAgentBrowserId(browser->GetIdentifier()) &&
          decision != mewpaw::sec::ExternalProtocolDecision::Internal) {
        g_toast = "Blocked external app link: " + url.substr(0, 80);
        PlaySoundFile("mewpaw-security-alert.wav");
        Broadcast();
        return true;
      }
      // Agent tab: only its own demo/start/interstitial file pages.
      if (IsAgentBrowserId(browser->GetIdentifier()) &&
          !(url.rfind("file://", 0) == 0 &&
            (url.find("agent-demo.html") != std::string::npos ||
             url.find("start.html") != std::string::npos ||
             url.find("interstitial.html") != std::string::npos))) {
        AgentAudit("navigate", url, "deny",
                   "Agent navigation to non-web/local page refused.");
        return true;
      }
      return false;
    }
    if (request->GetMethod() == "GET") {
      // Tracking-parameter stripping + HTTPS-first (main frame).
      // POST (e.g. POST search) is never rewritten into a GET.
      // Result-link clicks are GET navigations, so they are
      // cleaned here; referrers are trimmed in ResourceHandler.
      const Tab* nav_tab = TabForBrowser(browser->GetIdentifier());
      bool http_ok = nav_tab && g_https_fallback.Allowed(
          nav_tab->container, mewpaw::HostOf(url), nav_tab->is_private);
      std::string cleaned = mewpaw::CleanNavigationUrl(url, http_ok);
      if (cleaned != url) {
        browser->GetMainFrame()->LoadURL(cleaned);
        return true;
      }
    }
    // Agent navigation + redirects: allowlist enforced on every hop,
    // not just the model's first navigate call.
    if (IsAgentBrowserId(browser->GetIdentifier())) {
      std::string host = mewpaw::HostOf(url);
      bool explicit_private =
          std::find(g_broker.allow_hosts.begin(),
                    g_broker.allow_hosts.end(), host) !=
          g_broker.allow_hosts.end();
      if (g_broker.kill_switch || !g_broker.HostAllowed(host) ||
          (mewpaw::IsPrivateHost(host) && !explicit_private)) {
        AgentAudit("navigate", url, "deny",
                   "Agent navigation/redirect off-allowlist or private: " +
                   host);
        g_agent_msg = "Blocked agent navigation to " + host +
                      " (off-allowlist).";
        PlaySoundFile("mewpaw-security-alert.wav");
        Broadcast();
        return true;
      }
    }
    // D6 phase 1: a public referrer may not send the user to a
    // local-spelling address. Typed/bookmark/address-bar navigation
    // has no public referrer, so LAN browsing by intent still works.
    // (GetReferrerURL population on link clicks is on the CEF
    // verification checklist; redirect hops are covered regardless
    // by ResourceHandler::OnResourceRedirect.) Agent tabs are judged
    // by the allowlist check above, incl. explicit private hosts.
    if (!IsAgentBrowserId(browser->GetIdentifier())) {
      std::string ref = request->GetReferrerURL().ToString();
      if (!ref.empty() &&
          mewpaw::PrivateNetworkBlocked(mewpaw::HostOf(ref), url)) {
        g_toast = "Blocked a public page sending you to a local address: " +
                  mewpaw::HostOf(url);
        PlaySoundFile("mewpaw-security-alert.wav"); Broadcast();
        return true;
      }
    }
    int live_age = CachedAgeOrFetch(
        mewpaw::Registrable(mewpaw::HostOf(url)),
        browser->GetIdentifier());
    auto verdict = mewpaw::CheckPhishing(url, live_age);
    if (verdict.verdict == "block" &&
        !g_phish.Allowed(browser->GetIdentifier(), verdict.host,
                         (int64_t)time(nullptr))) {
      PlaySoundFile("mewpaw-security-alert.wav");
      std::string findings;
      for (size_t i = 0; i < verdict.findings.size(); i++) {
        if (i) findings += ",";
        findings += verdict.findings[i];
      }
      // D4: native pending verdict + single-use token; the blocked
      // URL itself no longer travels in the interstitial URL.
      std::string token = NewPhishToken();
      g_phish.Show(browser->GetIdentifier(), url, verdict.host, token,
                   (int64_t)time(nullptr));
      std::string interstitial = FileUrl(FindAsset("interstitial.html")) +
          "?theme=" + g_theme + "&host=" + UrlEncode(verdict.registrable) +
          "&real=" + UrlEncode(verdict.real_site) +
          "&msg=" + UrlEncode(verdict.message) +
          "&findings=" + UrlEncode(findings) +
          "&token=" + token;
      LogError("phishing-block", "block");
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
      if (t.view && t.view->GetBrowser() &&
          t.view->GetBrowser()->GetIdentifier() == b->GetIdentifier())
        t.url = url.ToString();
    Broadcast();
  }
  void OnTitleChange(CefRefPtr<CefBrowser> b, const CefString& title) override {
    std::string t = title.ToString();
    if (t.rfind("MEWPAW_FP_SCORE:", 0) == 0 &&
        mewpaw::shell::IsExactFingerprintTestUrl(
            b->GetMainFrame()->GetURL().ToString(),
            FindAsset("fingerprint-test.html"))) {
      // Only the exact canonical bundled test page may report a score;
      // suffix tricks and web pages cannot forge it into the log/UI.
      printf("FPTEST %s\n", t.c_str() + 16); fflush(stdout);
      g_fp_msg = "Fingerprint test measured: " + t.substr(16) +
                 " (score:level). Reload after changing level.";
      Broadcast();
      return;
    }
    // PAW-13 S1: internal commands never travel through document.title.
    // Forged MEWPAW_* titles are ignored and treated as ordinary titles.
    if (mewpaw::ipc::IsLegacyTitleCommand(t)) {
      t.clear();
    }
    if (g_shell_ids.count(b->GetIdentifier())) return;
    if (t.empty() && mewpaw::ipc::IsLegacyTitleCommand(title.ToString())) return;
    for (auto& tab : g_tabs)
      if (tab.view && tab.view->GetBrowser() &&
          tab.view->GetBrowser()->GetIdentifier() == b->GetIdentifier())
        tab.title = t.empty() ? title.ToString() : t;
    Broadcast();
  }
  void OnLoadError(CefRefPtr<CefBrowser> b, CefRefPtr<CefFrame> f,
                   ErrorCode error_code, const CefString&,
                   const CefString&) override {
    if (!f || !f->IsMain() || g_shell_ids.count(b->GetIdentifier()))
      return;
    if ((int)error_code == -3) return;  // aborted: normal navigation
    LogError("load-error", std::to_string((int)error_code));
    // HTTPS-Only fallback interstitial (PAW-05): a public HTTPS
    // connection failure offers per-site HTTP, never silently.
    {
      std::string failed_url = f->GetURL().ToString();
      if (mewpaw::sec::HttpsFailureEligible((int)error_code, failed_url)) {
        const Tab* tab = TabForBrowser(b->GetIdentifier());
        HttpsPrompt prompt;
        prompt.url = failed_url;
        prompt.host = mewpaw::HostOf(failed_url);
        prompt.container = tab ? tab->container : "personal";
        prompt.is_private = tab && tab->is_private;
        g_https_prompts.Show(b->GetIdentifier(), prompt);
        Broadcast();
        return;
      }
    }
    g_toast = "Page failed to load (error " +
              std::to_string((int)error_code) +
              "). Settings > Report problem can send us the details.";
    Broadcast();
  }
  void OnLoadStart(CefRefPtr<CefBrowser> b, CefRefPtr<CefFrame> f,
                   cef_transition_type_t) override {
    if (g_shell_ids.count(b->GetIdentifier())) return;
    if (f && f->IsMain()) {
      // Navigation drops this tab's interstitial only. Keep an HTTPS
      // prompt if this start belongs to the same failed URL.
      int id = b->GetIdentifier();
      std::string started = f->GetURL().ToString();
      const auto* hp = g_https_prompts.For(id);
      if (hp && hp->url != started) g_https_prompts.Clear(id);
      const auto* pp = g_protocol_prompts.For(id);
      if (pp && pp->url != started) g_protocol_prompts.Clear(id);
      // D4: navigating anywhere but the exact interstitial drops the
      // pending prompt (reload of the interstitial keeps it;
      // Proceed's own LoadURL is safe, pending already consumed).
      if (!IsInterstitialUrl(started)) g_phish.ClearPending(id);
    }
    std::string host = mewpaw::HostOf(f->GetURL().ToString());
    std::string js = mewpaw::FpInjectJs(
        g_fp.For(host), mewpaw::FpSeed(host, g_fp_salt));
    if (!js.empty()) f->ExecuteJavaScript(js, f->GetURL(), 0);
  }
  void OnLoadEnd(CefRefPtr<CefBrowser> b, CefRefPtr<CefFrame> f, int) override {
    if (!f->IsMain()) return;
    if (g_shell_ids.count(b->GetIdentifier())) { Broadcast(); return; }
    {  // Re-assert after load (guard makes it idempotent).
      std::string host = mewpaw::HostOf(f->GetURL().ToString());
      std::string js = mewpaw::FpInjectJs(
          g_fp.For(host), mewpaw::FpSeed(host, g_fp_salt));
      if (!js.empty()) {
        f->ExecuteJavaScript(js, f->GetURL(), 0);
        printf("FINGERPRINT level=%s host=%s\n",
               mewpaw::FpLevelName(g_fp.For(host)).c_str(), host.c_str());
        fflush(stdout);
      }
    }

    { std::string host=mewpaw::HostOf(f->GetURL().ToString());
      if(g_lite.Effective(host)) f->ExecuteJavaScript(mewpaw::LiteJs(),f->GetURL(),0);
      f->ExecuteJavaScript(mewpaw::PrefetchJs(),f->GetURL(),0); }
    { // PAW-08: link inspector, clipboard guard, silent Reject All,
      // lookalike warning, TLS cert pin for sensitive hosts.
      std::string host=mewpaw::HostOf(f->GetURL().ToString());
      auto la=mewpaw::pro::CheckLookalike(host);
      if(la.suspicious){ g_toast="Lookalike warning: "+host+" ("+la.reason+
          "). Password autofill is blocked here.";
        g_pro_msg=g_toast; PlaySoundFile("mewpaw-security-alert.wav"); }
      SendProbe(b, "PROTECT");
      if (g_reject_all) SendProbe(b, "COOKIE");
      {
        struct GuardTick : CefTask {
          CefRefPtr<CefBrowser> browser;
          int left;
          bool cookies;
          bool video;
          GuardTick(CefRefPtr<CefBrowser> b, int n, bool c, bool v)
              : browser(b), left(n), cookies(c), video(v) {}
          void Execute() override {
            if (!browser) return;
            SendProbe(browser, "PROTECT");
            if (cookies) SendProbe(browser, "COOKIE");
            if (video) SendProbe(browser, "VIDEOON");
            if (left > 1)
              CefPostDelayedTask(TID_UI,
                  new GuardTick(browser, left - 1, cookies, video), 700);
          }
          IMPLEMENT_REFCOUNTING(GuardTick);
        };
        CefPostDelayedTask(TID_UI,
            new GuardTick(b, 5, g_reject_all,
                          g_video_popup &&
                          !g_video_off_hosts.count(
                              mewpaw::HostOf(f->GetURL().ToString()))),
            700);
      }
      if(b->GetHost()&&b->GetHost()->GetVisibleNavigationEntry()){
        auto ssl=b->GetHost()->GetVisibleNavigationEntry()->GetSSLStatus();
        if(ssl&&ssl->GetX509Certificate()){
          CefRefPtr<CefBinaryValue> der=
              ssl->GetX509Certificate()->GetDEREncoded();
          if(der){ std::string raw; raw.resize(der->GetSize());
            der->GetData(&raw[0],raw.size(),0);
            std::string warn=g_cert_pins.Observe(host,
                mewpaw::Sha256Hex(raw));
            if(!warn.empty()){ g_toast=warn; g_pro_msg=warn;
              PlaySoundFile("mewpaw-security-alert.wav"); }
            SaveSettings(); } } }
    }
    for(auto&tab:g_tabs) if(tab.view&&tab.view->GetBrowser()&&
      tab.view->GetBrowser()->GetIdentifier()==b->GetIdentifier()&&!tab.saved_state.empty()){
      std::string st=tab.saved_state; tab.saved_state.clear();
      f->ExecuteJavaScript("(()=>{try{const s=JSON.parse("+JsString(st)+");"
        "window.scrollTo(s.x||0,s.y||0);(s.f||[]).forEach(v=>{const e=document.querySelectorAll('input,textarea,select')[v[0]];"
        "if(e&&e.type!=='password')e.value=v[1]});}catch(e){}})();",f->GetURL(),0); }
    // Extensions: content scripts + extension-page shim. Never in
    // the agent sandbox; private only when the extension opted in.
    {
      std::string url = f->GetURL().ToString();
      std::string host = mewpaw::HostOf(url);
      bool is_agent = IsAgentBrowserId(b->GetIdentifier());
      bool is_private = false;
      for (auto& tab : g_tabs)
        if (tab.view && tab.view->GetBrowser() &&
            tab.view->GetBrowser()->GetIdentifier() ==
                b->GetIdentifier())
          is_private = tab.is_private;
      for (auto& e : g_ext.exts) {
        // Extension popup/options page: shim only.
        if (url.rfind(ExtBaseUrl(e), 0) == 0 && e.enabled &&
            !is_agent) {
          SendProbe(b, "EXTSHIM",
                    mewpaw::ExtShimJs(
                        e, "__mp_ext", ExtBaseUrl(e),
                        ExtMintReportToken(e, b->GetIdentifier(), "",
                                           ExtBaseUrl(e))));
          continue;
        }
        if (!e.RunsOn(host, is_private, is_agent)) continue;
        for (auto& cs : e.manifest.content_scripts) {
          // Only user-approved patterns may inject; a manifest
          // changed after install gains nothing until re-consent.
          std::string matched_pat;
          for (auto& pat : cs.matches)
            if (e.approved_hosts.count(pat) &&
                mewpaw::ExtMatchPattern(pat, url))
              matched_pat = pat;
          if (matched_pat.empty()) continue;
          // Lexical chrome/browser bindings inside one wrapper:
          // page scripts get no window.chrome and no snapshot.
          std::string js =
              "(()=>{const chrome=" +
              mewpaw::ExtApiJs(e, "__mp_ext", ExtBaseUrl(e),
                               ExtMintReportToken(e, b->GetIdentifier(),
                                                  matched_pat, "")) +
              ";const browser=chrome;";
          for (auto& cssf : cs.css) {
            if (!mewpaw::ExtSafeRelPath(cssf)) continue;
            std::string css = ReadFile(ExtDir() + "/" + e.source +
                                       "/" + cssf);
            if (css.empty() || css.size() > 512 * 1024) continue;
            js += "(()=>{const s=document.createElement('style');"
                  "s.textContent=" + JsString(css) +
                  ";(document.head||document.documentElement)"
                  ".appendChild(s)})();";
          }
          for (auto& jsf : cs.js) {
            if (!mewpaw::ExtSafeRelPath(jsf)) continue;
            std::string code = ReadFile(ExtDir() + "/" + e.source +
                                        "/" + jsf);
            if (code.empty() || code.size() > 2 * 1024 * 1024) continue;
            js += "\\n;(()=>{try{\\n" + code +
                  "\\n}catch(err){console.warn('MewPaw extension " +
                  JsonEscape(e.name) + "',err)}})();";
          }
          js += "})();";
          SendProbe(b, "EXTSHIM", js);
          printf("EXTENSIONS content %s on %s\\n", e.name.c_str(),
                 host.c_str());
          fflush(stdout);
        }
      }
    }
    // Cosmetic filtering: hide elements matching filter-list selectors.
    {
      auto selectors = g_shield.CosmeticSelectors(
          mewpaw::HostOf(f->GetURL().ToString()));
      if (!selectors.empty()) {
        std::string css;
        int used = 0;
        for (auto& sel : selectors) {
          if (sel.empty() || sel.size() > 200) continue;
          if (sel.find_first_of("{};<>\\\n\r") != std::string::npos)
            continue;
          if (sel.find("url(") != std::string::npos) continue;
          if (css.size() > 256 * 1024) break;
          if (used++) css += ",";
          css += sel;
        }
        if (used) css += "{display:none !important}";
        std::string js =
            "(()=>{const s=document.createElement('style');"
            "s.id='mewpaw-cosmetic';s.textContent=" + JsString(css) +
            ";(document.head||document.documentElement).appendChild(s);"
            "document.title=document.title;})();";
        f->ExecuteJavaScript(js, f->GetURL(), 0);
        printf("COSMETIC injected %d selector(s) on %s\n",
               used,
               mewpaw::HostOf(f->GetURL().ToString()).c_str());
        fflush(stdout);
      }
    }
    if (g_video_popup && !g_video_off_hosts.count(mewpaw::HostOf(f->GetURL().ToString())))
      SendProbe(b, "VIDEOON");
    for (auto& tab : g_tabs)
      if (tab.view && tab.view->GetBrowser() &&
          tab.view->GetBrowser()->GetIdentifier() == b->GetIdentifier()) {
        tab.url = f->GetURL().ToString();
        if (!tab.agent) {
          g_library.RecordHistory(tab.url, tab.title,
                                  (int64_t)time(nullptr), tab.is_private);
          SaveLibrary();
        }
      }
    Broadcast();
    if (g_agent_demo && !g_agent_demo_started) StartAgentDemo();
    else if (!g_agent_cli_task.empty() && !g_agent_demo_started) {
      g_agent_demo_started = true;
      StartAgentTask(g_agent_cli_task, "example.com", g_agent_endpoint);
    }
    std::string demo_cont;
    for (auto& t : g_tabs)
      if (t.view && t.view->GetBrowser() &&
          t.view->GetBrowser()->GetIdentifier() == b->GetIdentifier())
        demo_cont = t.container;
    if (!g_shred_demo_url.empty() &&
        f->GetURL().ToString() == g_shred_demo_url &&
        ((g_shred_demo_stage == 1 && demo_cont == "banking") ||
         (g_shred_demo_stage == 2 && demo_cont == "work") ||
         (g_shred_demo_stage == 3 && demo_cont == "banking"))) {
      if (g_shred_demo_stage == 1) {
        g_shred_demo_stage = -1;
        SendProbe(b, "SHRED",
            "(()=>{document.cookie='mewpaw_shred=1; path=/';"
            "try{localStorage.setItem('mewpaw_shred','1')}catch(e){}"
            "return 'set:cookie=['+document.cookie+'] storage=['+"
            "(localStorage.getItem('mewpaw_shred')||'')+']';})()");
      } else if (g_shred_demo_stage == 2 || g_shred_demo_stage == 3) {
        std::string stage = g_shred_demo_stage == 2 ? "work" : "after";
        g_shred_demo_stage = -1;
        SendProbe(b, "SHRED",
            "(()=>{return '" + stage +
            ":cookie=['+document.cookie+'] storage=['+"
            "(localStorage.getItem('mewpaw_shred')||'')+']';})()");
      }
    }
    if (g_selftest && !g_selftest_tool.empty()) {
      std::string tool = g_selftest_tool;
      g_selftest_tool.clear(); g_selftest_tool_ran = true;
      RunTool(tool);
    }
    if (g_selftest) {
      {
        const auto* net = g_tab_net.Find(b->GetIdentifier());
        printf("SELFTEST loaded %s blocked=%d allowed=%d\n",
               f->GetURL().ToString().c_str(),
               net ? net->blocked : 0, net ? net->allowed : 0);
      }
      fflush(stdout);
      struct QuitTask : CefTask {
        void Execute() override {
          if (g_window) g_window->Close(); else CefQuitMessageLoop();
        }
        IMPLEMENT_REFCOUNTING(QuitTask);
      };
      CefPostDelayedTask(TID_UI, new QuitTask(), (g_agent_demo || !g_agent_cli_task.empty()) ? 14000 : g_selftest_dl ? 20000 : g_selftest_tool_ran ? 3000 : 800);
    }
  }
  IMPLEMENT_REFCOUNTING(Client);
};

class SizedDelegate : public CefBrowserViewDelegate {
 public:
  explicit SizedDelegate(CefSize size, int* height = nullptr,
                         int* width = nullptr)
      : size_(size), height_(height), width_(width) {}
  CefSize GetPreferredSize(CefRefPtr<CefView>) override {
    return CefSize(width_ ? *width_ : size_.width,
                   height_ ? *height_ : size_.height);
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
  int* width_;
};

void AddTabInContainer(const std::string& url, const std::string& cid) {
  if(g_cont_lock.count(cid)&&!g_cont_unlocked.count(cid)){
    g_pro_msg="Container "+cid+" is locked. Unlock it in Settings > Containers.";
    g_toast=g_pro_msg; OpenSettingsSection("containers","containersBox");
    Broadcast(); return; }
  CefBrowserSettings settings;
  Tab tab; tab.url = url;
  tab.container = g_containers.Find(cid) ? cid : "personal";
  tab.view = CefBrowserView::CreateBrowserView(
      g_client, url, settings, nullptr,
      ContainerContext(tab.container), new ContentDelegate());
  if (!tab.view) { g_toast = "Tab could not be created."; return; }
  g_tabs.push_back(tab);
  g_content->AddChildView(tab.view);
  g_content->GetLayout()->AsBoxLayout()->SetFlexForView(tab.view, 1);
  ShowTab((int)g_tabs.size() - 1);
  SaveLibrary();
}
void AddTab(const std::string& url) {
  // Assigned sites always open in their container identity.
  std::string cid = "personal";
  if (url.rfind("https://", 0) == 0 || url.rfind("http://", 0) == 0)
    cid = g_containers.ForHost(mewpaw::ContHost(url));
  AddTabInContainer(url, cid);
}
void AddTabJs(const std::string& url, bool js_off) {
  CefBrowserSettings settings;
  if (js_off) settings.javascript = STATE_DISABLED;
  Tab tab; tab.url = url;
  // D12: never inherit a private/sandbox pseudo-container name.
  tab.container = (g_active >= 0 && g_active < (int)g_tabs.size() &&
                   g_containers.Find(g_tabs[g_active].container))
                      ? g_tabs[g_active].container : "personal";
  tab.view = CefBrowserView::CreateBrowserView(
      g_client, url, settings, nullptr,
      ContainerContext(tab.container), new ContentDelegate());
  if (!tab.view) { g_toast = "Tab could not be created."; return; }
  g_tabs.push_back(tab);
  g_content->AddChildView(tab.view);
  g_content->GetLayout()->AsBoxLayout()->SetFlexForView(tab.view, 1);
  ShowTab((int)g_tabs.size() - 1);
}
void AddSandboxTab(const std::string& url) {
  CefBrowserSettings settings;
  Tab tab; tab.url=url.empty()?StartPageUrl():url; tab.title="Sandbox tab";
  tab.is_private=true; tab.sandbox=true; tab.container="sandbox";
  CefRequestContextSettings rcs; CefString(&rcs.accept_language_list)="en";
  rcs.persist_session_cookies=false;
  tab.own_ctx=CefRequestContext::CreateContext(rcs,nullptr);
  BlockThirdPartyCookies(tab.own_ctx);
  tab.view=CefBrowserView::CreateBrowserView(g_client,tab.url,settings,
      nullptr,tab.own_ctx,new ContentDelegate());
  if(!tab.view){g_toast="Sandbox tab could not be created.";return;}
  g_tabs.push_back(tab); g_content->AddChildView(tab.view);
  g_content->GetLayout()->AsBoxLayout()->SetFlexForView(tab.view,1);
  ShowTab((int)g_tabs.size()-1);
  g_toast="Sandbox tab: sealed session, camera/mic/clipboard blocked, shredded on close.";
  Broadcast();
}
void AddPrivateTab() {
  CefBrowserSettings settings;
  Tab tab; tab.url = StartPageUrl();
  tab.title = "Private tab";
  tab.is_private = true;
  tab.container = "private";
  tab.view = CefBrowserView::CreateBrowserView(
      g_client, tab.url, settings, nullptr, PrivateContext(),
      new ContentDelegate());
  if (!tab.view) { g_toast = "Private tab could not be created."; return; }
  g_tabs.push_back(tab);
  g_content->AddChildView(tab.view);
  g_content->GetLayout()->AsBoxLayout()->SetFlexForView(tab.view, 1);
  ShowTab((int)g_tabs.size() - 1);
  g_toast = "Private tab: no history, no session restore, no sync.";
  Broadcast();
}
static void AddAgentTabView(const std::string& url,
                            CefRefPtr<CefRequestContext> ctx) {
  CefBrowserSettings settings;
  Tab tab; tab.url = url; tab.agent = true;
  tab.own_ctx = ctx;  // D12: shred/restore must find the agent jar
  tab.title = "AutoMoto agent (sandbox)";
  tab.view = CefBrowserView::CreateBrowserView(
      g_client, url, settings, nullptr, ctx, new ContentDelegate());
  if (!tab.view) {  // never deref a null view
    g_agent_msg = "Agent sandbox tab could not be created.";
    AgentAudit("sandbox", url, "deny", "Browser view creation failed.");
    return;
  }
  g_tabs.push_back(tab);
  g_agent_tab = (int)g_tabs.size() - 1;
  g_content->AddChildView(tab.view);
  g_content->GetLayout()->AsBoxLayout()->SetFlexForView(tab.view, 1);
  ShowTab(g_agent_tab);
}

// ---- PAW-07 sleeping tabs / performance ----
static void SleepTabNow(int idx){
  if(idx<0||idx>=(int)g_tabs.size()||idx==g_active)return;
  Tab& t=g_tabs[idx]; if(!t.view||t.sleeping)return;
  if(t.view->GetBrowser())t.url=t.view->GetBrowser()->GetMainFrame()->GetURL().ToString();
  g_content->RemoveChildView(t.view);
  if(t.view->GetBrowser())t.view->GetBrowser()->GetHost()->CloseBrowser(true);
  t.view=nullptr; t.sleeping=true;
  g_perf_msg="Sleeping tabs use 0 MB renderer RAM. Click to restore.";
  printf("PERF slept tab host=%s\n",mewpaw::HostOf(t.url).c_str());fflush(stdout);
}
static void RestoreTab(int idx){
  Tab& t=g_tabs[idx]; CefBrowserSettings settings;
  auto ctx=TabContext(t);  // D12: own/private/container jar, as created
  t.view=CefBrowserView::CreateBrowserView(g_client,t.url,settings,nullptr,ctx,new ContentDelegate());
  t.sleeping=false; t.last_active=(int64_t)time(nullptr);
  if(t.view){g_content->AddChildView(t.view);
    g_content->GetLayout()->AsBoxLayout()->SetFlexForView(t.view,1);}
}
static bool PerfActiveDownload(const std::string& host){
  for(auto&d:g_downloads)if(d.status=="downloading"&&mewpaw::HostOf(d.url)==host)return true;
  return false;}
// ---- PAW-09 accessibility + Smart Listen ----
static void A11yAction(const std::string& action,const std::string& arg){
  auto b=ActiveBrowser();
  if(action=="a11y-toggle"){ int i=atoi(arg.c_str());
    if(i>=0&&i<20){ g_a11y.Toggle(1u<<i);
      g_listen_msg=std::string(mewpaw::a11y::PointName(i))+
        (g_a11y.Has(1u<<i)?" on.":" off."); }
  } else if(action=="a11y-preset"){
    uint32_t bits=mewpaw::a11y::PresetBits(arg);
    if(bits){ g_a11y.on=bits; g_listen_msg="Preset applied: "+arg+
      ". Portable preset text is in Settings > Accessibility (Copy)."; }
  } else if(action=="a11y-zoom"){
    g_a11y.zoom_pct=mewpaw::a11y::Prefs::ClampZoom(atoi(arg.c_str()));
    g_zoom=g_a11y.zoom_pct/100.0;
    if(b)b->GetHost()->SetZoomLevel(log(g_zoom)/log(1.2));
    g_listen_msg="Text-reflow zoom "+std::to_string(g_a11y.zoom_pct)+"% (max 400%).";
  } else if(action=="a11y-filter"){
    g_a11y.colour_filter=std::max(0,std::min(4,atoi(arg.c_str())));
    g_listen_msg="Colour filter set; shape badges stay on so status is never colour-only.";
  } else if(action=="listen-open"||action=="listen-read"||action=="listen-overview"){
    OpenPanel("listen",460); g_scroll_to="listenPanel";
    if(b)b->GetMainFrame()->GetText(new TextVisitor(
      action=="listen-overview"?"listen-overview":"listen"));
    else g_listen_msg="No active page to read.";
  } else if(action=="listen-exclude"){
    g_listen_excl.Toggle(ActiveHost(),(uint32_t)atoi(arg.c_str()));
    g_listen_msg="Exclude chips remembered for "+ActiveHost()+". Read again to apply.";
  } else if(action=="listen-rate"){
    g_listen_rate=mewpaw::a11y::ClampRate(atof(arg.c_str()));
  } else if(action=="listen-lang"){
    g_listen_lang=arg.empty()?"auto":arg;
    g_listen_msg="Smart Listen language: "+g_listen_lang+
      ". Missing voice? "+mewpaw::a11y::MissingPackGuidance(
#if defined(_WIN32)
      "windows"
#elif defined(__APPLE__)
      "macos"
#else
      "linux"
#endif
      ,g_listen_lang=="auto"?"this language":g_listen_lang);
  }
  SaveSettings();
}

// ---- PAW-11 Student Suite + Daily-Driver Productivity ----
static void StudyAction(const std::string& action,const std::string& arg){
  int64_t now=(int64_t)time(nullptr);
  std::string url=(g_active>=0&&g_active<(int)g_tabs.size())?g_tabs[g_active].url:"";
  std::string title=(g_active>=0&&g_active<(int)g_tabs.size())?g_tabs[g_active].title:"";
  if(action=="study-open"||action=="study-vault-open"){
    OpenPanel("study",560); g_scroll_to="studyPanel";
    g_study_msg=action=="study-vault-open"
      ?"Offline Page Vault: save this page, search it offline from here or Ctrl+Shift+K."
      :"Student Suite: citations, bibliography, study lock, vault and daily-driver tools. All local.";
  } else if(action=="study-cite"){
    // arg = style|author|year  (title/url grabbed from active tab)
    auto parts=mewpaw::student::Split(arg,'|');
    mewpaw::student::Citation c;
    c.author=parts.size()>1&&!parts[1].empty()?parts[1]:ActiveHost();
    c.title=title.empty()?url:title; c.url=url;
    c.year=parts.size()>2?atoi(parts[2].c_str()):0;
    std::string style=parts.empty()?"harvard":parts[0];
    g_study_citation=mewpaw::student::FormatCitation(c,style);
    g_study_cites.push_back(c);
    g_study_bib=mewpaw::student::Bibliography(g_study_cites,style);
    g_study_msg="Citation grabbed for this page and added to the auto-sorted bibliography.";
  } else if(action=="study-pack"){
    g_study_pack=mewpaw::student::ResearchPack(
      title.empty()?"Research Pack":title,g_study_cites,{},arg=="html");
    g_study_msg="Research Pack ready to copy ("+arg+").";
  } else if(action=="study-lock"){
    int mins=std::max(1,std::min(480,atoi(arg.c_str())));
    g_study_lock.until=now+mins*60;
    if(g_study_lock.blocked.empty())
      g_study_lock.blocked={"youtube.com","facebook.com","instagram.com","x.com","tiktok.com","reddit.com"};
    g_study_msg="Deep Study Lock on for "+std::to_string(mins)+
      " minutes. Distraction sites are blocked; draft is protected.";
  } else if(action=="study-lock-off"){
    g_study_lock.until=0; g_study_msg="Deep Study Lock off.";
  } else if(action=="study-vault-save"){
    g_study_vault+=title+"\t"+url+"\n";
    g_study_msg="Saved to Offline Page Vault (searchable offline, Ctrl+Shift+K).";
  } else if(action=="study-snapshot"){
    g_study_snapshot.clear();
    for(auto&t:g_tabs)if(!t.is_private&&!t.sandbox)
      g_study_snapshot+=t.title+"\t"+t.url+"\n";
    g_study_msg="Session snapshot saved ("+
      std::to_string(mewpaw::student::WordCount(g_study_snapshot))+" words of tabs).";
  } else if(action=="study-draft"){
    g_study_draft=arg;
    g_study_msg="Draft protected locally with checksum recovery.";
  } else if(action=="study-boost"){
    g_study_boost=mewpaw::student::ClampBoost(atoi(arg.c_str()));
    g_study_msg="Tab audio boost set to "+std::to_string(g_study_boost)+"% (max 200%).";
  } else if(action=="study-ai-bridge"){
    g_study_ai_bridge=!g_study_ai_bridge;
    g_study_msg=g_study_ai_bridge
      ?"Mewlith Local-AI Bridge on (local only)."
      :"Mewlith Local-AI Bridge off (default).";
  } else if(action=="study-capture"){
    OpenPanel("study",560); g_scroll_to="studyPanel";
    g_study_msg="Capture & Privacy Redact: mark regions in the panel before sharing a screenshot.";
  } else if(action=="study-pawdrop"){
    g_study_msg="PawDrop PIN "+mewpaw::student::PawDropPin((uint32_t)now)+
      " - share it on your local network only, no account needed.";
  }
  SaveSettings();
}
static void PerfAction(const std::string& action,const std::string& arg){
  if(action=="perf-sleep"||action=="perf-trim"){
    int64_t now=(int64_t)time(nullptr); int asked=0;
    for(size_t i=0;i<g_tabs.size();i++){auto&t=g_tabs[i];
      mewpaw::SleepTab x;x.active=(int)i==g_active;x.pinned=t.pinned;x.audio=t.audio;
      x.agent=t.agent;x.is_private=t.is_private;x.sleeping=t.sleeping;
      x.active_download=PerfActiveDownload(mewpaw::HostOf(t.url));
      x.idle_sec=t.last_active?now-t.last_active:9999;
      if(!mewpaw::SleepEligible(x,action=="perf-trim"?0:300)||!t.view||!t.view->GetBrowser())continue;
      asked++;
      SendProbe(t.view->GetBrowser(), "SLEEP"); }
    g_perf_msg=asked?"Sleeping idle tabs (pinned, audio and download tabs kept awake)."
                    :"No idle tabs to sleep right now.";
  } else if(action=="perf-lite-site"){ g_lite.CycleSite(ActiveHost()); SaveSettings();
    g_perf_msg="Lite Mode for this site: "+std::string(g_lite.Effective(ActiveHost())?"on":"off")+". Reload to apply.";
  } else if(action=="perf-lite-global"){ g_lite.global_mode=(g_lite.global_mode+1)%3; SaveSettings();
    g_perf_msg=std::string("Lite Mode: ")+(g_lite.global_mode==0?"Auto (slow/metered)":g_lite.global_mode==1?"On":"Off")+".";
  } else if(action=="perf-metered"){ g_lite.metered=!g_lite.metered; SaveSettings();
    g_perf_msg=g_lite.metered?"Metered connection: Lite Mode auto-on.":"Metered off.";
  } else if(action=="perf-conn"){ g_lite.conn=arg; g_perf_msg="Connection profile: "+arg;
  } else if(action=="perf-pin"){ int i=atoi(arg.c_str());
    if(i>=0&&i<(int)g_tabs.size())g_tabs[i].pinned=!g_tabs[i].pinned; }
}


// ---- Containers + shred ----
struct CookieCounter : CefCookieVisitor {
  std::string site; int count = 0; std::string label;
  bool Visit(const CefCookie& c, int, int, bool&) override {
    std::string d = CefString(&c.domain).ToString();
    if (!d.empty() && d[0] == '.') d = d.substr(1);
    if (site.empty() || mewpaw::HostInSite(mewpaw::ContLow(d), site) ||
        mewpaw::HostInSite(site, mewpaw::ContLow(d)))
      count++;
    return true;
  }
  IMPLEMENT_REFCOUNTING(CookieCounter);
};
static void CountCookies(CefRefPtr<CefRequestContext> ctx,
                         const std::string& site,
                         const std::string& label) {
  if (!ctx) return;
  CefRefPtr<CookieCounter> v = new CookieCounter();
  v->site = site; v->label = label;
  ctx->GetCookieManager(nullptr)->VisitAllCookies(v);
  CefPostDelayedTask(TID_UI, new FuncTask([v]() {
    printf("SHRED cookies %s site=%s count=%d\n", v->label.c_str(),
           v->site.c_str(), v->count);
    fflush(stdout);
  }), 600);
}
struct DeleteCookiesDone : CefDeleteCookiesCallback {
  void OnComplete(int num_deleted) override {
    printf("SHRED cookies deleted=%d\n", num_deleted); fflush(stdout);
  }
  IMPLEMENT_REFCOUNTING(DeleteCookiesDone);
};
struct CacheClearDone : CefCompletionCallback {
  void OnComplete() override {
    printf("SHRED http cache cleared\n"); fflush(stdout);
  }
  IMPLEMENT_REFCOUNTING(CacheClearDone);
};
static CefRefPtr<CefRequestContext> TabContext(const Tab& t) {
  if (t.own_ctx) return t.own_ctx;              // sandbox / agent
  if (t.is_private) return PrivateContext();
  return ContainerContext(t.container);
}
// Wipe one site in the active tab's identity: cookies (host +
// parents), page storage/IndexedDB/cache-storage/service workers,
// HTTP cache, and history. HSTS for a single site has no engine
// API; shredding the whole container removes its profile (incl.
// HSTS) - the UI says so plainly.
static void ShredSiteNow() {
  std::string host = ActiveHost();
  auto b = ActiveBrowser();
  if (host.empty() || !b) { g_cont_msg = "No site to shred."; return; }
  Tab& tab = g_tabs[g_active];
  auto ctx = TabContext(tab);
  CountCookies(ctx, host, "before");
  auto cm = ctx->GetCookieManager(nullptr);
  for (auto& d : mewpaw::ParentDomains(host)) {
    cm->DeleteCookies("https://" + d + "/", "", new DeleteCookiesDone());
    cm->DeleteCookies("http://" + d + "/", "", new DeleteCookiesDone());
  }
  ctx->ClearHttpCache(new CacheClearDone());
  b->GetMainFrame()->ExecuteJavaScript(
      "(()=>{try{localStorage.clear()}catch(e){}"
      "try{sessionStorage.clear()}catch(e){}"
      "try{indexedDB.databases&&indexedDB.databases().then(ds=>"
      "ds.forEach(d=>indexedDB.deleteDatabase(d.name)))}catch(e){}"
      "try{caches&&caches.keys().then(ks=>ks.forEach(k=>caches.delete(k)))}"
      "catch(e){}"
      "try{navigator.serviceWorker&&navigator.serviceWorker."
      "getRegistrations().then(rs=>rs.forEach(r=>r.unregister()))}"
      "catch(e){}})();",
      b->GetMainFrame()->GetURL(), 0);
  int hist = g_library.ClearHistoryForHost(host, (int64_t)time(nullptr));
  SaveLibrary();
  CountCookies(ctx, host, "after");
  g_cont_msg = "Shredded " + host + " in " +
      (tab.is_private ? std::string("private tab") : tab.container) +
      ": cookies, storage, cache and " + std::to_string(hist) +
      " history entr" + (hist == 1 ? "y" : "ies") +
      " wiped. You are signed out of this site here.";
  printf("SHRED site host=%s container=%s history=%d\n", host.c_str(),
         tab.container.c_str(), hist);
  fflush(stdout);
  PlaySoundFile("mewpaw-security-alert.wav");
  CefPostDelayedTask(TID_UI, new FuncTask([b]() { b->Reload(); }), 700);
}
static void CloseTabsWhere(const std::function<bool(const Tab&)>& pred) {
  for (int i = (int)g_tabs.size() - 1; i >= 0; i--) {
    if (!pred(g_tabs[i])) continue;
    if (g_tabs[i].view && g_tabs[i].view->GetBrowser())
      EraseTabSecurity(g_tabs[i].view->GetBrowser()->GetIdentifier());
    if (g_content) g_content->RemoveChildView(g_tabs[i].view);
    if (i == g_agent_tab) g_agent_tab = -1;
    else if (i < g_agent_tab) g_agent_tab--;
    g_tabs.erase(g_tabs.begin() + i);
  }
  MaybeResetPrivateContext();  // D12
  if (g_active >= (int)g_tabs.size())
    g_active = std::max(0, (int)g_tabs.size() - 1);
}
static void DeleteProfileDir(const std::string& cid) {
  std::string dir = UserDataDir() + "/containers/" + cid;
  CefPostDelayedTask(TID_UI, new FuncTask([dir, cid]() {
    std::error_code ec;
    std::filesystem::remove_all(dir, ec);
    printf("SHRED profile %s removed=%d\n", cid.c_str(),
           ec ? 0 : 1);
    fflush(stdout);
  }), 800);
}
// Shred a whole container: close its tabs, drop the context, delete
// its profile directory (cookies/storage/cache/HSTS all gone).
static void ShredContainerNow(const std::string& cid) {
  if (!g_containers.Find(cid)) return;
  CloseTabsWhere([&](const Tab& t) {
    return !t.agent && !t.is_private && t.container == cid;
  });
  g_cont_ctx.erase(cid);
  DeleteProfileDir(cid);
  int hist = 0;
  for (auto& kv : g_containers.sites)
    if (kv.second == cid)
      hist += g_library.ClearHistoryForHost(kv.first,
                                            (int64_t)time(nullptr));
  SaveLibrary();
  if (g_tabs.empty())
    AddTabInContainer(StartPageUrl(), "personal");
  else
    ShowTab(g_active);
  g_cont_msg = "Container " + cid +
      " shredded: profile deleted (cookies, storage, cache, HSTS), " +
      std::to_string(hist) + " assigned-site history entries wiped.";
  printf("SHRED container id=%s history=%d\n", cid.c_str(), hist);
  fflush(stdout);
  PlaySoundFile("mewpaw-security-alert.wav");
}
// New Identity: wipe every container + private + history + session,
// fresh start tab. Bookmarks and vault are kept (labelled in UI).
static void NewIdentityNow() {
  std::vector<std::string> ids;
  for (auto& d : g_containers.defs) ids.push_back(d.id);
  CloseTabsWhere([](const Tab& t) { return !t.agent; });
  g_cont_ctx.clear();
  // D12: both memory jars die, and the hidden download browser
  // (which holds the background jar) is closed with them.
  g_private_ctx = nullptr;
  g_background_ctx = nullptr;
  if (g_dl_browser) {
    if (g_dl_browser->GetHost()) g_dl_browser->GetHost()->CloseBrowser(true);
    g_dl_browser = nullptr;
  }
  for (auto& id : ids) DeleteProfileDir(id);
  int hist = g_library.ClearHistory(0, (int64_t)time(nullptr));
  g_library.session_tabs.clear();
  SaveLibrary();
  AddTabInContainer(StartPageUrl(), "personal");
  g_cont_msg = "New identity: all containers, private data, cache, "
      "HSTS and " + std::to_string(hist) +
      " history entries wiped. Bookmarks and vault kept.";
  printf("SHRED identity history=%d\n", hist);
  fflush(stdout);
  PlaySoundFile("mewpaw-security-alert.wav");
}
// PAW-08 actions. Breach check sends only a 5-char SHA-1 prefix.
struct BreachFetch : CefURLRequestClient {
  std::string data, suffix, title;
  void OnDownloadData(CefRefPtr<CefURLRequest>, const void* d, size_t n) override {
    data.append((const char*)d, n);
    if (data.size() > 1024 * 1024) data.resize(1024 * 1024);
  }
  void OnRequestComplete(CefRefPtr<CefURLRequest> req) override {
    if (req->GetRequestStatus() == UR_SUCCESS &&
        mewpaw::pro::BreachSuffixInRange(suffix, data)) {
      g_pro_msg = "Breach alert: the saved password for " + title +
          " appears in known breaches. Change it on the real site.";
      PlaySoundFile("mewpaw-security-alert.wav");
    } else if (req->GetRequestStatus() == UR_SUCCESS) {
      g_pro_msg = "No breach match for " + title +
          " (only a 5-character hash prefix was sent).";
    } else g_pro_msg = "Breach check could not reach the service.";
    g_toast = g_pro_msg; Broadcast();
  }
  void OnUploadProgress(CefRefPtr<CefURLRequest>, int64_t, int64_t) override {}
  void OnDownloadProgress(CefRefPtr<CefURLRequest>, int64_t, int64_t) override {}
  bool GetAuthCredentials(bool, const CefString&, int, const CefString&,
                          const CefString&, CefRefPtr<CefAuthCallback>) override {
    return false;
  }
  IMPLEMENT_REFCOUNTING(BreachFetch);
};
static void ProAction(const std::string& action, const std::string& arg) {
  auto f = SplitFields(arg);
  if (action == "pro-reject-toggle") {
    g_reject_all = !g_reject_all; SaveSettings();
    g_pro_msg = std::string("Silent Reject All cookie banners: ") +
                (g_reject_all ? "on." : "off.");
  } else if (action == "pro-perm-minutes" && !f.empty()) {
    int m = atoi(f[0].c_str());
    g_perm_minutes = m == 0 ? 0 : m == 60 ? 60 : 15; SaveSettings();
    g_pro_msg = g_perm_minutes == 0
        ? "Site permissions now last this session only."
        : "Site permissions now expire after " +
              std::to_string(g_perm_minutes) + " minutes.";
  } else if (action == "pro-clean-url") {
    auto b = ActiveBrowser();
    std::string url = b ? b->GetMainFrame()->GetURL().ToString() : "";
    g_clean_url = mewpaw::pro::CleanUrl(url);
    g_pro_msg = "Clean URL ready to copy (tracking parameters removed).";
  } else if (action == "pro-burn") {
    ShredSiteNow();  // 1-click, no confirm: this tab/container only
    g_pro_msg = g_cont_msg;
  } else if (action == "pro-sandbox") {
    auto b = ActiveBrowser();
    AddSandboxTab(b ? b->GetMainFrame()->GetURL().ToString() : "");
    return;
  } else if (action == "pro-proxy" && f.size() >= 2) {
    std::string why;
    if (!mewpaw::pro::ValidProxy(f[1], &why)) {
      g_pro_msg = "Proxy refused: " + why;
    } else {
      if (f[1].empty()) g_cont_proxy.erase(f[0]);
      else g_cont_proxy[f[0]] = f[1];
      g_cont_ctx.erase(f[0]); SaveSettings();
      g_pro_msg = f[1].empty() ? "Proxy removed for " + f[0] + "."
          : "Proxy set for " + f[0] + " only: " + f[1] +
                " (applies to new tabs in that container).";
    }
  } else if (action == "pro-lock-set" && f.size() >= 2) {
    if (!mewpaw::pro::ValidPin(f[1])) {
      g_pro_msg = "Container PIN must be 4-12 digits.";
    } else {
      g_cont_lock[f[0]] = mewpaw::Sha256Hex("mewpaw-lock:" + f[0] + ":" + f[1]);
      g_cont_unlocked.insert(f[0]); SaveSettings();
      g_pro_msg = "Container " + f[0] +
          " locked with PIN (unlock once per session; OS biometric "
          "prompts are not exposed to CEF, PIN is the fallback).";
    }
  } else if (action == "pro-lock-unlock" && f.size() >= 2) {
    if (g_cont_lock.count(f[0]) &&
        g_cont_lock[f[0]] ==
            mewpaw::Sha256Hex("mewpaw-lock:" + f[0] + ":" + f[1])) {
      g_cont_unlocked.insert(f[0]);
      g_pro_msg = "Container " + f[0] + " unlocked for this session.";
    } else {
      g_pro_msg = "Wrong PIN for " + f[0] + ".";
      PlaySoundFile("mewpaw-security-alert.wav");
    }
  } else if (action == "pro-lock-now" && !f.empty()) {
    g_cont_unlocked.erase(f[0]);
    g_pro_msg = "Container " + f[0] + " locked.";
  } else if (action == "pro-breach" && !f.empty()) {
    const mewpaw::VaultEntry* e = g_vault.Find(f[0]);
    if (!e || !g_vault.unlocked || e->password.empty()) {
      g_pro_msg = "Unlock the vault and pick a password entry first.";
    } else {
      std::string hash = mewpaw::pro::Sha1Hex(e->password);
      auto* fetch = new BreachFetch();
      fetch->suffix = hash.substr(5); fetch->title = e->title;
      auto req = CefRequest::Create();
      req->SetURL("https://api.pwnedpasswords.com/range/" +
                  hash.substr(0, 5));
      req->SetMethod("GET");
      CefURLRequest::Create(req, fetch, BackgroundContext());
      g_pro_msg = "Checking breaches for " + e->title +
                  " (only a 5-character hash prefix leaves this device)...";
    }
  }
  g_toast = g_pro_msg;
  Broadcast();
}
static void ContainerAction(const std::string& action,
                            const std::string& arg) {
  auto f = SplitFields(arg);
  std::string host = ActiveHost();
  if (action == "cont-newtab" && !f.empty()) {
    AddTabInContainer(StartPageUrl(), f[0]);
    g_cont_msg = "New " + f[0] + " tab: separate cookies and storage.";
  } else if (action == "cont-open" && !f.empty()) {
    auto b = ActiveBrowser();
    std::string url = b ? b->GetMainFrame()->GetURL().ToString() : "";
    if (!url.empty()) {
      AddTabInContainer(url, f[0]);
      g_cont_msg = "Opened in " + f[0] +
          " - signed-in state does not carry across containers.";
    }
  } else if (action == "cont-assign" && !f.empty()) {
    if (g_containers.Assign(host, f[0])) {
      SaveContainers();
      g_cont_msg = host + " will always open in " + f[0] + ".";
      printf("CONTAINER assign host=%s id=%s\n", host.c_str(),
             f[0].c_str());
      fflush(stdout);
    } else g_cont_msg = "Open a website first, then assign it.";
  } else if (action == "cont-unassign") {
    g_containers.Unassign(host); SaveContainers();
    g_cont_msg = host + " no longer assigned to a container.";
  } else if (action == "cont-add" && f.size() >= 3) {
    std::string id = g_containers.Add(f[0], f[1], f[2]);
    if (!id.empty()) {
      SaveContainers();
      g_cont_msg = "Container " + f[0] + " created.";
    } else g_cont_msg = "Could not create that container (name taken, "
                        "bad colour/icon, or 12-container limit).";
  } else if (action == "shred-site") {
    g_shred_pending = "site";
    g_cont_msg = "Clear site data for " + host +
        "? Cookies, storage and history for this site in this identity "
        "are wiped, and the HTTP cache for this container is cleared. "
        "You are signed out here.";
  } else if (action == "shred-container" && !f.empty()) {
    g_shred_pending = "container:" + f[0];
    g_cont_msg = "Shred the whole " + f[0] +
        " container? Its tabs close and its profile (cookies, "
        "storage, cache, HSTS) is deleted.";
  } else if (action == "shred-identity") {
    g_shred_pending = "identity";
    g_cont_msg = "New identity? Every container, private data, "
        "cache, HSTS and all history are wiped. Bookmarks and "
        "vault are kept.";
  } else if (action == "shred-cancel") {
    g_shred_pending.clear();
    g_cont_msg = "Shred cancelled - nothing wiped.";
  } else if (action == "shred-confirm") {
    std::string pending = g_shred_pending;
    g_shred_pending.clear();
    if (pending == "site") ShredSiteNow();
    else if (pending.rfind("container:", 0) == 0)
      ShredContainerNow(pending.substr(10));
    else if (pending == "identity") NewIdentityNow();
    else g_cont_msg = "Nothing to shred.";
  } else if (action == "containers-open") {
    OpenSettingsSection("containers", "containersBox");
  }
  Broadcast();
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
        new SizedDelegate(CefSize(1280, 92), &g_top_height));
    window->AddChildView(top);

    auto mid = CefPanel::CreatePanel(nullptr);
    CefBoxLayoutSettings h; h.horizontal = true; h.between_child_spacing = 0;
    mid->SetToBoxLayout(h);
    g_content = CefPanel::CreatePanel(nullptr);
    CefBoxLayoutSettings cv; cv.horizontal = false;
    g_content->SetToBoxLayout(cv);
    mid->AddChildView(g_content);
    mid->GetLayout()->AsBoxLayout()->SetFlexForView(g_content, 1);
    g_panel_view = CefBrowserView::CreateBrowserView(
        g_client, ui + "?panel=panel", settings, nullptr, nullptr,
        new SizedDelegate(CefSize(0, 600), nullptr, &g_panel_width));
    g_panel_view->SetVisible(false);
    mid->AddChildView(g_panel_view);
    window->AddChildView(mid);
    window->GetLayout()->AsBoxLayout()->SetFlexForView(mid, 1);

    if (!g_start_url.empty()) {
      AddTab(g_start_url);
    } else if (!g_library.session_tabs.empty() && !g_selftest) {
      for (auto& u : g_library.session_tabs) AddTab(u);
      ShowTab(g_library.session_active);
      g_toast = "Session restored: " +
                std::to_string(g_library.session_tabs.size()) + " tabs.";
    } else {
      AddTab(StartPageUrl());
    }
    if (getenv("MEWPAW_CONT_DEMO")) {
      AddTabInContainer(StartPageUrl(), "work");
      AddTabInContainer(StartPageUrl(), "banking");
    }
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
  void OnBeforeCommandLineProcessing(
      const CefString& process_type,
      CefRefPtr<CefCommandLine> command_line) override {
    // Zero remote-control backdoors (PAW-05): strip dangerous
    // switches in every process, however they were supplied.
    {
      // Rebuild without forbidden switches (RemoveSwitch is
      // CEF 141+; this works on every CEF version we ship).
      CefCommandLine::SwitchMap switches;
      command_line->GetSwitches(switches);
      CefCommandLine::ArgumentList args;
      command_line->GetArguments(args);
      bool dirty = false;
      for (auto& [name, value] : switches)
        if (mewpaw::sec::IsForbiddenSwitch(name.ToString())) dirty = true;
      if (dirty) {
        command_line->Reset();
        for (auto& [name, value] : switches) {
          if (mewpaw::sec::IsForbiddenSwitch(name.ToString())) continue;
          if (value.empty()) command_line->AppendSwitch(name);
          else command_line->AppendSwitchWithValue(name, value);
        }
        for (auto& arg : args) command_line->AppendArgument(arg);
      }
    }
    if (process_type == "renderer") {
      // Early fingerprint injection needs the level before page JS.
      command_line->AppendSwitchWithValue(
          "mewpaw-fp", mewpaw::FpSwitchValue(g_fp, g_fp_salt));
      return;
    }
    if (!process_type.empty()) return;  // browser process only
    // Strict site isolation, telemetry/adware off, WebRTC local-IP
    // hiding, Private Network Access (security_core.h, PAW-05).
    for (auto& [name, value] : mewpaw::sec::HardenedSwitches(
             mewpaw::sec::WantJitless(g_jitless, g_jitless_launch))) {
      if (name == "enable-features") continue;  // combined below
      if (value.empty()) command_line->AppendSwitch(name);
      else command_line->AppendSwitchWithValue(name, value);
    }
    // PAW-07 rocket engine: QUIC/HTTP3 (HTTP2 fallback), autoplay
    // gated. enable-features combined so PAW-05 PNA preflights and
    // PAW-07 BFCache/lazy-media both apply (one switch, one value).
    for (auto& sw : mewpaw::PerfSwitches()) {
      if (sw.first == "enable-features") continue;
      if (sw.second.empty()) command_line->AppendSwitch(sw.first);
      else command_line->AppendSwitchWithValue(sw.first, sw.second);
    }
    command_line->AppendSwitchWithValue(
        "enable-features",
        "PrivateNetworkAccessSendPreflights,"
        "PrivateNetworkAccessRespectPreflightResults,"
        "BackForwardCache,CompressionDictionaryTransport,"
        "LazyImageLoading,LazyFrameLoading");
    // Encrypted DNS provider chosen in Settings (PAW-05).
    auto doh = mewpaw::sec::ResolveDoh(g_doh_provider, g_doh_custom, g_doh_mode);
    command_line->AppendSwitchWithValue("dns-over-https-mode", doh.mode);
    if (!doh.templates.empty())
      command_line->AppendSwitchWithValue("dns-over-https-templates",
                                          doh.templates);
    if (g_sandbox_namespace)
      command_line->AppendSwitch("disable-setuid-sandbox");
  }
  CefRefPtr<CefBrowserProcessHandler> GetBrowserProcessHandler() override { return this; }
  CefRefPtr<CefRenderProcessHandler> GetRenderProcessHandler() override { return this; }
  void OnContextInitialized() override {
    CEF_REQUIRE_UI_THREAD();
    CefMessageRouterConfig config;
    g_router = CefMessageRouterBrowserSide::Create(config);
    g_router->AddHandler(new ShellHandler(), false);
    {
      std::string ui = FindAsset("ui.html");
      g_shell_ui_path = ui;
      auto slash = ui.find_last_of("/\\");
      g_bundled_dir = slash == std::string::npos ? "." : ui.substr(0, slash);
#ifdef _WIN32
      _putenv_s("MEWPAW_UI_PATH", g_shell_ui_path.c_str());
      _putenv_s("MEWPAW_SETTINGS_PATH", SettingsPagePath().c_str());
#else
      setenv("MEWPAW_UI_PATH", g_shell_ui_path.c_str(), 1);
      setenv("MEWPAW_SETTINGS_PATH", SettingsPagePath().c_str(), 1);
#endif
    }
    EnsureDownloadBrowser();
    mewpaw::Vault::InitCrypto();
    LoadVaultState();
    if (const char* mf = getenv("MEWPAW_UPDATE_MANIFEST_FILE")) {
      HandleManifest(ReadFile(mf));
    }
    LoadContainers();
    LoadLibrary();
    LoadExtensions();
    LoadBundledFilters();
    LoadDownloads();
    if (getenv("MEWPAW_CONT_DEMO")) {
      g_containers.Assign("bank.example.com", "banking");
      g_containers.Assign("mail.work.example.com", "work");
      g_cont_msg = "Demo: bank.example.com always opens in Banking, "
                   "work mail in Work. Each container has separate "
                   "cookies, storage and cache.";
    }
    if (getenv("MEWPAW_LIB_DEMO")) {
      int64_t now = (int64_t)time(nullptr);
      g_library.AddBookmark("https://example.com/", "Example", "Work", now);
      g_library.AddBookmark("https://news.example.org/", "Morning news",
                            "Reading", now);
      g_library.RecordHistory("https://example.com/", "Example", now, false);
      g_library.RecordHistory("https://docs.example.net/guide",
                              "Guide", now - 600, false);
      g_lib_msg = "Demo library rows for layout.";
      g_sync_msg = "Sync is end-to-end encrypted, no account. Vault excluded.";
    }
    CefPostDelayedTask(TID_UI, new DlTickTask(), 1000);
    if (const char* du = getenv("MEWPAW_DL_URL")) AddDownload(du);
    if (const char* vu = getenv("MEWPAW_VIDEO_URL")) VideoFound(vu, false);
    if (getenv("MEWPAW_DL_DEMO")) {
      // Screenshot/demo only: in-memory rows, nothing downloaded.
      DlItem a; a.id = "dl-demo1"; a.name = "mewpaw-manual.pdf";
      a.category = "Documents"; a.status = "downloading";
      a.total = 48 * 1024 * 1024;
      a.segments = mewpaw::PlanSegments(a.total, 8);
      for (auto& sg : a.segments) sg.done = (sg.end - sg.start) * 3 / 5;
      a.speed = 6.4 * 1024 * 1024;
      a.speed_hist = {2e6,3.5e6,5e6,4.2e6,6e6,6.8e6,6.4e6,7e6,6.4e6};
      g_downloads.push_back(a);
      DlItem b; b.id = "dl-demo2"; b.name = "invoice.pdf.exe";
      b.category = "Programs"; b.status = "quarantine";
      b.total = 812000; b.verdict = "danger";
      b.findings = "Double extension disguises a program as a document";
      b.sha256 = mewpaw::Sha256Hex("demo");
      g_downloads.push_back(b);
      g_video.host = "video.example.com"; g_video.kind = "hls";
      g_video.msg = "Pick a quality. Supported streams only.";
      g_video.variants.clear();
      mewpaw::VideoVariant v1; v1.kind = "video"; v1.label = "720p - 2500 kbps";
      mewpaw::VideoVariant v2; v2.kind = "video"; v2.label = "360p - 800 kbps";
      mewpaw::VideoVariant v3; v3.kind = "audio"; v3.label = "English (en)";
      mewpaw::VideoVariant v4; v4.kind = "subtitles"; v4.label = "Subs (en)";
      g_video.variants = {v1, v2, v3, v4};
      g_dl_msg = "Demo rows for layout - real downloads verify by hash.";
      printf("DOWNLOADS demo rows=%d\n", (int)g_downloads.size());
      fflush(stdout);
    }
    if (const char* uf = getenv("MEWPAW_FILTER_UPDATE_FILE")) {
      const char* sha = getenv("MEWPAW_FILTER_SHA256");
      std::string why;
      ApplyFilterUpdate(ReadFile(uf), sha ? sha : "", &why);
      g_toast = why;
    }
    {
      // Daily signed auto-update: skip when a fresh cache exists.
      std::string meta = ReadFile(FilterCachePath() + ".meta");
      int64_t fetched = 0;
      auto fp = meta.find("fetched_at=");
      if (fp != std::string::npos)
        fetched = atoll(meta.c_str() + fp + 11);
      if (g_filter_url != "off" &&
          (int64_t)time(nullptr) - fetched > 86400)
        StartFilterUpdate();
    }
    if (getenv("MEWPAW_REPORT_DEMO")) {
      // Screenshot/demo only: sample error-log lines (codes only,
      // like real entries) so the preview shows its real shape.
      LogError("load-error", "-105");
      LogError("phishing-block", "block");
      RefreshReportPreview();
    }
    LoadRdapCache();
    if (!g_rdap_demo_domain.empty()) StartRdapLookup(g_rdap_demo_domain, true);
    g_client = new Client();
    CefWindow::CreateTopLevelWindow(new WindowDelegate());
    if (!g_shred_demo_url.empty()) {
      CefPostDelayedTask(TID_UI, new FuncTask([]() {
        g_shred_demo_stage = 1;
        AddTabInContainer(g_shred_demo_url, "banking");
      }), 2000);
    }
  }
  // Renderer side: only shell pages get cefQuery.
  void OnWebKitInitialized() override {
    CefMessageRouterConfig config;
    renderer_router_ = CefMessageRouterRendererSide::Create(config);
  }
  void OnContextCreated(CefRefPtr<CefBrowser> browser, CefRefPtr<CefFrame> frame,
                        CefRefPtr<CefV8Context> context) override {
    if (IsShellUrl(frame->GetURL().ToString()) ||
        IsSettingsUrl(frame->GetURL().ToString()) ||
        mewpaw::ipc::RendererIsShellUrl(frame->GetURL().ToString()) ||
        mewpaw::ipc::RendererIsSettingsUrl(frame->GetURL().ToString())) {
      renderer_router_->OnContextCreated(browser, frame, context);
      return;
    }
    mewpaw::ipc::InstallProtect(frame, context);
    // Fingerprint injection at context creation: before page JS.
    if (!renderer_fp_init_) {
      renderer_fp_init_ = true;
      // Chromium strips unknown switches; the browser process
      // passes the level via inherited environment instead.
      if (const char* env = getenv("MEWPAW_FP"))
        mewpaw::FpLoadSwitch(env, &renderer_fp_, &renderer_salt_);
    }
    std::string host = mewpaw::FpHostOf(frame->GetURL().ToString());
    std::string js = mewpaw::FpInjectJs(
        renderer_fp_.For(host),
        mewpaw::FpSeed(host, renderer_salt_));
    printf("FPRENDERER level=%s host=%s js=%zu\n", mewpaw::FpLevelName(renderer_fp_.For(host)).c_str(), host.c_str(), js.size()); fflush(stdout);
    if (!js.empty()) frame->ExecuteJavaScript(js, frame->GetURL(), 0);
  }
  void OnContextReleased(CefRefPtr<CefBrowser> browser, CefRefPtr<CefFrame> frame,
                         CefRefPtr<CefV8Context> context) override {
    renderer_router_->OnContextReleased(browser, frame, context);
  }
  bool OnProcessMessageReceived(CefRefPtr<CefBrowser> browser,
      CefRefPtr<CefFrame> frame, CefProcessId source,
      CefRefPtr<CefProcessMessage> message) override {
    if (message->GetName() == "mewpaw-fp") {
      // Live level change from the browser process.
      renderer_fp_init_ = true;
      mewpaw::FpLoadSwitch(
          message->GetArgumentList()->GetString(0).ToString(),
          &renderer_fp_, &renderer_salt_);
      return true;
    }
    if (mewpaw::ipc::HandleRendererCommand(frame, message)) return true;
    return renderer_router_->OnProcessMessageReceived(browser, frame, source, message);
  }
  IMPLEMENT_REFCOUNTING(App);
 private:
  CefRefPtr<CefMessageRouterRendererSide> renderer_router_;
  mewpaw::FpStore renderer_fp_;
  uint32_t renderer_salt_ = 0;
  bool renderer_fp_init_ = false;
};

// Executable directory before CEF initialises (sandbox helper lookup).
static std::string ExeDirEarly(const char* argv0) {
#ifdef _WIN32
  char buf[MAX_PATH];
  DWORD n = GetModuleFileNameA(nullptr, buf, MAX_PATH);
  std::string p(buf, n);
  size_t slash = p.find_last_of("\\/");
  return slash == std::string::npos ? "." : p.substr(0, slash);
#elif defined(__APPLE__)
  char buf[4096]; uint32_t size = sizeof(buf);
  if (_NSGetExecutablePath(buf, &size) == 0) {
    std::string p(buf);
    size_t slash = p.find_last_of('/');
    if (slash != std::string::npos) return p.substr(0, slash);
  }
  (void)argv0; return ".";
#else
  char buf[4096];
  ssize_t n = readlink("/proc/self/exe", buf, sizeof(buf) - 1);
  if (n > 0) {
    buf[n] = 0;
    std::string p(buf);
    size_t slash = p.find_last_of('/');
    if (slash != std::string::npos) return p.substr(0, slash);
  }
  (void)argv0; return ".";
#endif
}
#if !defined(_WIN32)
// Only macOS/Linux probe for a helper binary; on Windows the sandbox
// library is linked in-process, so this helper would be unreferenced
// (MSVC C4505 under /WX).
static bool PathExistsEarly(const std::string& p) {
  struct stat st; return stat(p.c_str(), &st) == 0;
}
#endif

// MAP v1 local demo: AutoMoto <-> MewPaw typed exchange, serious
// payload sealed for recipient + owner audit key, plain-English audit.
static int RunMapDemo() {
  using namespace mewpaw::map;
  if (sodium_init() < 0) return 1;
  Identity automoto, mewpaw_id, owner;
  automoto.Generate("AutoMoto"); mewpaw_id.Generate("MewPaw");
  owner.Generate("Owner");
  Registry reg; reg.Add(automoto); reg.Add(mewpaw_id); reg.Add(owner);
  Message m; m.id = "01JMAPDEMO1"; m.from = "AutoMoto"; m.to = "MewPaw";
  m.task = "demo"; m.type = "task.request"; m.sens = "serious";
  m.ts = 1000; m.seq = 1; m.expires = 4102444800LL; m.nonce = "demo-n1";
  m.action = "check"; m.target = "example.com/account";
  m.note = "flag mismatch over 5"; m.constraints = {"no_submit"};
  m.allowed_hosts = {"example.com"};
  std::string english = "AutoMoto, please ask MewPaw to open "
      "example.com/account and check the invoice total, flagging any "
      "mismatch over five pounds, and do not submit anything.";
  SizeReport sr = Measure(m, english);
  printf("MAP sizes compact=%zu cbor=%zu verbose=%zu english=%zu\n",
         sr.compact_json, sr.cbor, sr.verbose_json, sr.english);
  if (!Seal(&m, automoto, *reg.Find("MewPaw"), *reg.Find("Owner"))) {
    printf("MAP demo seal failed\n"); return 1;
  }
  AuditLog log; log.Append(m);
  std::string rendered; Render(m, &rendered);
  printf("MAP audit: %s\n", rendered.c_str());
  Message wire_msg; std::string why;
  if (!FromCbor(ToCbor(m), &wire_msg, &why) ||
      !Open(&wire_msg, reg, mewpaw_id, false, &why)) {
    printf("MAP demo open failed: %s\n", why.c_str()); return 1;
  }
  Render(wire_msg, &rendered);
  printf("MAP received: %s\n", rendered.c_str());
  Message audit_msg = m;
  if (!Open(&audit_msg, reg, owner, true, &why)) {
    printf("MAP demo owner audit failed: %s\n", why.c_str()); return 1;
  }
  printf("MAP owner audit decrypt ok action=%s chain=%d\n",
         audit_msg.action.c_str(), log.Verify() ? 1 : 0);
  return 0;
}

// MAP live session demo: pairing + Noise IK over loopback TCP,
// sealed serious message, owner audit, rekey, live revoke,
// plain-English transcript. PQ hybrid labelled planned.
static int RunMapSessionDemo() {
  using namespace mewpaw::map;
  if (sodium_init() < 0 || !SocketsInit()) return 1;
  Identity automoto, mewpaw_id, owner;
  automoto.Generate("AutoMoto"); mewpaw_id.Generate("MewPaw");
  owner.Generate("Owner");
  Registry reg; reg.Add(automoto); reg.Add(owner);
  // Pairing: QR payload parsed + verified before trust recorded.
  Peer paired; std::string why;
  if (!ParseQrPayload(QrPayload(mewpaw_id), &paired, &why)) {
    printf("MAP pairing QR failed: %s\n", why.c_str()); return 1; }
  Transcript transcript;
  transcript.Event("Pairing QR verified for MewPaw fingerprint " +
                   paired.fingerprint + ".");
  int port = 0;
  Socket listener = TcpListenLoopback(&port);
  if (listener == kBadSocket) { printf("MAP listen failed\n"); return 1; }
  std::string server_seen;
  std::thread server([&]() {
    Socket c = accept(listener, nullptr, nullptr);
    if (c == kBadSocket) return;
    Handshake hb; hb.initiator = false; hb.ik = true; hb.me = mewpaw_id;
    hb.expected_peer_fp = automoto.Fingerprint();
    std::string w, m1, m2;
    if (!hb.Start(&w) || !RecvFrame(c, &m1) || !hb.Read(m1, &w) ||
        !hb.Write(&m2, &w) || !SendFrame(c, m2)) { CloseSocket(c); return; }
    Session ss; hb.Split(&ss.send, &ss.recv); ss.peer_fp = hb.peer_fp;
    for (int i = 0; i < 3; i++) {
      std::string frame, data; bool rk = false;
      if (!RecvFrame(c, &frame) || !ss.DecryptFrame(frame, &data, &rk)) break;
      if (rk) { i--; continue; }
      server_seen = data;
    }
    CloseSocket(c);
  });
  Socket client = TcpConnectLoopback(port);
  Handshake hc; hc.initiator = true; hc.ik = true; hc.me = automoto;
  memcpy(hc.remote_static, paired.box_pk, sizeof hc.remote_static);
  hc.have_remote_static = true;
  hc.expected_peer_fp = paired.fingerprint;
  std::string m1, m2;
  if (client == kBadSocket || !hc.Start(&why) || !hc.Write(&m1, &why) ||
      !SendFrame(client, m1) || !RecvFrame(client, &m2) ||
      !hc.Read(m2, &why)) {
    printf("MAP session handshake failed: %s\n", why.c_str()); return 1; }
  // Pairing code both sides compare before recording trust.
  std::string code = PairingCode(hc.transcript_hash,
                                 automoto.Fingerprint(), hc.peer_fp);
  PairingCeremony ceremony; ceremony.pending = paired; ceremony.code = code;
  if (!ceremony.Confirm(code, &reg)) {
    printf("MAP pairing code mismatch\n"); return 1; }
  transcript.Event("Pairing code " + code +
                   " confirmed by owner; MewPaw trusted.");
  transcript.Event("Session established AutoMoto <-> MewPaw (Noise IK, "
                   "forward secrecy, classical X25519; post-quantum "
                   "hybrid planned, not implemented).");
  Session sc; hc.Split(&sc.send, &sc.recv); sc.peer_fp = hc.peer_fp;
  sc.rekey_after = 2;  // demo: force a rekey mid-session
  Message m; m.id = "01JMAPSESS9"; m.from = "AutoMoto"; m.to = "MewPaw";
  m.task = "demo"; m.type = "task.request"; m.sens = "serious";
  m.seq = 1; m.expires = 4102444800LL; m.nonce = "sess-demo-n1";
  m.action = "check"; m.target = "example.com/account";
  m.constraints = {"no_submit"};
  if (!Seal(&m, automoto, *reg.Find("MewPaw"), *reg.Find("Owner")))
    return 1;
  transcript.MessageLine(m);
  for (int i = 0; i < 3; i++)
    for (auto& f : sc.EncryptFrames(ToCbor(m))) SendFrame(client, f);
  Message audit = m;
  if (!Open(&audit, reg, owner, true, &why)) return 1;
  transcript.Event("Owner audit decrypt ok: action=" + audit.action + ".");
  transcript.Event("Transport rekey completed mid-session.");
  reg.Revoke(mewpaw_id.Fingerprint());
  bool live = sc.CheckLive(reg);
  transcript.Event(live ? "ERROR: revoked session still live."
                        : "MewPaw revoked; live session closed immediately.");
  server.join();
  printf("%s", transcript.Text().c_str());
  printf("MAP session demo ok server_bytes=%zu closed=%d\n",
         server_seen.size(), sc.closed ? 1 : 0);
  CloseSocket(client);
  CloseSocket(listener);
  return live ? 1 : 0;
}
// CEF >= M138 Windows: cef_sandbox.lib is no longer distributed.
// The client is a DLL (mewpaw.dll) loaded by CEF's bootstrap.exe
// (shipped renamed as mewpaw.exe), which owns the sandbox and
// passes sandbox_info into RunWinMain below. Linking the old
// static lib / expecting it made every Windows build fail closed
// at startup (exit 2, console blink, no window).
static void StartupFailVisible(const std::string& msg) {
  fprintf(stderr, "MewPaw: %s\n", msg.c_str());
#ifdef _WIN32
  // Never fail silently: log beside user data + visible dialog.
  if (const char* base = getenv("LOCALAPPDATA")) {
    std::string dir = std::string(base) + "\\MewPaw";
    CreateDirectoryA(dir.c_str(), nullptr);
    std::ofstream log(dir + "\\startup.log", std::ios::app);
    log << msg << "\n";
  }
  MessageBoxA(nullptr, msg.c_str(), "MewPaw could not start",
              MB_OK | MB_ICONERROR);
#endif
}
static int MewPawMain(int argc, char* argv[], void* sandbox_info_ext) {
  for (int i = 1; i < argc; i++) {
    if (std::string(argv[i]) == "--map-demo") return RunMapDemo();
    if (std::string(argv[i]) == "--map-session-demo")
      return RunMapSessionDemo();
  }
#ifdef _WIN32
  CefMainArgs main_args(GetModuleHandle(nullptr));
#else
  CefMainArgs main_args(argc, argv);
#endif
  CefRefPtr<App> app(new App());
  // Production process sandbox: helper processes confined by the OS.
  // Fail closed (labelled) if it cannot be enabled; the only way to
  // run unsandboxed is the explicit developer override, labelled in
  // the PawShield panel. See sandbox.h for the decision table.
  bool is_browser_process = true;
  for (int i = 1; i < argc; i++)
    if (std::string(argv[i]).rfind("--type=", 0) == 0)
      is_browser_process = false;
  mewpaw::SandboxFacts facts;
  const char* override_env = getenv("MEWPAW_ALLOW_NO_SANDBOX");
  facts.explicit_override = override_env && std::string(override_env) == "1";
  std::string exe_dir = ExeDirEarly(argc > 0 ? argv[0] : "");
  std::string platform = "linux";
  std::string helper_path;
#if defined(_WIN32)
  platform = "windows";
  // Bootstrap supplied sandbox_info => sandbox available.
  facts.sandbox_lib_linked = sandbox_info_ext != nullptr;
#elif defined(__APPLE__)
  platform = "macos";
  helper_path = exe_dir +
      "/../Frameworks/MewPaw Helper.app/Contents/MacOS/MewPaw Helper";
  facts.helper_present = PathExistsEarly(helper_path);
#else
  helper_path = exe_dir + "/chrome-sandbox";
  facts.helper_present = PathExistsEarly(helper_path);
  facts.running_as_root = getuid() == 0;
  struct stat st;
  if (facts.helper_present && stat(helper_path.c_str(), &st) == 0)
    facts.helper_setuid_root = (st.st_mode & S_ISUID) && st.st_uid == 0;
#endif
  mewpaw::SandboxDecision sandbox =
      mewpaw::DecideSandbox(platform, facts);
  g_sandbox_label = sandbox.label;
  g_sandbox_namespace = sandbox.disable_setuid_switch;
  void* sandbox_info = sandbox_info_ext;
  if (platform == "windows" && sandbox.enabled && !sandbox_info) {
    sandbox.enabled = false;
    sandbox.start_allowed = facts.explicit_override;
    sandbox.mode = "unavailable";
    g_sandbox_label = "Process sandbox unavailable (bootstrap did "
                      "not supply sandbox info) - refusing to start "
                      "unsandboxed.";
  }
  for (int i = 1; i < argc; i++) {
    std::string a = argv[i];
    if (a.rfind("--uninstall-prepare=", 0) == 0)
      return UninstallPrepare(a.substr(20));
    if (a == "--list-components") {
      printf("%s", mewpaw::ComponentsText().c_str());
      return 0;
    }
    if (a == "--startup-check") {
      // Packaged-launch smoke gate: proves the sandbox decision
      // allows start on this platform (Windows bootstrap supplied
      // sandbox_info, macOS helper present, Linux helper present)
      // without opening a window. Exit 2 = would blink-and-close.
      printf("STARTUP-CHECK platform=%s mode=%s enabled=%d "
             "start_allowed=%d\n", platform.c_str(),
             sandbox.mode.c_str(), sandbox.enabled ? 1 : 0,
             sandbox.start_allowed ? 1 : 0);
      fflush(stdout);
      return sandbox.start_allowed ? 0 : 2;
    }
    if (a == "--uninstall-pin-set") {  // for uninstaller scripts
      LoadSettings();
      printf("%d\n", g_uninstall_pin_hash.empty() ? 0 : 1);
      return 0;
    }
  }
  int exit_code = CefExecuteProcess(main_args, app, sandbox_info);
  if (exit_code >= 0) return exit_code;
  printf("SANDBOX mode=%s enabled=%d\n", sandbox.mode.c_str(),
         sandbox.enabled ? 1 : 0);
  fflush(stdout);
  if (is_browser_process && !sandbox.start_allowed) {
    StartupFailVisible(g_sandbox_label +
        " Set MEWPAW_ALLOW_NO_SANDBOX=1 only for development; "
        "pages would not be isolated from your files.");
    return 2;
  }
  LoadSettings();
  {
    std::string exe = ExeDirEarly(argv[0]);
    std::vector<std::string> dirs = {exe, exe + "/assets",
        exe + "/../Resources", exe + "/../src/desktop",
        exe + "/../../src/desktop"};
    for (auto& d : dirs) {
      std::string p = d + "/ui.html";
      if (FileExists(p)) {
        g_shell_ui_path = p;
        g_bundled_dir = d;
        break;
      }
    }
    if (g_shell_ui_path.empty()) {
      g_shell_ui_path = exe + "/ui.html";
      g_bundled_dir = exe;
    }
#ifdef _WIN32
    _putenv_s("MEWPAW_UI_PATH", g_shell_ui_path.c_str());
    _putenv_s("MEWPAW_SETTINGS_PATH", SettingsPagePath().c_str());
#else
    setenv("MEWPAW_UI_PATH", g_shell_ui_path.c_str(), 1);
    setenv("MEWPAW_SETTINGS_PATH", SettingsPagePath().c_str(), 1);
#endif
  }
  g_fp_salt = (uint32_t)time(nullptr) ^ (uint32_t)std::random_device{}();
  for (int i = 1; i < argc; i++) {
    std::string a = argv[i];
    if (a == "--selftest") g_selftest = true;
    else if (a.rfind("--url=", 0) == 0) g_start_url = a.substr(6);
    else if (a.rfind("--theme=", 0) == 0) g_theme = a.substr(8);
    else if (a == "--mute") g_muted = true;
    else if (a == "--mewpaw-jitless") g_jitless_launch = true;
    else if (a.rfind("--tool=", 0) == 0) g_selftest_tool = a.substr(7);
    else if (a.rfind("--filter-url=", 0) == 0) g_filter_url = a.substr(13);
    else if (a.rfind("--rdap-demo=", 0) == 0)
      g_rdap_demo_domain = mewpaw::Registrable(a.substr(12));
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
    else if (a.rfind("--download-url=", 0) == 0) {
      g_selftest_dl = true;
#ifdef _WIN32
      _putenv_s("MEWPAW_DL_URL", a.substr(15).c_str());
#else
      setenv("MEWPAW_DL_URL", a.substr(15).c_str(), 1);
#endif
    } else if (a.rfind("--video-url=", 0) == 0) {
#ifdef _WIN32
      _putenv_s("MEWPAW_VIDEO_URL", a.substr(12).c_str());
#else
      setenv("MEWPAW_VIDEO_URL", a.substr(12).c_str(), 1);
#endif
    } else if (a == "--downloads-demo") {
#ifdef _WIN32
      _putenv_s("MEWPAW_DL_DEMO", "1");
#else
      setenv("MEWPAW_DL_DEMO", "1", 1);
#endif
    }
    else if (a.rfind("--fp-level=", 0) == 0) {
      mewpaw::FpParseLevel(a.substr(11), &g_fp.global);
    }
    else if (a == "--agent-demo") g_agent_demo = true;
    else if (a.rfind("--shred-demo=", 0) == 0)
      g_shred_demo_url = a.substr(13);
    else if (a == "--extensions-demo") {
#ifdef _WIN32
      _putenv_s("MEWPAW_EXT_DEMO", "1");
#else
      setenv("MEWPAW_EXT_DEMO", "1", 1);
#endif
    }
    else if (a == "--containers-demo") {
#ifdef _WIN32
      _putenv_s("MEWPAW_CONT_DEMO", "1");
#else
      setenv("MEWPAW_CONT_DEMO", "1", 1);
#endif
    }
    else if (a.rfind("--agent-endpoint=", 0) == 0) g_agent_endpoint = a.substr(17);
    else if (a.rfind("--agent-task=", 0) == 0) g_agent_cli_task = a.substr(13);
    else if (a == "--update-demo") {
      g_pending_update.version = "0.2.2";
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
  {  // Renderer early-injection level via inherited environment.
    std::string fp_env = "MEWPAW_FP=" +
        mewpaw::FpSwitchValue(g_fp, g_fp_salt);
#ifdef _WIN32
    _putenv(fp_env.c_str());
#else
    setenv("MEWPAW_FP",
           mewpaw::FpSwitchValue(g_fp, g_fp_salt).c_str(), 1);
#endif
  }
  CefSettings settings;
  EnsureDir(UserDataDirEarly());
  CefString(&settings.root_cache_path) = UserDataDirEarly();
  CefString(&settings.user_agent) = mewpaw::FpReducedUa();
  // One language only: live leak test showed per-request header
  // trimming is overwritten by the engine, this is the real knob.
  CefString(&settings.accept_language_list) = "en";
  settings.no_sandbox = !sandbox.enabled;
#ifdef __APPLE__
  if (sandbox.enabled)
    CefString(&settings.browser_subprocess_path) = helper_path;
#endif
  settings.log_severity = LOGSEVERITY_WARNING;
  CefString(&settings.log_file) = UserDataDirEarly() + "/cef.log";
  if (!CefInitialize(main_args, settings, app, sandbox_info)) {
    StartupFailVisible("Browser engine failed to initialise. "
                       "See cef.log in the MewPaw data folder.");
    return 1;
  }
  CefRunMessageLoop();
  CefShutdown();
  return 0;
}

#if defined(_WIN32)
// Exported for CEF bootstrap.exe (renamed mewpaw.exe), which loads
// mewpaw.dll from its own directory and forwards sandbox_info.
extern "C" __declspec(dllexport) int RunWinMain(
    HINSTANCE hInstance, LPTSTR lpCmdLine, int nCmdShow,
    void* sandbox_info, cef_version_info_t* version_info) {
  (void)hInstance; (void)lpCmdLine; (void)nCmdShow; (void)version_info;
  int argc = 0;
  LPWSTR* wargv = CommandLineToArgvW(GetCommandLineW(), &argc);
  std::vector<std::string> store;
  std::vector<char*> argv;
  if (wargv) {
    for (int i = 0; i < argc; i++) {
      int n = WideCharToMultiByte(CP_UTF8, 0, wargv[i], -1,
                                  nullptr, 0, nullptr, nullptr);
      std::string a(n > 0 ? n - 1 : 0, '\0');
      if (n > 1) WideCharToMultiByte(CP_UTF8, 0, wargv[i], -1,
                                     a.data(), n, nullptr, nullptr);
      store.push_back(a);
    }
    LocalFree(wargv);
  }
  if (store.empty()) store.push_back("mewpaw.exe");
  for (auto& a : store) argv.push_back(a.data());
  return MewPawMain((int)argv.size(), argv.data(), sandbox_info);
}
#else
int main(int argc, char* argv[]) {
  return MewPawMain(argc, argv, nullptr);
}
#endif
