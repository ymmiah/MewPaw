// macOS helper-app entry point. Renderer/GPU/utility processes run
// from signed helper bundles inside MewPaw.app/Contents/Frameworks so
// the OS sandbox can confine them. The renderer side mirrors main.cc:
// only the branded shell page (ui.html) gets the cefQuery bridge;
// content pages never do.
#include <string>
#include "include/cef_app.h"
#include "include/cef_browser.h"
#include "include/cef_frame.h"
#include "include/cef_process_message.h"
#include "include/cef_render_process_handler.h"
#include "include/cef_v8.h"
#include "include/wrapper/cef_helpers.h"
#include "include/wrapper/cef_message_router.h"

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
    std::string u = frame->GetURL().ToString();
    std::string path = u.rfind("file://",0)==0 ? u.substr(7) : "";
    auto q = path.find('?'); if (q!=std::string::npos) path=path.substr(0,q);
    if (path.size()>=8 && path.compare(path.size()-8,8,"/ui.html")==0)
      router_->OnContextCreated(browser, frame, context);
  }
  void OnContextReleased(CefRefPtr<CefBrowser> browser,
                         CefRefPtr<CefFrame> frame,
                         CefRefPtr<CefV8Context> context) override {
    router_->OnContextReleased(browser, frame, context);
  }
  bool OnProcessMessageReceived(CefRefPtr<CefBrowser> browser,
      CefRefPtr<CefFrame> frame, CefProcessId source,
      CefRefPtr<CefProcessMessage> message) override {
    return router_->OnProcessMessageReceived(browser, frame, source,
                                              message);
  }
  IMPLEMENT_REFCOUNTING(HelperApp);
 private:
  CefRefPtr<CefMessageRouterRendererSide> router_;
};

int main(int argc, char* argv[]) {
  CefMainArgs main_args(argc, argv);
  CefRefPtr<HelperApp> app(new HelperApp());
  return CefExecuteProcess(main_args, app, nullptr);
}
