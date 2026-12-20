#include "../perf.h"
#include <cstdio>
static int fails=0; static void Chk(bool c,const char*n){if(!c){printf("FAIL %s\n",n);fails++;}}
int main(){
 mewpaw::LiteStore l; Chk(!l.Effective("example.com"),"fast auto off");
 l.conn="3g"; Chk(l.Effective("example.com"),"3g auto on");
 l.site["example.com"]=2; Chk(!l.Effective("example.com"),"site off wins");
 l.conn="4g"; l.metered=true; Chk(l.Effective("other.com"),"metered on");
 l.Parse(l.Serialise()); Chk(l.site["example.com"]==2,"serialise roundtrip");
 Chk(mewpaw::LiteBlock(3,"ads.other.net","example.com",true),"lite 3p script");
 Chk(!mewpaw::LiteBlock(3,"cdn.example.com","example.com",true),"lite 1p script kept");
 Chk(!mewpaw::LiteBlock(4,"img.other.net","example.com",true),"lite image lazy not blocked");
 Chk(mewpaw::LiteJs().find("loading='lazy'")!=std::string::npos,"lite js lazy");
 Chk(mewpaw::PrefetchJs().find("dns-prefetch")!=std::string::npos,"prefetch js");
 mewpaw::SleepTab t; t.idle_sec=600; Chk(mewpaw::SleepEligible(t,300),"idle eligible");
 t.pinned=true; Chk(!mewpaw::SleepEligible(t,300),"pinned skip"); t.pinned=false;
 t.audio=true; Chk(!mewpaw::SleepEligible(t,300),"audio skip"); t.audio=false;
 t.active_download=true; Chk(!mewpaw::SleepEligible(t,300),"download skip"); t.active_download=false;
 t.active=true; Chk(!mewpaw::SleepEligible(t,300),"active skip");
 std::vector<mewpaw::SleepTab> tabs;
 for(int i=0;i<20;i++){mewpaw::SleepTab x;x.host="www.site"+std::to_string(i%5)+".com";tabs.push_back(x);}
 Chk(mewpaw::ProcessCount(tabs)==5,"20 tabs 5 sites consolidate");
 tabs[0].container="banking"; Chk(mewpaw::ProcessCount(tabs)==6,"container isolation");
 tabs[1].sleeping=true; tabs[2].sleeping=true;
 printf("BENCH baseline=%lld shield=%lld lite=%lld slow3g_base=%.1fs slow3g_lite=%.1fs 4g_base=%.1fs 4g_lite=%.1fs procs20=%d ram=%d saved2=%d\n",
  (long long)mewpaw::BenchBytes(false,false),(long long)mewpaw::BenchBytes(true,false),
  (long long)mewpaw::BenchBytes(true,true),
  mewpaw::BenchSeconds(mewpaw::BenchBytes(false,false),400),
  mewpaw::BenchSeconds(mewpaw::BenchBytes(true,true),400),
  mewpaw::BenchSeconds(mewpaw::BenchBytes(false,false),1600),
  mewpaw::BenchSeconds(mewpaw::BenchBytes(true,true),1600),
  mewpaw::ProcessCount(tabs),mewpaw::RamEstimateMb(6,18),mewpaw::SavedMb(2));
 double cut=1.0-(double)mewpaw::BenchBytes(true,true)/mewpaw::BenchBytes(false,false);
 Chk(cut>0.4&&cut<0.85,"payload cut 40-85pct");
 for(auto&sw:mewpaw::PerfSwitches())Chk(sw.first!="single-process","never single-process");
 printf(fails?"PERF FAIL %d\n":"PERF PASS\n",fails); return fails?1:0;
}
