// PAW-09 accessibility + Smart Listen core. Own zero-dependency
// C++17 (cost 0, no licence risk) over Piper/ONNX neural packs
// (optional fallback only) and cloud TTS (rejected: text would
// leave the device). OS voices stay the engine: Windows
// WinRT/SAPI5, macOS/iOS AVSpeechSynthesizer, Linux
// speech-dispatcher/espeak-ng, Android TextToSpeech -- reached
// through Chromium speechSynthesis in the shell, named here so
// UI guidance is exact per platform.
#pragma once
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <map>
#include <string>
#include <vector>
namespace mewpaw::a11y {
// 20-point checklist, one bit each (ticket order).
enum Point : uint32_t {
  kContrast=1u<<0, kColourBlind=1u<<1, kReflowZoom=1u<<2,
  kReadAloud=1u<<3, kMagnifierLandmarks=1u<<4, kLiveCaptions=1u<<5,
  kVisualCues=1u<<6, kMonoClarity=1u<<7, kLinkHinting=1u<<8,
  kEasyTargets=1u<<9, kDwellSingleKey=1u<<10, kVoiceCommands=1u<<11,
  kSwitchScan=1u<<12, kReadingRuler=1u<<13, kDyslexiaFont=1u<<14,
  kCalmWeb=1u<<15, kFormFocus=1u<<16, kFlashGuard=1u<<17,
  kZeroMotion=1u<<18, kPresets=1u<<19 };
inline const char* PointName(int i){
  static const char* n[20]={"WCAG AAA high contrast","Colour-blind filters + shape badges",
  "Text-reflow zoom to 400%","Offline read-aloud, word highlight",
  "Cursor magnifier + screen-reader landmarks","Offline live captions",
  "Visual sound and alert cues","Mono audio + voice clarity",
  "Keyboard-only link hinting","Enlarged easy-hit targets",
  "Dwell-click + single-key shortcuts","Local hands-free voice commands",
  "Switch-access auto-scanning","Guided reading ruler + line mask",
  "Dyslexia + eye-fatigue font kit","Calm Web sensory mode",
  "Active-field focus + timeout protection","Photosensitive flash guard",
  "Strict zero-motion","Portable accessibility presets"};
  return (i>=0&&i<20)?n[i]:"";}
struct Prefs {
  uint32_t on = kFlashGuard|kPresets; int zoom_pct = 100;
  int colour_filter = 0;  // 0 none 1 protan 2 deutan 3 tritan 4 mono
  int dwell_ms = 900; int scan_ms = 1400;
  bool Has(uint32_t p) const { return (on&p)!=0; }
  void Toggle(uint32_t p){ on ^= p; }
  std::string Serialise() const {
    return std::to_string(on)+","+std::to_string(zoom_pct)+","+
      std::to_string(colour_filter)+","+std::to_string(dwell_ms)+","+
      std::to_string(scan_ms); }
  void Parse(const std::string& s){
    long v[5]={0,100,0,900,1400}; int n=0; size_t i=0;
    while(i<s.size()&&n<5){ size_t c=s.find(',',i);
      v[n++]=atol(s.substr(i,c==std::string::npos?std::string::npos:c-i).c_str());
      if(c==std::string::npos)break;
      i=c+1; }
    on=(uint32_t)v[0]&0xFFFFFu; zoom_pct=ClampZoom((int)v[1]);
    colour_filter=std::max(0,std::min(4,(int)v[2]));
    dwell_ms=std::max(300,std::min(3000,(int)v[3]));
    scan_ms=std::max(500,std::min(4000,(int)v[4])); }
  static int ClampZoom(int z){ return std::max(100,std::min(400,z)); }
};
// 1-click portable presets (point 20): plain text, copyable.
inline uint32_t PresetBits(const std::string& name){
  if(name=="vision") return kContrast|kReflowZoom|kReadAloud|kMagnifierLandmarks|kEasyTargets|kFlashGuard|kPresets;
  if(name=="hearing") return kLiveCaptions|kVisualCues|kMonoClarity|kPresets;
  if(name=="motor") return kLinkHinting|kEasyTargets|kDwellSingleKey|kVoiceCommands|kSwitchScan|kPresets;
  if(name=="cognitive") return kReadingRuler|kDyslexiaFont|kCalmWeb|kFormFocus|kZeroMotion|kPresets;
  if(name=="calm") return kCalmWeb|kZeroMotion|kFlashGuard|kVisualCues|kPresets;
  if(name=="all") return 0xFFFFFu;
  return 0; }
// WCAG contrast ratio from sRGB 0..255 triples.
inline double Lum(int r,int g,int b){
  auto f=[](int c){ double x=c/255.0;
    return x<=0.03928?x/12.92:std::pow((x+0.055)/1.055,2.4); };
  return 0.2126*f(r)+0.7152*f(g)+0.0722*f(b); }
inline double ContrastRatio(int r1,int g1,int b1,int r2,int g2,int b2){
  double a=Lum(r1,g1,b1),b=Lum(r2,g2,b2);
  if(a<b)std::swap(a,b);
  return (a+0.05)/(b+0.05); }
inline bool MeetsAAA(double ratio,bool large_text){
  return ratio>=(large_text?4.5:7.0); }
// Shape badge so status never relies on colour alone (point 2).
inline const char* ShapeBadge(const std::string& status){
  if(status=="good"||status=="protected")return "circle";
  if(status=="warn")return "triangle";
  if(status=="danger"||status=="blocked")return "octagon";
  return "square"; }
// Flash guard (point 18): >3 flashes/sec is blocked (WCAG 2.3.1).
inline bool FlashBlocked(double flashes_per_sec){
  return flashes_per_sec>3.0; }
// Form timeout protection (point 17): extend, never shorten.
inline int ProtectedTimeoutSec(int site_sec,bool on){
  return on?std::max(site_sec,600):site_sec; }
// ---- Smart Listen ----
enum Exclude : uint32_t { kExTitles=1,kExComments=2,kExSidebars=4,
  kExTablesCode=8,kExUrls=16,kExImages=32 };
struct Section { std::string kind; std::string text; };  // heading|body|comment|sidebar|table|code|image
inline std::vector<Section> FilterSections(
    const std::vector<Section>& in,uint32_t excl){
  std::vector<Section> out;
  for(auto&s:in){
    if(s.kind=="heading"&&(excl&kExTitles))continue;
    if(s.kind=="comment"&&(excl&kExComments))continue;
    if(s.kind=="sidebar"&&(excl&kExSidebars))continue;
    if((s.kind=="table"||s.kind=="code")&&(excl&kExTablesCode))continue;
    if(s.kind=="image"&&(excl&kExImages))continue;
    std::string t=s.text;
    if(excl&kExUrls){  // strip bare URLs/citations
      std::string o; size_t i=0;
      while(i<t.size()){ size_t h=t.find("http",i);
        if(h==std::string::npos){o+=t.substr(i);break;}
        o+=t.substr(i,h-i); size_t e=t.find(' ',h);
        i=(e==std::string::npos?t.size():e); }
      t=o; }
    if(!t.empty())out.push_back({s.kind,t}); }
  return out; }
inline std::vector<std::string> Words(const std::string& s){
  std::vector<std::string> w; std::string cur;
  for(char c:s){ if(c==' '||c=='\n'||c=='\t'){
      if(!cur.empty()){w.push_back(cur);cur.clear();} }
    else cur+=c; }
  if(!cur.empty())w.push_back(cur);
  return w; }
// 15-second overview: ~38 spoken words at 150wpm.
inline std::string Overview(const std::string& site,
    const std::vector<Section>& secs){
  std::string o="Overview of "+site+". ";
  for(auto&s:secs) if(s.kind=="heading") o+=s.text+". ";
  for(auto&s:secs) if(s.kind=="body"){ o+=s.text+" "; break; }
  auto w=Words(o); if(w.size()<=42) return o;
  std::string t; for(int i=0;i<42;i++){ if(i)t+=" "; t+=w[i]; }
  return t+"."; }
inline double ClampRate(double r){ return std::max(0.75,std::min(2.5,r)); }
// Language by script ranges (UTF-8 lead bytes); manual switch wins.
inline std::string DetectLang(const std::string& s){
  int bn=0,ar=0,hi=0,zh=0,ja=0,lat=0;
  for(size_t i=0;i+1<s.size();i++){
    unsigned char a=(unsigned char)s[i],b=(unsigned char)s[i+1];
    if(a==0xE0&&b>=0xA6&&b<=0xAF)bn++;        // Bengali block lead
    else if(a==0xD8||a==0xD9)ar++;            // Arabic
    else if(a==0xE0&&b>=0xA4&&b<=0xA5)hi++;   // Devanagari
    else if(a>=0xE4&&a<=0xE9)zh++;            // CJK
    else if(a==0xE3)ja++;                     // kana lead
    else if(a<0x80&&isalpha(a))lat++; }
  int best=lat; std::string lang="en";
  if(bn>best){best=bn;lang="bn";} if(ar>best){best=ar;lang="ar";}
  if(hi>best){best=hi;lang="hi";} if(ja>best){best=ja;lang="ja";}
  if(zh>best&&ja==0)lang="zh";
  return lang; }
inline const char* TtsEngine(const std::string& os){
  if(os=="windows")return "WinRT SpeechSynthesizer / SAPI5 (optional Piper neural fallback)";
  if(os=="macos"||os=="ios")return "AVSpeechSynthesizer (Enhanced voices; neural fallback)";
  if(os=="linux")return "speech-dispatcher / espeak-ng (local Piper voice pack)";
  if(os=="android")return "TextToSpeech (notification + media controls)";
  return "OS voices via speechSynthesis"; }
inline std::string MissingPackGuidance(const std::string& os,
    const std::string& lang){
  if(os=="windows")return "No "+lang+" voice installed. Settings > Time & language > Speech > Add voices, then reopen Smart Listen.";
  if(os=="macos"||os=="ios")return "No "+lang+" voice installed. Settings > Accessibility > Spoken Content > Voices, download "+lang+", then reopen Smart Listen.";
  if(os=="linux")return "No "+lang+" voice installed. Install speech-dispatcher + espeak-ng "+lang+" voice or the local Piper pack, then reopen Smart Listen.";
  if(os=="android")return "No "+lang+" voice installed. Settings > Accessibility > Text-to-speech > Install voice data for "+lang+".";
  return "No "+lang+" voice installed on this device yet."; }
// Per-site exclude memory (Remember Per Site), serialised lines.
struct SiteExcludes {
  std::map<std::string,uint32_t> by_host;
  uint32_t For(const std::string& h) const {
    auto it=by_host.find(h); return it==by_host.end()?0:it->second; }
  void Toggle(const std::string& h,uint32_t chip){ by_host[h]^=chip; }
  std::string Serialise() const { std::string o;
    for(auto&kv:by_host)o+=kv.first+"\t"+std::to_string(kv.second)+"\n";
    return o; }
  void Parse(const std::string& s){ size_t i=0;
    while(i<s.size()){ size_t n=s.find('\n',i);
      std::string l=s.substr(i,n==std::string::npos?std::string::npos:n-i);
      size_t t=l.find('\t');
      if(t!=std::string::npos)by_host[l.substr(0,t)]=(uint32_t)atol(l.substr(t+1).c_str());
      if(n==std::string::npos)break;
      i=n+1; } }
};
}  // namespace mewpaw::a11y
