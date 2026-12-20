// PAW-07 performance core: pure decisions, no CEF, unit-tested.
#pragma once
#include <algorithm>
#include <cstdint>
#include <map>
#include <set>
#include <string>
#include <vector>
namespace mewpaw {
inline std::string PerfLow(std::string s){for(auto&c:s)c=tolower((unsigned char)c);return s;}
// Lite: 0 auto, 1 on, 2 off (global); per-site override same values.
struct LiteStore{
 int global_mode=0; std::map<std::string,int> site; bool metered=false;
 std::string conn="4g"; double downlink_mbps=10;
 bool SlowLink() const { return metered||conn=="slow-2g"||conn=="2g"||conn=="3g"||downlink_mbps<1.5; }
 bool Effective(const std::string& host) const {
   auto it=site.find(PerfLow(host)); int m=it==site.end()?global_mode:it->second;
   return m==1||(m==0&&SlowLink()); }
 void CycleSite(const std::string& host){ std::string h=PerfLow(host);
   int cur=site.count(h)?site[h]:0; site[h]=(cur+1)%3; if(site[h]==0)site.erase(h); }
 std::string Serialise() const { std::string o=std::to_string(global_mode);
   for(auto&kv:site){ o+=","+kv.first+"="+std::to_string(kv.second); }
   return o; }
 void Parse(const std::string& s){ site.clear(); size_t p=0;
   while(p<s.size()){ size_t c=s.find(',',p); std::string t=s.substr(p,c==std::string::npos?std::string::npos:c-p);
     if(p==0&&t.find('=')==std::string::npos)global_mode=std::clamp(atoi(t.c_str()),0,2);
     else { size_t e=t.find('='); if(e!=std::string::npos)site[PerfLow(t.substr(0,e))]=std::clamp(atoi(t.substr(e+1).c_str()),0,2); }
     if(c==std::string::npos){ break; }
     p=c+1; } }
};
// Resource types mirror CEF order used in main.cc.
enum PerfRes{PR_MAIN=0,PR_SUBFRAME=1,PR_STYLE=2,PR_SCRIPT=3,PR_IMAGE=4,PR_FONT=5,PR_SUB=6,PR_OBJECT=7,PR_MEDIA=8,PR_WORKER=9,PR_SHARED=10,PR_PREFETCH=11,PR_FAVICON=12,PR_XHR=13,PR_PING=14};
inline bool PerfThirdParty(const std::string& host,const std::string& top){
 if(host.empty()||top.empty())return false;
 auto reg=[](std::string h){ int dots=0; for(int i=(int)h.size()-1;i>=0;i--){ if(h[i]=='.'&&++dots==2)return h.substr(i+1);} return h; };
 return reg(PerfLow(host))!=reg(PerfLow(top)); }
// Lite pre-download cuts: heavy third-party script/font/media/iframe/ping.
// First-party and images stay (images lazy-loaded by injected JS).
inline bool LiteBlock(int rt,const std::string& host,const std::string& top,bool lite){
 if(!lite||!PerfThirdParty(host,top))return false;
 return rt==PR_SCRIPT||rt==PR_FONT||rt==PR_MEDIA||rt==PR_SUBFRAME||rt==PR_PING||rt==PR_OBJECT; }
inline std::string LiteJs(){ return
 "(()=>{if(window.__mpLite)return;window.__mpLite=1;"
 "document.querySelectorAll('img').forEach(i=>{i.loading='lazy';i.decoding='async'});"
 "document.querySelectorAll('iframe').forEach(i=>{i.loading='lazy'});"
 "document.querySelectorAll('video,audio').forEach(v=>{v.autoplay=false;v.preload='none';try{v.pause()}catch(e){}});"
 "const s=document.createElement('style');s.textContent='@font-face{font-display:swap}';"
 "(document.head||document.documentElement).appendChild(s);})();"; }
inline std::string PrefetchJs(){ return
 "(()=>{if(window.__mpPf)return;window.__mpPf=1;const seen=new Set();let n=0;"
 "document.querySelectorAll('a[href]').forEach(a=>{if(n>=8)return;try{const u=new URL(a.href);"
 "if(u.protocol!=='https:'||seen.has(u.hostname)||u.hostname===location.hostname)return;"
 "seen.add(u.hostname);n++;const l=document.createElement('link');l.rel='dns-prefetch';"
 "l.href='//'+u.hostname;document.head.appendChild(l);}catch(e){}});})();"; }
// Sleeping tabs
struct SleepTab{ bool active=false,pinned=false,audio=false,agent=false,is_private=false;
 bool active_download=false; int64_t idle_sec=0; std::string host,container="personal"; bool sleeping=false; };
inline bool SleepEligible(const SleepTab& t,int64_t min_idle=0){
 return !t.sleeping&&!t.active&&!t.pinned&&!t.audio&&!t.agent&&!t.active_download&&t.idle_sec>=min_idle; }
// Same-site consolidation key: container+registrable host. Cross-site or
// cross-container never share; private/agent isolated per tab (unique suffix caller adds).
inline std::string ProcessKey(const std::string& container,const std::string& host){
 std::string h=PerfLow(host); int dots=0; std::string reg=h;
 for(int i=(int)h.size()-1;i>=0;i--){ if(h[i]=='.'&&++dots==2){reg=h.substr(i+1);break;} }
 return container+"|"+reg; }
inline int ProcessCount(const std::vector<SleepTab>& tabs){
 std::set<std::string> keys; int n=0;
 for(size_t i=0;i<tabs.size();i++){ auto&t=tabs[i]; if(t.sleeping)continue;
   if(t.is_private||t.agent){n++;continue;}
   keys.insert(ProcessKey(t.container,t.host)); }
 return n+(int)keys.size(); }
// RAM model: labelled estimate in UI (real RSS needs OS APIs per platform).
inline int RamEstimateMb(int active_processes,int awake_tabs){
 return 180+active_processes*95+std::max(0,awake_tabs-active_processes)*25; }
inline int SavedMb(int sleeping){ return sleeping*95; }
// Benchmark fixture: typical news page resource mix (bytes).
struct BenchRes{int rt; bool third; int64_t bytes; bool tracker;};
inline std::vector<BenchRes> BenchFixture(){ return {
 {PR_MAIN,false,60000,false},{PR_STYLE,false,90000,false},{PR_SCRIPT,false,350000,false},
 {PR_IMAGE,false,900000,false},{PR_FONT,false,120000,false},
 {PR_SCRIPT,true,800000,true},{PR_IMAGE,true,600000,true},{PR_MEDIA,true,1500000,true},
 {PR_SUBFRAME,true,400000,true},{PR_FONT,true,200000,true},{PR_PING,true,20000,true}}; }
inline int64_t BenchBytes(bool shield,bool lite){
 int64_t total=0; for(auto&r:BenchFixture()){
   if(shield&&r.tracker&&(r.rt==PR_SCRIPT||r.rt==PR_IMAGE||r.rt==PR_PING))continue;
   if(lite&&r.third&&(r.rt==PR_SCRIPT||r.rt==PR_FONT||r.rt==PR_MEDIA||r.rt==PR_SUBFRAME||r.rt==PR_PING))continue;
   total+=r.bytes; } return total; }
inline double BenchSeconds(int64_t bytes,double kbps){ return bytes*8.0/(kbps*1000.0); }
// Switches wired in OnBeforeCommandLineProcessing; never single-process.
inline std::vector<std::pair<std::string,std::string>> PerfSwitches(){
 return {{"enable-quic",""},{"enable-features","BackForwardCache,CompressionDictionaryTransport,LazyImageLoading,LazyFrameLoading"},
 {"autoplay-policy","document-user-activation-required"}}; }
}  // namespace mewpaw
