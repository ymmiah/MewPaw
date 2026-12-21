// PAW-13 S1: isolated browser <-> renderer IPC helpers.
// Internal commands never travel through document.title. Page scripts
// cannot observe or forge CefProcessMessage traffic.
#pragma once
#include <set>
#include <string>

namespace mewpaw {
namespace ipc {

inline constexpr const char* kBrowserMessage = "mewpaw-ipc";
inline constexpr const char* kRendererMessage = "mewpaw-cmd";
inline constexpr size_t kMaxPayload = 256 * 1024;

inline bool IsKind(const std::string& kind) {
  static const std::set<std::string> kKinds = {
      "SLEEP", "GRAB",     "VIDEO",     "VIDEODL", "LINK",
      "CLIP",  "COOKIE",   "PASSKEY",   "AGENT",   "AGENTDOM",
      "AGENTCLICK", "COLOR", "SHRED",   "EXT"};
  return kKinds.count(kind) > 0;
}

inline bool IsProbeKind(const std::string& kind) {
  static const std::set<std::string> kProbe = {
      "SLEEP", "GRAB", "VIDEO", "PASSKEY", "AGENT", "AGENTDOM",
      "AGENTCLICK", "COLOR", "SHRED", "EXTSHIM", "PROTECT", "VIDEOON"};
  return kProbe.count(kind) > 0;
}

inline bool PayloadAllowed(const std::string& kind, const std::string& payload) {
  if (!IsKind(kind)) return false;
  if (payload.size() > kMaxPayload) return false;
  return true;
}

// Title-channel leftovers and forged MEWPAW_* titles must never run
// internal commands. The fingerprint test page keeps its own prefix
// (Phase 3 / S8) and is excluded here.
inline bool IsLegacyTitleCommand(const std::string& title) {
  if (title.rfind("MEWPAW_FP_SCORE:", 0) == 0) return false;
  if (title.rfind("MEWPAW_", 0) == 0) return true;
  return false;
}

struct Sender {
  bool from_renderer = false;
  bool main_frame = false;
  bool shell_browser = false;
  bool agent_browser = false;
};

inline bool AcceptContentIpc(const Sender& s, const std::string& kind,
                             const std::string& payload) {
  if (!s.from_renderer || !s.main_frame) return false;
  if (s.shell_browser) return false;
  if (!PayloadAllowed(kind, payload)) return false;
  if ((kind == "AGENT" || kind == "AGENTDOM" || kind == "AGENTCLICK") &&
      !s.agent_browser)
    return false;
  if ((kind == "VIDEO" || kind == "VIDEODL" || kind == "EXT") &&
      s.agent_browser)
    return false;
  return true;
}

// Probe scripts return a string payload; they never touch document.title.
inline std::string GrabJs() {
  return "(function(){try{var h=document.documentElement.innerHTML"
         ".toLowerCase();if(h.indexOf('widevine')>=0||"
         "h.indexOf('fairplay')>=0||h.indexOf('contentprotection')>=0)"
         "return 'PROTECTED';"
         "var out=[];var seen={};"
         "document.querySelectorAll('a[href],source[src],video[src],"
         "audio[src]').forEach(function(el){var u=el.href||el.src;"
         "if(u&&!seen[u]){seen[u]=1;out.push(u)}});"
         "return encodeURIComponent(out.join('\\n'));}catch(e){return '';}})()";
}

inline std::string SleepJs() {
  return "(()=>{const a=[...document.querySelectorAll('video,audio')]"
         ".some(v=>!v.paused&&!v.ended);"
         "const f=[];document.querySelectorAll('input,textarea,select')"
         ".forEach((e,i)=>{if(e.type!=='password'&&e.value)f.push([i,e.value])});"
         "return encodeURIComponent(JSON.stringify("
         "{x:scrollX,y:scrollY,audio:a?1:0,f:f}));})()";
}

inline std::string AgentReadJs() {
  return "(function(){var els=[];"
         "document.querySelectorAll('a,button,input,select,textarea,[role=button]')"
         ".forEach(function(e,i){if(i>60)return;"
         "var r=e.getBoundingClientRect();"
         "els.push({tag:e.tagName.toLowerCase(),type:e.type||'',"
         "label:(e.innerText||e.getAttribute('aria-label')||e.placeholder||'')"
         ".trim().slice(0,80),id:e.id||'',"
         "visible:r.width>0&&r.height>0})});"
         "var hidden=[];document.querySelectorAll('*').forEach(function(e){"
         "var cs=getComputedStyle(e);"
         "if((cs.display==='none'||cs.visibility==='hidden'||cs.opacity==='0')"
         "&&e.children.length===0&&e.textContent.trim())"
         "hidden.push(e.textContent.trim().slice(0,200))});"
         "var out={title:document.title,url:location.href,"
         "text:(document.body?document.body.innerText:'').slice(0,4000),"
         "elements:els,hidden:hidden.slice(0,10)};"
         "return encodeURIComponent(JSON.stringify(out));})()";
}

inline std::string AgentDomJs(const std::string& target_literal) {
  return "(function(){var s=" + target_literal + ";"
         "var e=document.querySelector(s);"
         "if(!e){var all=document.querySelectorAll("
         "'a,button,[role=button],input,select,textarea');"
         "for(var i=0;i<all.length;i++)if(((all[i].innerText||all[i].value||'')+'')"
         ".toLowerCase().indexOf(s.toLowerCase())>=0){e=all[i];break}}"
         "var o=e?{found:true,tag:e.tagName.toLowerCase(),type:e.type||'',"
         "label:((e.innerText||e.value||e.getAttribute('aria-label')||"
         "e.placeholder||'')+'').trim().slice(0,120),"
         "form:e.form?(e.form.action||''):'' ,"
         "ac:e.getAttribute('autocomplete')||''}:{found:false};"
         "return encodeURIComponent(JSON.stringify(o));})()";
}

inline std::string AgentClickJs(const std::string& target_literal) {
  return "(function(){var s=" + target_literal + ";"
         "var e=document.querySelector(s);"
         "if(!e){var all=document.querySelectorAll('a,button,[role=button]');"
         "for(var i=0;i<all.length;i++)if((all[i].innerText||'')"
         ".toLowerCase().indexOf(s.toLowerCase())>=0){e=all[i];break}}"
         "if(e){e.scrollIntoView();e.click();return 'ok'}"
         "return 'not-found'})()";
}

inline std::string PasskeyJs() {
  return "(async()=>{let r={webauthn:!!window.PublicKeyCredential};"
         "try{r.platform=await PublicKeyCredential."
         "isUserVerifyingPlatformAuthenticatorAvailable()}catch(e){r.platform=false}"
         "try{r.conditional=await PublicKeyCredential."
         "isConditionalMediationAvailable()}catch(e){r.conditional=false}"
         "try{if(PublicKeyCredential.getClientCapabilities)"
         "r.caps=await PublicKeyCredential.getClientCapabilities()}catch(e){}"
         "return JSON.stringify(r)})()";
}

inline std::string ColorJs() {
  return "(async()=>{try{if(window.EyeDropper){const r=await new EyeDropper().open();"
         "return r.sRGBHex;}}catch(e){}"
         "return await new Promise(res=>{const h=e=>{e.preventDefault();"
         "const cs=getComputedStyle(e.target);"
         "removeEventListener('click',h,true);"
         "res(cs.backgroundColor+' / text '+cs.color)};"
         "addEventListener('click',h,true);});})()";
}

inline std::string VideoDetectJs() {
  return "(()=>{if(window.__mewpawVideo)return '';window.__mewpawVideo=1;"
         "let prot=false;let last='';"
         "document.addEventListener('encrypted',()=>{prot=true;},true);"
         "const report=()=>{let urls=[];"
         "document.querySelectorAll('video,video source').forEach(v=>{"
         "const u=v.currentSrc||v.src;if(u&&!u.startsWith('blob:'))urls.push(u);"
         "if(v.mediaKeys)prot=true});"
         "try{performance.getEntriesByType('resource').forEach(r=>{"
         "if(/\\.(m3u8|mpd)(\\?|$)/i.test(r.name))urls.push(r.name)})}catch(e){}"
         "const u=urls.find(x=>/\\.(m3u8|mpd)(\\?|$)/i.test(x))||urls[0];"
         "if(!u)return '';"
         "last=(prot?'1':'0')+'|'+encodeURIComponent(u);"
         "if(!document.getElementById('mewpaw-dl')){"
         "const b=document.createElement('button');b.id='mewpaw-dl';"
         "b.textContent='\\u2B07 Download video';"
         "b.style.cssText='position:fixed;right:18px;bottom:18px;z-index:2147483647;"
         "background:#8B5CF6;color:#fff;border:0;border-radius:999px;"
         "padding:11px 18px;font:700 14px system-ui;cursor:pointer;"
         "box-shadow:0 10px 30px rgba(0,0,0,.4)';"
         "b.onclick=()=>{window.__mewpawVideoDl=encodeURIComponent(u)};"
         "document.body.appendChild(b)}"
         "return last};"
         "report();setTimeout(report,800);setTimeout(report,2500);"
         "return report();})()";
}

inline std::string ProtectJs() {
  return "(()=>{if(window.__mpPro)return '0';window.__mpPro=1;"
         "window.__mpLink='';window.__mpClip='';window.__mpCookie='';"
         "document.addEventListener('mouseover',e=>{const a=e.target.closest&&"
         "e.target.closest('a[href]');"
         "window.__mpLink=encodeURIComponent(a?a.href:'')},true);"
         "document.addEventListener('copy',e=>{const sel=String(getSelection()||'');"
         "const dt=e.clipboardData;"
         "if(dt){const got=dt.getData('text/plain');"
         "if(sel&&got&&sel!==got)window.__mpClip='1'}},true);"
         "return '1'})()";
}

inline std::string CookieRejectJs() {
  return "(()=>{const els=[...document.querySelectorAll('button,a,[role=button]')];"
         "const pats=['reject all','decline all','only necessary','necessary only',"
         "'essential only','only essential','refuse all','deny all',"
         "'reject cookies','reject optional'];"
         "for(const el of els){const t=(el.innerText||el.textContent||'')"
         ".trim().toLowerCase();"
         "if(pats.some(p=>t.includes(p))||t==='reject'||t==='decline'){"
         "el.click();return '1'}}return ''})()";
}

}  // namespace ipc
}  // namespace mewpaw
