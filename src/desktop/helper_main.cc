// macOS helper-app entry point. Renderer/GPU/utility processes run
// from signed helper bundles inside MewPaw.app/Contents/Frameworks so
// the OS sandbox can confine them. The renderer side mirrors main.cc:
// only the exact bundled shell page (ui.html) gets the cefQuery bridge;
// content pages never do. Internal commands use CefProcessMessage IPC.
#include <cstdlib>
#include <string>
#include "include/cef_app.h"
#include "include/cef_browser.h"
#include "include/cef_frame.h"
#include "include/cef_process_message.h"
#include "include/cef_render_process_handler.h"
#include "include/cef_v8.h"
#include "include/wrapper/cef_helpers.h"
#include "include/wrapper/cef_message_router.h"
#include "include/cef_command_line.h"
#include "fingerprint.h"
#include "ipc_render.h"

class HelperApp : public CefApp, public CefRenderProcessHandler {
 public:
  CefRefPtr<CefRenderProcessHandler> GetRenderProcessHandler() override {
    return this;
  }
  void OnWebKitInitialized() override {
    CefMessageRouterConfig config;
    router_ = CefMessageRouterRendererSide::Create(config);
  }
  void OnContextCreated(CefRefPtr<CefBrowser> browser,
                        CefRefPtr<CefFrame> frame,
                        CefRefPtr<CefV8Context> context) override {
    if (mewpaw::ipc::RendererIsShellUrl(frame->GetURL().ToString()) ||
        mewpaw::ipc::RendererIsSettingsUrl(frame->GetURL().ToString())) {
      router_->OnContextCreated(browser, frame, context);
      return;
    }
    mewpaw::ipc::InstallProtect(frame, context);
    if (!fp_init_) {
      fp_init_ = true;
      if (const char* env = getenv("MEWPAW_FP"))
        mewpaw::FpLoadSwitch(env, &fp_, &salt_);
    }
    std::string host = mewpaw::FpHostOf(frame->GetURL().ToString());
    std::string js = mewpaw::FpInjectJs(
        fp_.For(host), mewpaw::FpSeed(host, salt_));
    if (!js.empty()) frame->ExecuteJavaScript(js, frame->GetURL(), 0);
  }
  void OnContextReleased(CefRefPtr<CefBrowser> browser,
                         CefRefPtr<CefFrame> frame,
                         CefRefPtr<CefV8Context> context) override {
    router_->OnContextReleased(browser, frame, context);
  }
  bool OnProcessMessageReceived(CefRefPtr<CefBrowser> browser,
      CefRefPtr<CefFrame> frame, CefProcessId source,
      CefRefPtr<CefProcessMessage> message) override {
    if (message->GetName() == "mewpaw-fp") {
      fp_init_ = true;
      mewpaw::FpLoadSwitch(
          message->GetArgumentList()->GetString(0).ToString(),
          &fp_, &salt_);
      return true;
    }
    if (mewpaw::ipc::HandleRendererCommand(frame, message)) return true;
    return router_->OnProcessMessageReceived(browser, frame, source,
                                              message);
  }
  IMPLEMENT_REFCOUNTING(HelperApp);
 private:
  CefRefPtr<CefMessageRouterRendererSide> router_;
  mewpaw::FpStore fp_;
  uint32_t salt_ = 0;
  bool fp_init_ = false;
};

int main(int argc, char* argv[]) {
  CefMainArgs main_args(argc, argv);
  CefRefPtr<HelperApp> app(new HelperApp());
  return CefExecuteProcess(main_args, app, nullptr);
}
