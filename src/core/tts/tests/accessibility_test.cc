#include "../accessibility.h"
#include <cstdio>
#include <cstring>
static int fails=0,checks=0;
#define C(x) do{checks++;if(!(x)){fails++;printf("FAIL %d %s\n",__LINE__,#x);}}while(0)
int main(){
 using namespace mewpaw::a11y;
 for(int i=0;i<20;i++)C(strlen(PointName(i))>3);
 Prefs p; C(p.Has(kFlashGuard)); p.Toggle(kContrast); C(p.Has(kContrast));
 p.zoom_pct=400; std::string s=p.Serialise(); Prefs q; q.Parse(s);
 C(q.on==p.on&&q.zoom_pct==400); q.Parse("99999999,999,9,1,1");
 C(q.zoom_pct==400&&q.colour_filter==4&&q.dwell_ms==300);
 C(PresetBits("vision")&kReadAloud); C(PresetBits("hearing")&kLiveCaptions);
 C(PresetBits("motor")&kSwitchScan); C(PresetBits("cognitive")&kCalmWeb);
 C(PresetBits("all")==0xFFFFFu); C(PresetBits("nope")==0);
 double bw=ContrastRatio(0,0,0,255,255,255); C(bw>20.9&&bw<21.1);
 C(MeetsAAA(ContrastRatio(245,244,240,9,10,13),false));  // Obsidian text
 C(!MeetsAAA(2.0,false)); C(MeetsAAA(4.5,true));
 C(std::string(ShapeBadge("danger"))=="octagon");
 C(std::string(ShapeBadge("warn"))=="triangle");
 C(FlashBlocked(4)); C(!FlashBlocked(3));
 C(ProtectedTimeoutSec(60,true)==600); C(ProtectedTimeoutSec(900,true)==900);
 C(ProtectedTimeoutSec(60,false)==60);
 std::vector<Section> secs={{"heading","Title"},{"body","Hello world see https://x.example/a now"},
   {"comment","spam"},{"sidebar","ads"},{"table","1 2"},{"image","Chart: sales up"}};
 auto f=FilterSections(secs,kExComments|kExSidebars|kExUrls);
 C(f.size()==4); C(f[1].text.find("http")==std::string::npos);
 C(FilterSections(secs,kExTitles|kExTablesCode|kExImages).size()==3);
 std::string ov=Overview("example.com",secs);
 C(ov.find("Overview of example.com")!=std::string::npos);
 C(Words(ov).size()<=43);
 C(ClampRate(9)==2.5&&ClampRate(0.1)==0.75);
 C(DetectLang("hello world this is english")=="en");
 C(DetectLang("\xE0\xA6\xAC\xE0\xA6\xBE\xE0\xA6\x82\xE0\xA6\xB2\xE0\xA6\xBE")=="bn");
 C(DetectLang("\xD8\xA7\xD9\x84\xD8\xB3\xD9\x84\xD8\xA7\xD9\x85")=="ar");
 C(std::string(TtsEngine("windows")).find("SAPI5")!=std::string::npos);
 C(std::string(TtsEngine("ios")).find("AVSpeech")!=std::string::npos);
 C(std::string(TtsEngine("linux")).find("speech-dispatcher")!=std::string::npos);
 C(std::string(TtsEngine("android")).find("TextToSpeech")!=std::string::npos);
 C(MissingPackGuidance("windows","bn").find("bn")!=std::string::npos);
 SiteExcludes se; se.Toggle("a.example",kExComments);
 se.Toggle("a.example",kExImages); C(se.For("a.example")==34);
 SiteExcludes se2; se2.Parse(se.Serialise()); C(se2.For("a.example")==34);
 printf("A11Y %s %d checks %d failures\n",fails?"FAIL":"PASS",checks,fails);
 return fails?1:0;
}
