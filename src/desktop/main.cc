// MewPaw desktop MVP: engine + shell integration (CEF Views, Alloy style).
// Window: tab strip, back/forward/reload, address bar, PawShield badge and
// brief panel with per-site tracking toggle, real web navigation, request
// blocking via PawShield core. Original code.
#include <cstdio>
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
#else
#include <unistd.h>
#endif
#include "include/cef_app.h"
#include "include/cef_browser.h"
#include "include/cef_client.h"
#include "include/cef_display_handler.h"
#include "include/cef_life_span_handler.h"
#include "include/cef_load_handler.h"
#include "include/cef_request_handler.h"
#include "include/cef_task.h"
#include "include/base/cef_callback.h"
#include "include/cef_resource_request_handler.h"
#include "include/views/cef_box_layout.h"
#include "include/views/cef_browser_view.h"
#include "include/views/cef_button_delegate.h"
#include "include/views/cef_label_button.h"
#include "include/views/cef_panel.h"
#include "include/views/cef_textfield.h"
#include "include/views/cef_textfield_delegate.h"
#include "include/views/cef_window.h"
#include "include/views/cef_window_delegate.h"
#include "include/wrapper/cef_helpers.h"
#include "pawshield_core.h"

static mewpaw::PawShield g_shield;
static std::string g_start_url = "https://example.com";
static bool g_selftest = false;
static CefRefPtr<CefWindow> g_window;

class Client;
static Client* g_client = nullptr;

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
               public CefRequestHandler {
 public:
  CefRefPtr<CefLifeSpanHandler> GetLifeSpanHandler() override { return this; }
  CefRefPtr<CefLoadHandler> GetLoadHandler() override { return this; }
  CefRefPtr<CefDisplayHandler> GetDisplayHandler() override { return this; }
  CefRefPtr<CefRequestHandler> GetRequestHandler() override { return this; }
  CefRefPtr<CefResourceRequestHandler> GetResourceRequestHandler(
      CefRefPtr<CefBrowser> b, CefRefPtr<CefFrame>, CefRefPtr<CefRequest>,
      bool, bool, const CefString&, bool&) override {
    return new ResourceHandler(mewpaw::HostOf(b->GetMainFrame()->GetURL().ToString()));
  }
  void OnAddressChange(CefRefPtr<CefBrowser> b, CefRefPtr<CefFrame> f,
                       const CefString& url) override;
  void OnLoadEnd(CefRefPtr<CefBrowser> b, CefRefPtr<CefFrame> f, int) override {
    if (f->IsMain() && g_selftest) {
      printf("SELFTEST loaded %s blocked=%d allowed=%d\n",
             f->GetURL().ToString().c_str(), g_shield.blocked_count,
             g_shield.allowed_count);
      fflush(stdout);
      struct QuitTask : CefTask { void Execute() override { if (g_window) g_window->Close(); else CefQuitMessageLoop(); }
        IMPLEMENT_REFCOUNTING(QuitTask); };
      CefPostDelayedTask(TID_UI, new QuitTask(), 500);
    }
  }
  IMPLEMENT_REFCOUNTING(Client);
};

// ---- UI ----
struct Tab {
  CefRefPtr<CefBrowserView> view;
  CefRefPtr<CefLabelButton> button;
  std::string url;
};
static std::vector<Tab> g_tabs;
static int g_active = 0;
static CefRefPtr<CefPanel> g_content;
static CefRefPtr<CefPanel> g_tabstrip;
static CefRefPtr<CefPanel> g_shield_panel;
static CefRefPtr<CefTextfield> g_address;
static CefRefPtr<CefLabelButton> g_shield_btn;
static CefRefPtr<CefLabelButton> g_toggle_btn;
static CefRefPtr<CefLabelButton> g_status_btn;
static CefRefPtr<CefBrowser> ActiveBrowser() {
  if (g_tabs.empty()) return nullptr;
  return g_tabs[g_active].view->GetBrowser();
}
static std::string ActiveHost() {
  auto b = ActiveBrowser();
  return b ? mewpaw::HostOf(b->GetMainFrame()->GetURL().ToString()) : "";
}
static void RefreshShield() {
  std::string host = ActiveHost();
  bool on = g_shield.TrackingEnabledFor(host);
  if (g_shield_btn) g_shield_btn->SetText(on ? "PawShield" : "PawShield off");
  if (g_toggle_btn)
    g_toggle_btn->SetText(on ? "Tracking protection: ON for this site (tap to turn off)"
                             : "Tracking protection: OFF for this site (tap to turn on)");
  if (g_status_btn) {
    char buf[160];
    snprintf(buf, sizeof(buf), "%s  blocked %d  allowed %d",
             host.c_str(), g_shield.blocked_count, g_shield.allowed_count);
    g_status_btn->SetText(buf);
  }
}
static void ShowTab(int idx) {
  if (idx < 0 || idx >= (int)g_tabs.size()) return;
  g_active = idx;
  for (size_t i = 0; i < g_tabs.size(); i++) {
    bool show = (int)i == idx;
    g_tabs[i].view->SetVisible(show);
    g_tabs[i].button->SetText((show ? "* " : "") +
        (g_tabs[i].url.empty() ? std::string("New tab")
                               : mewpaw::HostOf(g_tabs[i].url)));
  }
  if (g_address) g_address->SetText(g_tabs[idx].url);
  RefreshShield();
  if (g_content) g_content->Layout();
}

class ButtonDelegate : public CefButtonDelegate {
 public:
  explicit ButtonDelegate(std::string action) : action_(std::move(action)) {}
  void OnButtonPressed(CefRefPtr<CefButton>) override {
    auto b = ActiveBrowser();
    if (action_ == "back" && b && b->CanGoBack()) b->GoBack();
    else if (action_ == "forward" && b && b->CanGoForward()) b->GoForward();
    else if (action_ == "reload" && b) b->Reload();
    else if (action_ == "shield" && g_shield_panel) {
      g_shield_panel->SetVisible(!g_shield_panel->IsVisible());
      RefreshShield();
      if (g_window) g_window->Layout();
    } else if (action_ == "toggle") {
      std::string host = ActiveHost();
      g_shield.SetTracking(host, !g_shield.TrackingEnabledFor(host));
      RefreshShield();
      if (b) b->Reload();
    } else if (action_.rfind("tab:", 0) == 0) {
      ShowTab(atoi(action_.c_str() + 4));
    } else if (action_ == "newtab") {
      extern void AddTab(const std::string&);
      AddTab("https://example.com");
    }
  }
  IMPLEMENT_REFCOUNTING(ButtonDelegate);
 private:
  std::string action_;
};

class AddressDelegate : public CefTextfieldDelegate {
 public:
  bool OnKeyEvent(CefRefPtr<CefTextfield> tf, const CefKeyEvent& e) override {
    if (e.type == KEYEVENT_RAWKEYDOWN && e.windows_key_code == 13) {  // Enter
      auto b = ActiveBrowser();
      if (b) b->GetMainFrame()->LoadURL(mewpaw::NormalizeUrl(tf->GetText().ToString()));
      return true;
    }
    return false;
  }
  IMPLEMENT_REFCOUNTING(AddressDelegate);
};

void AddTab(const std::string& url) {
  CefBrowserSettings settings;
  Tab tab;
  tab.url = url;
  tab.view = CefBrowserView::CreateBrowserView(g_client, url, settings,
                                               nullptr, nullptr, nullptr);
  int idx = (int)g_tabs.size();
  tab.button = CefLabelButton::CreateLabelButton(
      new ButtonDelegate("tab:" + std::to_string(idx)), "New tab");
  g_tabs.push_back(tab);
  g_tabstrip->AddChildView(tab.button);
  g_content->AddChildView(tab.view);
  g_content->GetLayout()->AsBoxLayout()->SetFlexForView(tab.view, 1);
  ShowTab(idx);
}

void Client::OnAddressChange(CefRefPtr<CefBrowser> b, CefRefPtr<CefFrame> f,
                             const CefString& url) {
  if (!f->IsMain()) return;
  for (size_t i = 0; i < g_tabs.size(); i++)
    if (g_tabs[i].view->GetBrowser() &&
        g_tabs[i].view->GetBrowser()->GetIdentifier() == b->GetIdentifier()) {
      g_tabs[i].url = url.ToString();
      if ((int)i == g_active && g_address) g_address->SetText(url);
    }
  ShowTab(g_active);
}

class WindowDelegate : public CefWindowDelegate {
 public:
  void OnWindowCreated(CefRefPtr<CefWindow> window) override {
    g_window = window;
    window->SetTitle("MewPaw - Browse safe. Stay private.");
    CefBoxLayoutSettings v; v.horizontal = false; v.inside_border_insets = {4,4,4,4};
    v.between_child_spacing = 4;
    window->SetToBoxLayout(v);

    // Tab strip
    g_tabstrip = CefPanel::CreatePanel(nullptr);
    CefBoxLayoutSettings h; h.horizontal = true; h.between_child_spacing = 4;
    g_tabstrip->SetToBoxLayout(h);
    auto newtab = CefLabelButton::CreateLabelButton(new ButtonDelegate("newtab"), "+");
    g_tabstrip->AddChildView(newtab);
    window->AddChildView(g_tabstrip);

    // Toolbar
    auto toolbar = CefPanel::CreatePanel(nullptr);
    toolbar->SetToBoxLayout(h);
    toolbar->AddChildView(CefLabelButton::CreateLabelButton(new ButtonDelegate("back"), "<"));
    toolbar->AddChildView(CefLabelButton::CreateLabelButton(new ButtonDelegate("forward"), ">"));
    toolbar->AddChildView(CefLabelButton::CreateLabelButton(new ButtonDelegate("reload"), "Reload"));
    g_address = CefTextfield::CreateTextfield(new AddressDelegate());
    g_address->SetText(g_start_url);
    toolbar->AddChildView(g_address);
    toolbar->GetLayout()->AsBoxLayout()->SetFlexForView(g_address, 1);
    g_shield_btn = CefLabelButton::CreateLabelButton(new ButtonDelegate("shield"), "PawShield");
    toolbar->AddChildView(g_shield_btn);
    window->AddChildView(toolbar);

    // PawShield brief panel (hidden until badge tapped)
    g_shield_panel = CefPanel::CreatePanel(nullptr);
    g_shield_panel->SetToBoxLayout(v);
    g_status_btn = CefLabelButton::CreateLabelButton(new ButtonDelegate("shield"), "PawShield brief");
    g_toggle_btn = CefLabelButton::CreateLabelButton(new ButtonDelegate("toggle"),
        "Tracking protection: ON for this site (tap to turn off)");
    g_shield_panel->AddChildView(g_status_btn);
    g_shield_panel->AddChildView(g_toggle_btn);
    g_shield_panel->SetVisible(false);
    window->AddChildView(g_shield_panel);

    // Content
    g_content = CefPanel::CreatePanel(nullptr);
    CefBoxLayoutSettings cv; cv.horizontal = false;
    g_content->SetToBoxLayout(cv);
    window->AddChildView(g_content);
    window->GetLayout()->AsBoxLayout()->SetFlexForView(g_content, 1);

    AddTab(g_start_url);
    window->CenterWindow(CefSize(1280, 800));
    window->Show();
  }
  void OnWindowDestroyed(CefRefPtr<CefWindow>) override { CefQuitMessageLoop(); }
  bool CanClose(CefRefPtr<CefWindow>) override { return true; }
  CefRect GetInitialBounds(CefRefPtr<CefWindow>) override {
    return CefRect(0, 0, 1280, 800);
  }
  IMPLEMENT_REFCOUNTING(WindowDelegate);
};

class App : public CefApp, public CefBrowserProcessHandler {
 public:
  CefRefPtr<CefBrowserProcessHandler> GetBrowserProcessHandler() override { return this; }
  void OnContextInitialized() override {
    CEF_REQUIRE_UI_THREAD();
    g_client = new Client();
    CefWindow::CreateTopLevelWindow(new WindowDelegate());
  }
  IMPLEMENT_REFCOUNTING(App);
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
  for (int i = 1; i < argc; i++) {
    std::string a = argv[i];
    if (a == "--selftest") g_selftest = true;
    else if (a.rfind("--url=", 0) == 0) g_start_url = a.substr(6);
  }
  CefSettings settings;
  settings.no_sandbox = true;  // MVP: production sandbox is an open item
  settings.log_severity = LOGSEVERITY_WARNING;
  if (!CefInitialize(main_args, settings, app, nullptr)) return 1;
  CefRunMessageLoop();
  CefShutdown();
  return 0;
}
