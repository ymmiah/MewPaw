// Fingerprint levels: policy, seeds, scoring, injection script.
#include <cstdio>
#include <string>
#include "../fingerprint.h"
#include "../privacy.h"
using namespace mewpaw;
static int fails=0,total=0;
#define CHECK(c) do{total++;if(!(c)){fails++;printf("FAIL %d %s\n",__LINE__,#c);}}while(0)
int main(){
  FpLevel l; CHECK(FpParseLevel("strong",&l)&&l==FpLevel::Strong);
  CHECK(FpParseLevel("maximum",&l)&&l==FpLevel::Maximum);
  CHECK(!FpParseLevel("ultra",&l));
  FpStore st; CHECK(st.For("example.com")==FpLevel::Standard);
  st.global=FpLevel::Strong; CHECK(st.For("example.com")==FpLevel::Strong);
  st.sites["example.com"]=FpLevel::Maximum;
  CHECK(st.For("shop.example.com")==FpLevel::Maximum);
  CHECK(st.For("other.com")==FpLevel::Strong);
  std::string ser=st.SerialiseSites(); FpStore st2; st2.LoadSites(ser);
  CHECK(st2.For("example.com")==FpLevel::Maximum);
  st2.LoadSites("bad,evil.com:ultra,ok.com:strong,,x");
  CHECK(st2.For("ok.com")==FpLevel::Strong);
  CHECK(st2.For("evil.com")==FpLevel::Standard);
  st.js_off["a.com"]=true; FpStore st3; st3.LoadJsOff(st.SerialiseJsOff());
  CHECK(st3.JsOffFor("a.com")&&!st3.JsOffFor("b.com"));
  // Seeds: stable per site+salt, unlinkable across sites/sessions.
  CHECK(FpSeed("a.com",7)==FpSeed("a.com",7));
  CHECK(FpSeed("a.com",7)!=FpSeed("b.com",7));
  CHECK(FpSeed("a.com",7)!=FpSeed("a.com",8));
  CHECK(FpBucketCores(12)==16&&FpBucketCores(3)==4&&FpBucketCores(1)==2);
  int w,h; FpLetterbox(1366,768,&w,&h); CHECK(w==1200&&h==700);
  FpLetterbox(150,50,&w,&h); CHECK(w==200&&h==100);
  // Header stripping.
  CHECK(FpStripHeader("sec-ch-ua-model",FpLevel::Standard));
  CHECK(!FpStripHeader("sec-ch-ua",FpLevel::Standard));
  CHECK(FpStripHeader("sec-ch-ua",FpLevel::Strong));
  CHECK(FpStripHeader("device-memory",FpLevel::Maximum));
  CHECK(!FpStripHeader("accept",FpLevel::Maximum));
  CHECK(std::string(FpReducedUa()).size()<90);
  // Injection script contents per level.
  CHECK(FpInjectJs(FpLevel::Standard,1).find("globalPrivacyControl")!=std::string::npos);
  std::string strong=FpInjectJs(FpLevel::Strong,FpSeed("a.com",7));
  std::string max=FpInjectJs(FpLevel::Maximum,FpSeed("a.com",7));
  for(auto* needle:{"toDataURL","getParameter","Generic GPU","getBattery",
      "hardwareConcurrency","languages","RTCPeerConnection","fonts.check",
      "getFloatFrequencyData","userAgentData","performance.now","globalPrivacyControl","connection","getLayoutMap","typ (host|srflx|prflx)"})
    CHECK(strong.find(needle)!=std::string::npos);
  for(auto* needle:{"innerWidth","devicePixelRatio","UTC",
      "getTimezoneOffset","Click to play","MutationObserver"})
    CHECK(max.find(needle)!=std::string::npos);
  CHECK(strong.find("MAX=false")!=std::string::npos);
  CHECK(max.find("MAX=true")!=std::string::npos);
  // Score: exposed vs protected measured signals.
  FpSignals exposed; exposed.ua=std::string(120,'x'); exposed.languages=4;
  exposed.screen_w=1366; exposed.screen_h=768; exposed.cores=12;
  exposed.memory_gb=16; exposed.timezone="Europe/London";
  exposed.canvas_hash="abc"; exposed.gpu="Real GPU XYZ"; exposed.dpr=2;
  exposed.battery=true; exposed.webrtc_host=true;
  FpSignals prot; prot.ua=FpReducedUa(); prot.languages=1;
  prot.screen_w=1200; prot.screen_h=700; prot.cores=4; prot.memory_gb=4;
  prot.timezone="UTC"; prot.gpu="Generic GPU";
  CHECK(FpScore(prot)>FpScore(exposed)+30);
  CHECK(FpScore(prot)>=90);
  // Navigation privacy (privacytests categories).
  CHECK(StripTrackingParams("https://a.com/x?utm_source=n&id=3&fbclid=z#top")=="https://a.com/x?id=3#top");
  CHECK(StripTrackingParams("https://a.com/x?gclid=1")=="https://a.com/x");
  CHECK(StripTrackingParams("https://a.com/x?id=3")=="https://a.com/x?id=3");
  CHECK(HttpsUpgrade("http://example.com/a")=="https://example.com/a");
  CHECK(HttpsUpgrade("http://127.0.0.1:8931/")=="http://127.0.0.1:8931/");
  CHECK(HttpsUpgrade("http://192.168.1.5/")=="http://192.168.1.5/");
  CHECK(TrimReferrer("https://news.site/story/1","https://shop.other/")=="https://news.site/");
  CHECK(TrimReferrer("https://news.site/story/1","https://www.news.site/x")=="https://news.site/story/1");
  printf("fingerprint %d/%d\n",total-fails,total);
  return fails?1:0;
}
