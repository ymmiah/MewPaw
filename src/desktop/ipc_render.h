// PAW-13 S1 renderer side: content pages talk to the browser only
// through CefProcessMessage. No native send function is left on
// window, and document.title is never used as a command channel.
#pragma once
#include "ipc.h"
#include "shell_url.h"

#include "include/cef_browser.h"
#include "include/cef_frame.h"
#include "include/cef_process_message.h"
#include "include/cef_v8.h"

#include <cstdlib>
#include <map>
#include <string>

namespace mewpaw {
namespace ipc {

inline std::string V8String(CefRefPtr<CefV8Value> v) {
  if (!v) return "";
  if (v->IsString()) return v->GetStringValue().ToString();
  if (v->IsInt()) return std::to_string(v->GetIntValue());
  if (v->IsBool()) return v->GetBoolValue() ? "1" : "0";
  return "";
}

inline void SendToBrowser(CefRefPtr<CefFrame> frame, const std::string& kind,
                          const std::string& payload) {
  if (!frame || !IsKind(kind) || payload.size() > kMaxPayload) return;
  CefRefPtr<CefProcessMessage> msg = CefProcessMessage::Create(kBrowserMessage);
  msg->GetArgumentList()->SetString(0, kind);
  msg->GetArgumentList()->SetString(1, payload);
  frame->SendProcessMessage(PID_BROWSER, msg);
}

inline bool EvalString(CefRefPtr<CefV8Context> ctx, const std::string& js,
                       std::string* out) {
  if (!ctx) return false;
  CefRefPtr<CefV8Value> retval;
  CefRefPtr<CefV8Exception> exc;
  if (!ctx->Eval(js, ctx->GetFrame() ? ctx->GetFrame()->GetURL() : "", 0,
                 retval, exc))
    return false;
  if (out) *out = V8String(retval);
  return true;
}

class ReportHandler : public CefV8Handler {
 public:
  ReportHandler(CefRefPtr<CefFrame> frame, std::string kind)
      : frame_(frame), kind_(std::move(kind)) {}
  bool Execute(const CefString&, CefRefPtr<CefV8Value>,
               const CefV8ValueList& args, CefRefPtr<CefV8Value>&,
               CefString&) override {
    std::string payload = args.empty() ? "" : V8String(args[0]);
    SendToBrowser(frame_, kind_, payload);
    return true;
  }
  IMPLEMENT_REFCOUNTING(ReportHandler);

 private:
  CefRefPtr<CefFrame> frame_;
  std::string kind_;
};

inline CefRefPtr<CefV8Context> FrameContext(CefRefPtr<CefFrame> frame,
                                            CefRefPtr<CefV8Context> hint) {
  if (hint) return hint;
  return frame ? frame->GetV8Context() : nullptr;
}

inline void InstallProtect(CefRefPtr<CefFrame> frame,
                           CefRefPtr<CefV8Context> ctx) {
  ctx = FrameContext(frame, ctx);
  if (!ctx || !frame || !frame->IsMain()) return;
  ctx->Enter();
  std::string ignored;
  EvalString(ctx, ProtectJs(), &ignored);
  // Poll page-side flags from C++ so no command prefix is observable.
  // The flags themselves are not privileged; forging them only repeats
  // the same hover/copy/cookie signals the page already controls.
  ctx->Exit();
}

inline void RunProbe(CefRefPtr<CefFrame> frame, const std::string& kind,
                     const std::string& extra) {
  if (!frame) return;
  CefRefPtr<CefV8Context> ctx = frame->GetV8Context();
  if (!ctx) return;
  ctx->Enter();
  std::string payload;
  if (kind == "GRAB") {
    EvalString(ctx, GrabJs(), &payload);
    SendToBrowser(frame, "GRAB", payload);
  } else if (kind == "SLEEP") {
    EvalString(ctx, SleepJs(), &payload);
    SendToBrowser(frame, "SLEEP", payload);
  } else if (kind == "AGENT") {
    EvalString(ctx, AgentReadJs(), &payload);
    SendToBrowser(frame, "AGENT", payload);
  } else if (kind == "AGENTDOM") {
    EvalString(ctx, AgentDomJs(extra), &payload);
    SendToBrowser(frame, "AGENTDOM", payload);
  } else if (kind == "AGENTCLICK") {
    EvalString(ctx, AgentClickJs(extra), &payload);
    SendToBrowser(frame, "AGENTCLICK", payload);
  } else if (kind == "PASSKEY") {
    // Async: bind a one-shot reporter, run the probe, drop the binding.
    CefRefPtr<CefV8Value> fn = CefV8Value::CreateFunction(
        "r", new ReportHandler(frame, "PASSKEY"));
    CefRefPtr<CefV8Value> global = ctx->GetGlobal();
    const char* slot = "__mp_pk";
    global->SetValue(slot, fn, V8_PROPERTY_ATTRIBUTE_DONTENUM);
    EvalString(ctx,
               PasskeyJs() + ".then(r=>{try{" + slot +
                   "(r)}catch(e){} delete window." + slot + "})",
               &payload);
  } else if (kind == "COLOR") {
    CefRefPtr<CefV8Value> fn = CefV8Value::CreateFunction(
        "r", new ReportHandler(frame, "COLOR"));
    CefRefPtr<CefV8Value> global = ctx->GetGlobal();
    const char* slot = "__mp_color";
    global->SetValue(slot, fn, V8_PROPERTY_ATTRIBUTE_DONTENUM);
    EvalString(ctx,
               ColorJs() + ".then(r=>{try{" + slot +
                   "(r)}catch(e){} delete window." + slot + "})",
               &payload);
  } else if (kind == "VIDEOON") {
    EvalString(ctx, VideoDetectJs(), &payload);
    if (!payload.empty()) SendToBrowser(frame, "VIDEO", payload);
    std::string dl;
    EvalString(ctx, "window.__mewpawVideoDl||''", &dl);
    if (!dl.empty()) SendToBrowser(frame, "VIDEODL", dl);
  } else if (kind == "VIDEO") {
    std::string dl;
    EvalString(ctx, "window.__mewpawVideoDl||''", &dl);
    if (!dl.empty()) SendToBrowser(frame, "VIDEODL", dl);
  } else if (kind == "PROTECT") {
    EvalString(ctx, ProtectJs(), &payload);
    std::string link, clip;
    EvalString(ctx, "window.__mpLink||''", &link);
    EvalString(ctx, "window.__mpClip||''", &clip);
    if (!link.empty()) SendToBrowser(frame, "LINK", link);
    if (clip == "1") {
      SendToBrowser(frame, "CLIP", "1");
      std::string ignored;
      EvalString(ctx, "window.__mpClip=''", &ignored);
    }
  } else if (kind == "COOKIE") {
    EvalString(ctx, CookieRejectJs(), &payload);
    if (payload == "1") SendToBrowser(frame, "COOKIE", "1");
    EvalString(ctx,
               "setTimeout(()=>{},0);", &payload);
  } else if (kind == "SHRED") {
    EvalString(ctx, extra, &payload);
    SendToBrowser(frame, "SHRED", payload);
  } else if (kind == "EXTSHIM") {
    CefRefPtr<CefV8Value> fn = CefV8Value::CreateFunction(
        "r", new ReportHandler(frame, "EXT"));
    CefRefPtr<CefV8Value> global = ctx->GetGlobal();
    const char* slot = "__mp_ext";
    global->SetValue(slot, fn, V8_PROPERTY_ATTRIBUTE_DONTENUM);
    std::string js = extra;
    // The shim closure captures the native function; remove the
    // window slot immediately so page scripts never see a callable
    // reporter. Async storage writes use the captured reference.
    EvalString(ctx, js, &payload);
    global->DeleteValue(slot);
  }
  ctx->Exit();
}

inline bool HandleRendererCommand(CefRefPtr<CefFrame> frame,
                                  CefRefPtr<CefProcessMessage> message) {
  if (!message || message->GetName() != kRendererMessage) return false;
  std::string kind = message->GetArgumentList()->GetString(0).ToString();
  std::string extra = message->GetArgumentList()->GetString(1).ToString();
  RunProbe(frame, kind, extra);
  return true;
}

inline bool RendererIsShellUrl(const std::string& url) {
  const char* ui = getenv("MEWPAW_UI_PATH");
  if (ui && *ui && shell::IsExactShellUrl(url, ui)) return true;
  const char* settings = getenv("MEWPAW_SETTINGS_PATH");
  if (settings && *settings && shell::IsExactSettingsUrl(url, settings))
    return true;
  return false;
}

// PAW-16: the exact bundled settings.html also gets the isolated IPC
// bridge (cefQuery). Suffix/traversal lookalikes never do.
inline bool RendererIsSettingsUrl(const std::string& url) {
  const char* st = getenv("MEWPAW_SETTINGS_PATH");
  if (st && *st) return shell::IsExactSettingsUrl(url, st);
  return false;
}

}  // namespace ipc
}  // namespace mewpaw
