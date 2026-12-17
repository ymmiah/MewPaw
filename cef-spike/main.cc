// MewPaw CEF spike: windowless render + hooks test. Original code.
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <map>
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
#include <limits.h>
#include <unistd.h>
#endif
#include "include/cef_app.h"
#include "include/cef_browser.h"
#include "include/cef_client.h"
#include "include/cef_display_handler.h"
#include "include/cef_download_handler.h"
#include "include/cef_life_span_handler.h"
#include "include/cef_load_handler.h"
#include "include/cef_permission_handler.h"
#include "include/cef_render_handler.h"
#include "include/cef_request_context.h"
#include "include/cef_request_handler.h"
#include "include/cef_task.h"
#include "include/cef_resource_request_handler.h"
#include "include/wrapper/cef_helpers.h"

static std::string g_url, g_out;
static bool g_tracking_block = true;  // per-site toggle under test
static int g_blocked = 0, g_allowed = 0;
static std::vector<unsigned char> g_frame;
static int g_w = 1280, g_h = 800;
static bool g_painted = false;

static std::string HostOf(const std::string& url) {
  auto p = url.find("://"); if (p == std::string::npos) return "";
  auto s = url.substr(p + 3); auto e = s.find_first_of("/:?");
  return s.substr(0, e);
}

class ResourceHandler : public CefResourceRequestHandler {
 public:
  ReturnValue OnBeforeResourceLoad(CefRefPtr<CefBrowser> browser,
      CefRefPtr<CefFrame> frame, CefRefPtr<CefRequest> request,
      CefRefPtr<CefCallback> callback) override {
    std::string url = request->GetURL().ToString();
    std::string host = HostOf(url);
    // Per-site PawShield toggle: block tracker hosts only when enabled
    // for the top-level site.
    if (g_tracking_block &&
        (host.find("tracker") != std::string::npos ||
         host.find("ads.example") != std::string::npos)) {
      g_blocked++;
      printf("BLOCKED %s\n", url.c_str()); fflush(stdout);
      return RV_CANCEL;
    }
    g_allowed++;
    printf("ALLOWED %s\n", url.c_str()); fflush(stdout);
    return RV_CONTINUE;
  }
  IMPLEMENT_REFCOUNTING(ResourceHandler);
};

class Client : public CefClient, public CefRenderHandler,
               public CefLoadHandler, public CefLifeSpanHandler,
               public CefRequestHandler, public CefDisplayHandler,
               public CefDownloadHandler, public CefPermissionHandler {
 public:
  CefRefPtr<CefRenderHandler> GetRenderHandler() override { return this; }
  CefRefPtr<CefLoadHandler> GetLoadHandler() override { return this; }
  CefRefPtr<CefLifeSpanHandler> GetLifeSpanHandler() override { return this; }
  CefRefPtr<CefRequestHandler> GetRequestHandler() override { return this; }
  CefRefPtr<CefDisplayHandler> GetDisplayHandler() override { return this; }
  CefRefPtr<CefDownloadHandler> GetDownloadHandler() override { return this; }
  CefRefPtr<CefPermissionHandler> GetPermissionHandler() override { return this; }

  void GetViewRect(CefRefPtr<CefBrowser> b, CefRect& rect) override {
    rect = CefRect(0, 0, g_w, g_h);
  }
  void OnPaint(CefRefPtr<CefBrowser> b, PaintElementType type,
               const RectList& dirty, const void* buffer, int w, int h) override {
    if (type != PET_VIEW) return;
    g_frame.assign((const unsigned char*)buffer,
                   (const unsigned char*)buffer + (size_t)w * h * 4);
    g_w = w; g_h = h; g_painted = true;
  }
  CefRefPtr<CefResourceRequestHandler> GetResourceRequestHandler(
      CefRefPtr<CefBrowser> b, CefRefPtr<CefFrame> f,
      CefRefPtr<CefRequest> r, bool is_navigation, bool is_download,
      const CefString& initiator, bool& disable_default) override {
    return new ResourceHandler();
  }
  bool OnConsoleMessage(CefRefPtr<CefBrowser> b, cef_log_severity_t level,
                        const CefString& msg, const CefString& src,
                        int line) override {
    printf("CONSOLE %s\n", msg.ToString().c_str()); fflush(stdout);
    return true;
  }
  bool CanDownload(CefRefPtr<CefBrowser> b, const CefString& url,
                   const CefString& req) override {
    printf("DOWNLOAD_HOOK %s\n", url.ToString().c_str()); fflush(stdout);
    return false;
  }
  bool OnRequestMediaAccessPermission(
      CefRefPtr<CefBrowser> b, CefRefPtr<CefFrame> f,
      const CefString& origin, uint32_t perms,
      CefRefPtr<CefMediaAccessCallback> cb) override {
    printf("PERMISSION_HOOK media %s\n", origin.ToString().c_str());
    fflush(stdout); cb->Continue(0); return true;
  }
  void OnLoadEnd(CefRefPtr<CefBrowser> b, CefRefPtr<CefFrame> f,
                 int status) override {
    if (!f->IsMain()) return;
    printf("LOAD_END status=%d url=%s\n", status,
           f->GetURL().ToString().c_str()); fflush(stdout);
    // Cosmetic filter + JS injection test.
    f->ExecuteJavaScript(
        "var e=document.getElementById('ad-banner');"
        "if(e){e.style.display='none';console.log('COSMETIC_HIDDEN');}"
        "console.log('JS_INJECT_OK title='+document.title);",
        f->GetURL(), 0);
    // CDP test via ExecuteDevToolsMethod (no open port).
    b->GetHost()->ExecuteDevToolsMethod(
        1, "Runtime.evaluate",
        CefDictionaryValue::Create());
    printf("CDP_METHOD_SENT\n"); fflush(stdout);
    struct ShotTask : CefTask {
      CefRefPtr<CefBrowser> br;
      explicit ShotTask(CefRefPtr<CefBrowser> b) : br(b) {}
      void Execute() override {
      if (g_painted && !g_frame.empty()) {
        FILE* fp = fopen(g_out.c_str(), "wb");
        fprintf(fp, "P6\n%d %d\n255\n", g_w, g_h);
        for (size_t i = 0; i + 3 < g_frame.size(); i += 4) {
          fputc(g_frame[i + 2], fp); fputc(g_frame[i + 1], fp);
          fputc(g_frame[i], fp);
        }
        fclose(fp);
        printf("SCREENSHOT_SAVED %s %dx%d blocked=%d allowed=%d\n",
               g_out.c_str(), g_w, g_h, g_blocked, g_allowed);
      } else {
        printf("NO_PAINT blocked=%d allowed=%d\n", g_blocked, g_allowed);
      }
      fflush(stdout);
      br->GetHost()->CloseBrowser(true);
      }
      IMPLEMENT_REFCOUNTING(ShotTask);
    };
    CefPostDelayedTask(TID_UI, new ShotTask(b), 1500);
  }
  void OnBeforeClose(CefRefPtr<CefBrowser> b) override {
    CefQuitMessageLoop();
  }
  IMPLEMENT_REFCOUNTING(Client);
};

class App : public CefApp, public CefBrowserProcessHandler {
 public:
  CefRefPtr<CefBrowserProcessHandler> GetBrowserProcessHandler() override {
    return this;
  }
  void OnContextInitialized() override {
    CefWindowInfo info;
    info.SetAsWindowless(0);
    CefBrowserSettings bs;
    bs.windowless_frame_rate = 30;
    // Separate request context = cookie/storage partitioning primitive.
    CefRequestContextSettings rcs;
    CefString(&rcs.cache_path) = "mewpaw-cef-profile";
    auto ctx = CefRequestContext::CreateContext(rcs, nullptr);
    printf("REQUEST_CONTEXT_CREATED cookie_manager=%d\n",
           ctx->GetCookieManager(nullptr) ? 1 : 0); fflush(stdout);
    CefBrowserHost::CreateBrowser(info, new Client(), g_url, bs, nullptr, ctx);
  }
  IMPLEMENT_REFCOUNTING(App);
};

int main(int argc, char* argv[]) {
#ifdef _WIN32
  CefMainArgs args(GetModuleHandle(nullptr));
#else
  CefMainArgs args(argc, argv);
#endif
  CefRefPtr<App> app(new App());
  int exit_code = CefExecuteProcess(args, app, nullptr);
  if (exit_code >= 0) return exit_code;
  g_url = argc > 1 ? argv[1] : "https://example.com";
  g_out = argc > 2 ? argv[2] : "screenshot.ppm";
  if (const char* t = getenv("PAWSHIELD_TRACKING"))
    g_tracking_block = std::string(t) != "off";
  printf("TRACKING_BLOCK=%d url=%s\n", g_tracking_block, g_url.c_str()); fflush(stdout);
  CefSettings settings;
  settings.no_sandbox = 1;  // sandbox needs setuid helper; spike only
  settings.windowless_rendering_enabled = 1;
  CefString(&settings.root_cache_path) = "mewpaw-cef-root";
#ifndef _WIN32
  char exe[PATH_MAX]; ssize_t n = readlink("/proc/self/exe", exe, sizeof(exe)-1);
  exe[n > 0 ? n : 0] = 0;
  CefString(&settings.browser_subprocess_path) = exe;
#endif
  settings.remote_debugging_port = 0;  // CDP via API, no open port
  if (!CefInitialize(args, settings, app, nullptr)) return 1;
  CefRunMessageLoop();
  CefShutdown();
  return 0;
}
