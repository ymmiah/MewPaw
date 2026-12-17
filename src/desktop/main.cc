// MewPaw desktop: branded HTML shell (ui.html) in CEF browser views around
// real content browser views. Midnight/Cloud/Electric Violet themes,
// PawShield sidebar + tool dock, sounds, launch animation (in ui.html).
// Original code. Tagline: Browse safe. Stay private.
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <set>
#include <sstream>
#include <string>
#include <vector>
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
#include "include/views/cef_box_layout.h"
#include "include/views/cef_browser_view.h"
#include "include/views/cef_browser_view_delegate.h"
#include "include/views/cef_panel.h"
#include "include/views/cef_window.h"
#include "include/views/cef_window_delegate.h"
#include "include/wrapper/cef_helpers.h"
#include "include/wrapper/cef_message_router.h"
#include "pawshield_core.h"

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

static bool FileExists(const std::string& p) { std::ifstream f(p); return f.good(); }
static std::string ExeDir() {
  CefString path; CefGetPath(PK_DIR_EXE, path);
  return path.ToString();
}
static std::string FindAsset(const std::string& name) {
  std::vector<std::string> dirs = {ExeDir(), ".", "src/desktop",
      "../src/desktop", "../../src/desktop", "app/assets",
      "../../app/assets", ExeDir() + "/assets"};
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
    << "\ndock=" << (g_dock_visible ? 1 : 0) << "\n";
}
static void LoadSettings() {
  std::ifstream f(SettingsPath());
  std::string line;
  while (std::getline(f, line)) {
    if (line.rfind("theme=", 0) == 0) g_theme = line.substr(6);
    if (line.rfind("muted=", 0) == 0) g_muted = line.substr(6) == "1";
    if (line.rfind("dock=", 0) == 0) g_dock_visible = line.substr(5) == "1";
  }
  if (g_theme != "cloud" && g_theme != "violet") g_theme = "midnight";
}
static std::string JsonEscape(const std::string& s) {
  std::string o;
  for (char c : s) {
    if (c == '"' || c == '\\') { o += '\\'; o += c; }
    else if (c == '\n') o += "\\n";
    else if ((unsigned char)c >= 0x20) o += c;
  }
  return o;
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
     << "\",toast:\"" << JsonEscape(g_toast) << "\",active:" << g_active
     << ",tabs:[";
  for (size_t i = 0; i < g_tabs.size(); i++) {
    if (i) js << ",";
    js << "{title:\"" << JsonEscape(g_tabs[i].title) << "\",host:\""
       << JsonEscape(mewpaw::HostOf(g_tabs[i].url)) << "\"}";
  }
  js << "]});";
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
    } else if (action == "tool") {
      if (arg == "menu" || arg == "update-now") {
        // Demo update popup + chime (real updater is a later layer).
        PlaySoundFile("mewpaw-update-ready.wav");
        for (auto& sb : g_shell_browsers)
          if (sb) sb->GetMainFrame()->ExecuteJavaScript(
              "window.mewpawUpdate&&window.mewpawUpdate();",
              sb->GetMainFrame()->GetURL(), 0);
        g_toast = "Update popup is a demo — real updater next.";
      } else {
        g_toast = arg + " tool: coming in the next layer — not faked as working.";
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
    if (g_shield.ShouldBlock(url, top_)) {
      printf("BLOCKED %s\n", url.c_str()); fflush(stdout);
      return RV_CANCEL;
    }
    return RV_CONTINUE;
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
      CefRefPtr<CefRequest> request, bool user_gesture, bool is_redirect) override {
    if (g_router) g_router->OnBeforeBrowse(browser, frame);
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
    if (g_shell_ids.count(b->GetIdentifier())) return;
    for (auto& t : g_tabs)
      if (t.view->GetBrowser() &&
          t.view->GetBrowser()->GetIdentifier() == b->GetIdentifier())
        t.title = title.ToString();
    Broadcast();
  }
  void OnLoadEnd(CefRefPtr<CefBrowser> b, CefRefPtr<CefFrame> f, int) override {
    if (!f->IsMain()) return;
    if (g_shell_ids.count(b->GetIdentifier())) { Broadcast(); return; }
    Broadcast();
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
      CefPostDelayedTask(TID_UI, new QuitTask(), 800);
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
  }
  CefSettings settings;
  settings.no_sandbox = true;  // MVP: production sandbox is an open item
  settings.log_severity = LOGSEVERITY_WARNING;
  if (!CefInitialize(main_args, settings, app, nullptr)) return 1;
  CefRunMessageLoop();
  CefShutdown();
  return 0;
}
