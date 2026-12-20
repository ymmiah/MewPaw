#include "../pro_security.h"
#include <cstdio>
static int fails=0,checks=0;
#define C(x) do{checks++;if(!(x)){fails++;printf("FAIL %d %s\n",__LINE__,#x);}}while(0)
int main(){using namespace mewpaw::pro;
C(CleanUrl("https://a.example/p?utm_source=x&id=3&fbclid=z#top")=="https://a.example/p?id=3#top");
C(CleanUrl("https://a.example/?gclid=1")=="https://a.example/");
C(CleanUrl("https://a.example/?q=utm_x")=="https://a.example/?q=utm_x");
auto li=InspectLink("https://bit.ly/abc");C(li.shortener&&li.https);
C(!InspectLink("http://example.com").https);
C(InspectLink("https://x.example/?redirect=https://evil.example").redirect_param);
C(CheckLookalike("paypal.com").suspicious==false);
C(CheckLookalike("paypa1.com").suspicious);
C(CheckLookalike("paypall.com").suspicious);
C(CheckLookalike("g\xd0\xbe\xd0\xbe" "gle.com").suspicious); // Cyrillic o
C(CheckLookalike("example.com").suspicious==false);
C(CheckLookalike("login.hsbc.co.uk").suspicious==false);
C(IsRejectAllText("Reject All"));C(IsRejectAllText("Only necessary cookies"));
C(!IsRejectAllText("Accept all"));C(!IsRejectAllText("Manage preferences"));
C(Pastejacked("hello","evil"));C(!Pastejacked("hello","hello"));
Expiry e;e.Grant("a",1000,15);C(e.Live("a",1000+899));C(!e.Live("a",1000+900));
e.Grant("s",1000,0);C(e.Live("s",9999999));e.RevokeTab("s");C(!e.Live("s",1000));
CertPins cp;C(cp.Observe("login.bank.example","AA").empty());
C(cp.Observe("login.bank.example","AA").empty());
C(!cp.Observe("login.bank.example","BB").empty());
C(cp.Observe("news.example","BB").empty());
CertPins cp2;cp2.Parse(cp.Serialise());C(!cp2.Observe("login.bank.example","CC").empty());
C(BreachSuffixInRange("ABCDE","12345:3\nabcde:9\n"));C(!BreachSuffixInRange("ABCDE","12345:3\n"));
std::string why;C(ValidProxy("socks5://127.0.0.1:9050",&why));
C(ValidProxy("",&why));C(!ValidProxy("socks5://user:pass@h:1",&why));
C(!ValidProxy("ftp://h:21",&why));C(!ValidProxy("http://h:99999",&why));
C(ValidPin("1234"));C(!ValidPin("12a4"));C(!ValidPin("123"));
C(Sha1Hex("abc")=="A9993E364706816ABA3E25717850C26C9CD0D89D");
printf("PRO_SECURITY %s checks=%d fails=%d\n",fails?"FAIL":"PASS",checks,fails);
return fails?1:0;}
