// PawShield fingerprint levels (pure logic + injection script).
//
// Research summary (docs/FINGERPRINT.md): true farbling (per-site
// randomised values inside the engine) and true uniformity (every
// user identical) both need Chromium engine patches / a fork. CEF
// does not expose them. What MewPaw can do today, honestly:
//   Standard - reduced UA + client-hints stripping at network level.
//   Strong   - per-site deterministic noise (canvas/WebGL/audio),
//              generic GPU strings, font/language/hardware bucketing,
//              battery/sensor/gamepad off, timer coarsening,
//              WebRTC host-candidate stripping.
//   Maximum  - Strong + readback blocking, letterboxed window/screen,
//              UTC timezone reporting, WebRTC off, click-to-play
//              media, optional JavaScript-off per site.
// Injected JS is detectable by a determined site (patched functions
// can be probed). That limit is stated in the UI and docs; the
// defence is reduction + per-site unlinkability, not invisibility.
#pragma once
#include <cctype>
#include <cstdint>
#include <cstdlib>
#include <map>
#include <string>
#include <vector>

namespace mewpaw {

enum class FpLevel { Standard, Strong, Maximum };

inline std::string FpLevelName(FpLevel l) {
  return l == FpLevel::Maximum ? "maximum"
       : l == FpLevel::Strong  ? "strong" : "standard";
}
inline bool FpParseLevel(const std::string& s, FpLevel* out) {
  if (s == "standard") { *out = FpLevel::Standard; return true; }
  if (s == "strong")   { *out = FpLevel::Strong;   return true; }
  if (s == "maximum")  { *out = FpLevel::Maximum;  return true; }
  return false;
}

// Per-site level store: site entry wins, subdomains inherit parent.
struct FpStore {
  FpLevel global = FpLevel::Standard;
  std::map<std::string, FpLevel> sites;
  std::map<std::string, bool> js_off;  // per-site JavaScript off
  FpLevel For(const std::string& host) const {
    auto it = sites.find(host);
    if (it != sites.end()) return it->second;
    std::string h = host;
    size_t dot;
    while ((dot = h.find('.')) != std::string::npos) {
      h = h.substr(dot + 1);
      if (h.find('.') == std::string::npos) break;
      it = sites.find(h);
      if (it != sites.end()) return it->second;
    }
    return global;
  }
  bool JsOffFor(const std::string& host) const {
    auto it = js_off.find(host);
    return it != js_off.end() && it->second;
  }
  // "host:level,host2:level" for settings persistence. Hosts are
  // validated by the caller (no commas/colons beyond the separator).
  std::string SerialiseSites() const {
    std::string out;
    for (auto& [h, l] : sites) {
      if (!out.empty()) out += ",";
      out += h + ":" + FpLevelName(l);
    }
    return out;
  }
  void LoadSites(const std::string& s) {
    sites.clear();
    size_t p = 0;
    while (p < s.size()) {
      size_t c = s.find(',', p);
      std::string item = s.substr(p, c == std::string::npos
                                         ? std::string::npos : c - p);
      size_t colon = item.rfind(':');
      FpLevel l;
      if (colon != std::string::npos && colon > 0 &&
          FpParseLevel(item.substr(colon + 1), &l))
        sites[item.substr(0, colon)] = l;
      if (c == std::string::npos) break;
      p = c + 1;
    }
  }
  std::string SerialiseJsOff() const {
    std::string out;
    for (auto& [h, off] : js_off) if (off) {
      if (!out.empty()) out += ",";
      out += h;
    }
    return out;
  }
  void LoadJsOff(const std::string& s) {
    js_off.clear();
    size_t p = 0;
    while (p < s.size()) {
      size_t c = s.find(',', p);
      std::string h = s.substr(p, c == std::string::npos
                                      ? std::string::npos : c - p);
      if (!h.empty()) js_off[h] = true;
      if (c == std::string::npos) break;
      p = c + 1;
    }
  }
};

// Deterministic per-site seed: same site + same session salt gives
// the same noise (so a site sees a stable value), different sites
// get unlinkable values. Salt rotates per launch.
inline uint32_t FpSeed(const std::string& host, uint32_t salt) {
  uint32_t h = 2166136261u ^ salt;
  for (char c : host) { h ^= (uint8_t)c; h *= 16777619u; }
  h ^= h >> 16; h *= 2246822519u; h ^= h >> 13;
  return h ? h : 1;
}

inline int FpBucketCores(int n) { return n <= 2 ? 2 : n <= 4 ? 4 : n <= 8 ? 8 : 16; }
inline void FpLetterbox(int w, int h, int* ow, int* oh) {
  *ow = w < 200 ? 200 : (w / 200) * 200;
  *oh = h < 100 ? 100 : (h / 100) * 100;
}

// Reduced user agent: no device model, no exact OS build.
inline const char* FpReducedUa() {
  return "Mozilla/5.0 (X11; Linux x86_64) AppleWebKit/537.36 "
         "MewPaw/0.1 Safari/537.36";
}
// Client-hint headers stripped at network level in Strong/Maximum
// (Standard strips the high-entropy ones only).
inline bool FpStripHeader(const std::string& lower_name, FpLevel l) {
  static const char* kHigh[] = {
      "sec-ch-ua-model", "sec-ch-ua-platform-version",
      "sec-ch-ua-full-version-list", "sec-ch-ua-arch",
      "sec-ch-ua-bitness", "sec-ch-ua-wow64", "device-memory",
      "downlink", "ect", "rtt", "save-data"};
  for (auto* h : kHigh) if (lower_name == h) return true;
  if (l == FpLevel::Standard) return false;
  return lower_name.rfind("sec-ch-", 0) == 0;
}

// Measured-signal scoring for the fingerprint test page. Points are
// deductions for identifying values; the page measures real values
// in the browser and this logic is mirrored in the test page JS.
struct FpSignals {
  std::string ua, language, timezone, canvas_hash, gpu;
  int languages = 0, screen_w = 0, screen_h = 0, cores = 0;
  double memory_gb = 0, dpr = 1;
  bool battery = false, webrtc_host = false;
};
inline int FpScore(const FpSignals& s) {
  int d = 0;
  if (s.ua.size() > 60) d += 5; else if (!s.ua.empty()) d += 2;
  if (s.languages > 1) d += 4; else if (s.languages == 1) d += 1;
  if (s.screen_w && (s.screen_w % 200 || s.screen_h % 100)) d += 6;
  else if (s.screen_w) d += 2;
  if (s.cores > 8 || (s.cores && s.cores != 2 && s.cores != 4 &&
                      s.cores != 8 && s.cores != 16)) d += 4;
  else if (s.cores) d += 1;
  if (s.memory_gb > 8) d += 4; else if (s.memory_gb) d += 1;
  if (!s.timezone.empty() && s.timezone != "UTC") d += 5;
  if (!s.canvas_hash.empty()) d += 8;
  if (!s.gpu.empty() && s.gpu.find("Generic") == std::string::npos) d += 6;
  if (s.dpr != 1.0) d += 2;
  if (s.battery) d += 3;
  if (s.webrtc_host) d += 6;
  int score = 100 - d;
  return score < 0 ? 0 : score;
}

// Injection script for a level. Empty for Standard (network-level
// reduction only). `seed` is the per-site FpSeed value.
inline std::string FpInjectJs(FpLevel level, uint32_t seed) {
  if (level == FpLevel::Standard) {
    // Standard still sends Global Privacy Control and hides
    // high-entropy client hints from the JS API (live leak test
    // 2026-12-18: uaData exposed engine version + platform).
    return "(()=>{if(window.__mewpawFp)return;window.__mewpawFp='standard';"
      "const def=(o,k,v)=>{try{Object.defineProperty(o,k,{get:()=>v,configurable:true})}catch(e){}};"
      "def(navigator,'globalPrivacyControl',true);def(navigator,'doNotTrack','1');"
      "try{def(navigator,'userAgentData',{brands:[{brand:'MewPaw',version:'0'}],"
      "mobile:false,platform:'',getHighEntropyValues:()=>Promise.resolve({"
      "brands:[{brand:'MewPaw',version:'0'}],mobile:false,platform:'',"
      "architecture:'',bitness:'',model:'',platformVersion:'',uaFullVersion:'0'})})}catch(e){}})();";
  }
  bool max = level == FpLevel::Maximum;
  std::string js = "(()=>{if(window.__mewpawFp)return;window.__mewpawFp='";
  js += FpLevelName(level);
  js += "';const MAX=";
  js += max ? "true" : "false";
  js += ";let S=" + std::to_string(seed) + ">>>0;"
    "const rnd=()=>{S^=S<<13;S^=S>>>17;S^=S<<5;S>>>=0;return S/4294967296};"
    "const def=(o,k,v)=>{try{Object.defineProperty(o,k,{get:()=>v,configurable:true})}catch(e){}};"
    // Language trim + UA reduction + hardware buckets.
    "const lang=(navigator.language||'en').split('-')[0];"
    "def(navigator,'language',lang);def(navigator,'languages',[lang]);"
    "def(navigator,'userAgent','" + std::string(FpReducedUa()) + "');"
    "def(navigator,'platform','');def(navigator,'vendor','');"
    "def(navigator,'hardwareConcurrency',4);"
    "def(navigator,'deviceMemory',MAX?undefined:4);"
    "def(navigator,'maxTouchPoints',0);"
    "def(navigator,'globalPrivacyControl',true);def(navigator,'doNotTrack','1');"
    // Network/memory/quota/keyboard leaks (live leak test).
    "def(navigator,'connection',undefined);"
    "try{Object.defineProperty(performance,'memory',{get:()=>undefined,configurable:true})}catch(e){}"
    "try{if(navigator.storage)navigator.storage.estimate=()=>Promise.resolve({quota:2147483648,usage:0,usageDetails:{}})}catch(e){}"
    "try{if(navigator.keyboard)navigator.keyboard.getLayoutMap=()=>Promise.resolve(new Map())}catch(e){}"
    "try{const _ro2=Intl.DateTimeFormat.prototype.resolvedOptions;"
    "Intl.DateTimeFormat.prototype.resolvedOptions=function(){const o=_ro2.call(this);"
    "o.locale=lang;if(MAX)o.timeZone='UTC';return o}}catch(e){}"
    "try{def(navigator,'userAgentData',{brands:[{brand:'MewPaw',version:'0'}],"
    "mobile:false,platform:'',getHighEntropyValues:()=>Promise.resolve({"
    "brands:[{brand:'MewPaw',version:'0'}],mobile:false,platform:'',"
    "architecture:'',bitness:'',model:'',platformVersion:'',uaFullVersion:'0'})})}catch(e){}"
    // Battery / sensors / gamepads off.
    "try{delete Navigator.prototype.getBattery}catch(e){}"
    "def(navigator,'getBattery',undefined);"
    "def(navigator,'getGamepads',()=>[]);"
    "for(const k of['DeviceOrientationEvent','DeviceMotionEvent',"
    "'AmbientLightSensor','Accelerometer','Gyroscope','Magnetometer'])"
    "{try{delete window[k]}catch(e){}"
    "try{Object.defineProperty(window,k,{value:undefined,configurable:true})}catch(e){}}"
    // Timer coarsening.
    "const _now=performance.now.bind(performance);"
    "performance.now=()=>Math.round(_now()/(MAX?5:1))*(MAX?5:1);"
    "if(MAX){const _dn=Date.now;Date.now=()=>Math.round(_dn()/10)*10;}"
    // Font cap: only common/generic families report as present.
    "const FONTS=new Set(['arial','helvetica','times new roman','times',"
    "'courier new','courier','verdana','georgia','serif','sans-serif',"
    "'monospace','system-ui','-apple-system','segoe ui','roboto',"
    "'noto sans','dejavu sans','liberation sans','liberation serif']);"
    "try{const _check=document.fonts.check.bind(document.fonts);"
    "document.fonts.check=(f,t)=>{const m=/\"([^\"]+)\"|'([^']+)'|([A-Za-z][A-Za-z ]*)$/.exec(f||'');"
    "const fam=((m&&(m[1]||m[2]||m[3]))||'').trim().toLowerCase();"
    "return FONTS.has(fam)?_check(f,t):false}}catch(e){}"
    // Canvas: deterministic per-site noise (Strong) / blank (Maximum).
    "const noiseCanvas=(src)=>{const c=document.createElement('canvas');"
    "c.width=src.width;c.height=src.height;const x=c.getContext('2d');"
    "if(MAX)return c;"  // blank: live test showed real hash before
    "x.drawImage(src,0,0);{const n=Math.max(1,(c.width*c.height/5000)|0);"
    "for(let i=0;i<n;i++){x.fillStyle='rgba('+(rnd()*255|0)+','+(rnd()*255|0)+','+(rnd()*255|0)+',0.004)';"
    "x.fillRect(rnd()*c.width|0,rnd()*c.height|0,1,1)}}return c};"
    "const _tdu=HTMLCanvasElement.prototype.toDataURL;"
    "HTMLCanvasElement.prototype.toDataURL=function(...a){"
    "return _tdu.apply(noiseCanvas(this),a)};"
    "const _tb=HTMLCanvasElement.prototype.toBlob;"
    "HTMLCanvasElement.prototype.toBlob=function(cb,...a){"
    "return _tb.call(noiseCanvas(this),cb,...a)};"
    "const _gid=CanvasRenderingContext2D.prototype.getImageData;"
    "CanvasRenderingContext2D.prototype.getImageData=function(...a){"
    "const d=_gid.apply(this,a);if(MAX){d.data.fill(0);return d}"
    "for(let i=0;i<d.data.length;i+=997)d.data[i]^=1;return d};"
    // WebGL: generic GPU strings; readback noise/block.
    "for(const P of[window.WebGLRenderingContext,window.WebGL2RenderingContext]){"
    "if(!P)continue;const _gp=P.prototype.getParameter;"
    "P.prototype.getParameter=function(p){"
    "if(p===37445)return 'MewPaw';if(p===37446)return 'Generic GPU';"
    "if(p===7936)return 'MewPaw';if(p===7937)return 'Generic GPU';"
    "return _gp.call(this,p)};"
    "const _rp=P.prototype.readPixels;"
    "P.prototype.readPixels=function(...a){_rp.apply(this,a);"
    "const px=a[6];if(px&&px.length){if(MAX)px.fill(0);"
    "else for(let i=0;i<px.length;i+=997)px[i]^=1}}}"
    // Audio: tiny deterministic noise on analyser/buffer readback.
    "try{const _gffd=AnalyserNode.prototype.getFloatFrequencyData;"
    "AnalyserNode.prototype.getFloatFrequencyData=function(a){_gffd.call(this,a);"
    "for(let i=0;i<a.length;i+=17)a[i]+= (rnd()-0.5)*(MAX?0.01:0.0001)};"
    "const _gcd=AudioBuffer.prototype.getChannelData;"
    "AudioBuffer.prototype.getChannelData=function(ch){const d=_gcd.call(this,ch);"
    "if(MAX)return new Float32Array(d.length);"
    "const c=new Float32Array(d);for(let i=0;i<c.length;i+=997)c[i]+=(rnd()-0.5)*0.0001;return c}}catch(e){}"
    // WebRTC: Strong strips host candidates, Maximum disables.
    "if(window.RTCPeerConnection){if(MAX){"
    "Object.defineProperty(window,'RTCPeerConnection',{value:function(){"
    "throw new DOMException('WebRTC disabled by PawShield Maximum','NotAllowedError')},configurable:true});"
    "}else{const _RTC=window.RTCPeerConnection;"
    "const strip=(h)=>typeof h==='function'?function(e){"
    "if(e&&e.candidate&&/ typ (host|srflx|prflx)/.test(e.candidate.candidate||''))return;h.call(this,e)}:h;"
    "window.RTCPeerConnection=function(...a){const pc=new _RTC(...a);"
    "let _h=null;Object.defineProperty(pc,'onicecandidate',{"
    "get:()=>_h,set:(h)=>{_h=strip(h);pc.addEventListener('icecandidate',_h)},configurable:true});"
    "const _ael=pc.addEventListener.bind(pc);"
    "pc.addEventListener=(t,h,...r)=>_ael(t,t==='icecandidate'?strip(h):h,...r);"
    "return pc};window.RTCPeerConnection.prototype=_RTC.prototype}}";
  if (max) {
    js +=
    // Letterboxing + DPR + UTC (labelled breakage in UI).
    "const lb=(w,g)=>Math.max(g,Math.floor(w/g)*g);"
    // Live getters from originals: capturing at context creation
    // measured 200x100 (window not sized yet) in live leak test.
    "const _iw=Object.getOwnPropertyDescriptor(window,'innerWidth')||"
    "Object.getOwnPropertyDescriptor(Object.getPrototypeOf(window),'innerWidth');"
    "const _ih=Object.getOwnPropertyDescriptor(window,'innerHeight')||"
    "Object.getOwnPropertyDescriptor(Object.getPrototypeOf(window),'innerHeight');"
    "const rawW=()=>{try{return _iw&&_iw.get?_iw.get.call(window):972}catch(e){return 972}};"
    "const rawH=()=>{try{return _ih&&_ih.get?_ih.get.call(window):736}catch(e){return 736}};"
    "try{Object.defineProperty(window,'innerWidth',{get:()=>lb(rawW(),200),configurable:true})}catch(e){}"
    "try{Object.defineProperty(window,'innerHeight',{get:()=>lb(rawH(),100),configurable:true})}catch(e){}"
    "try{Object.defineProperty(window,'outerWidth',{get:()=>lb(rawW(),200),configurable:true})}catch(e){}"
    "try{Object.defineProperty(window,'outerHeight',{get:()=>lb(rawH(),100),configurable:true})}catch(e){}"
    "def(window,'screenX',0);def(window,'screenY',0);"
    "try{if(window.visualViewport){"
    "Object.defineProperty(visualViewport,'width',{get:()=>lb(rawW(),200),configurable:true});"
    "Object.defineProperty(visualViewport,'height',{get:()=>lb(rawH(),100),configurable:true});"
    "Object.defineProperty(visualViewport,'scale',{get:()=>1,configurable:true})}}catch(e){}"
    "try{speechSynthesis.getVoices=()=>[]}catch(e){}"
    "def(navigator,'gpu',undefined);"
    "for(const k of['usb','serial','hid','bluetooth'])def(navigator,k,undefined);"
    "try{const _gbr=Element.prototype.getBoundingClientRect;"
    "Element.prototype.getBoundingClientRect=function(){const r=_gbr.call(this);"
    "return new DOMRect(Math.round(r.x),Math.round(r.y),Math.round(r.width),Math.round(r.height))}}catch(e){}"
    "def(window,'devicePixelRatio',1);"
    "def(screen,'width',lb(screen.width,200));"
    "def(screen,'height',lb(screen.height,100));"
    "def(screen,'availWidth',lb(screen.availWidth,200));"
    "def(screen,'availHeight',lb(screen.availHeight,100));"
    "def(screen,'colorDepth',24);def(screen,'pixelDepth',24);"
    "Date.prototype.getTimezoneOffset=()=>0;"
    "try{const _ro=Intl.DateTimeFormat.prototype.resolvedOptions;"
    "Intl.DateTimeFormat.prototype.resolvedOptions=function(){"
    "const o=_ro.call(this);o.timeZone='UTC';return o}}catch(e){}"
    // Click-to-play media.
    "const ctp=()=>{document.querySelectorAll('video,audio').forEach(m=>{"
    "if(m.__mewpawCtp)return;m.__mewpawCtp=1;m.autoplay=false;"
    "try{m.pause()}catch(e){}m.controls=true;"
    "m.title='Click to play (PawShield Maximum)';});};"
    "if(document.readyState==='loading')"
    "document.addEventListener('DOMContentLoaded',ctp);else ctp();"
    "new MutationObserver(ctp).observe(document.documentElement,"
    "{childList:true,subtree:true});";
  }
  js += "})();";
  return js;
}

inline std::string FpHostOf(const std::string& url) {
  size_t p = url.find("://");
  std::string rest = p == std::string::npos ? url : url.substr(p + 3);
  size_t end = rest.find_first_of("/?#");
  std::string host = rest.substr(0, end);
  size_t at = host.rfind('@');
  if (at != std::string::npos) host = host.substr(at + 1);
  size_t colon = host.rfind(':');
  if (colon != std::string::npos) host = host.substr(0, colon);
  for (auto& c : host) c = (char)tolower((unsigned char)c);
  return host;
}
// Switch payload: global;sites;salt (renderer early injection).
inline std::string FpSwitchValue(const FpStore& st, uint32_t salt) {
  return FpLevelName(st.global) + ";" + st.SerialiseSites() + ";" +
         std::to_string(salt);
}
inline void FpLoadSwitch(const std::string& v, FpStore* st,
                         uint32_t* salt) {
  size_t a = v.find(';'), b = v.rfind(';');
  if (a == std::string::npos || b == a) return;
  FpParseLevel(v.substr(0, a), &st->global);
  st->LoadSites(v.substr(a + 1, b - a - 1));
  *salt = (uint32_t)strtoul(v.c_str() + b + 1, nullptr, 10);
}

}  // namespace mewpaw
