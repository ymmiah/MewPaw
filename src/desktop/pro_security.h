// PAW-08 Pro Security & Privacy core: pure, testable logic.
// Own zero-dependency header (licence/cost: £0, no third-party
// homograph/proxy libraries; curated skeletons + edit distance).
#pragma once
#include <algorithm>
#include <cctype>
#include <cstdint>
#include <map>
#include <set>
#include <string>
#include <vector>
namespace mewpaw { namespace pro {
inline std::string Low(std::string s){for(auto&c:s)c=(char)std::tolower((unsigned char)c);return s;}
inline std::string HostOfUrl(const std::string&u){size_t p=u.find("://");std::string r=p==std::string::npos?u:u.substr(p+3);size_t at=r.rfind('@');size_t sl=r.find('/');if(at!=std::string::npos&&(sl==std::string::npos||at<sl))r=r.substr(at+1);size_t e=r.find_first_of("/?#:");std::string h=Low(r.substr(0,e));while(!h.empty()&&h.back()=='.')h.pop_back();return h;}
// Copy Clean URL: strip tracking params, keep the rest + fragment.
inline bool TrackingParam(const std::string&k0){std::string k=Low(k0);static const char* x[]={"fbclid","gclid","dclid","msclkid","mc_cid","mc_eid","igshid","yclid","_ga","_gl","ref_src","ref_url","spm","vero_id","wickedid","oly_anon_id","oly_enc_id","__s","hsctatracking","mkt_tok"};if(k.rfind("utm_",0)==0||k.rfind("pk_",0)==0||k.rfind("mtm_",0)==0)return true;for(auto*v:x)if(k==v)return true;return false;}
inline std::string CleanUrl(const std::string&u){size_t q=u.find('?');if(q==std::string::npos)return u;size_t h=u.find('#',q);std::string base=u.substr(0,q),query=u.substr(q+1,h==std::string::npos?std::string::npos:h-q-1),frag=h==std::string::npos?"":u.substr(h),out;size_t i=0;while(i<=query.size()){size_t a=query.find('&',i);std::string part=query.substr(i,a==std::string::npos?std::string::npos:a-i);std::string key=part.substr(0,part.find('='));if(!part.empty()&&!TrackingParam(key)){if(!out.empty())out+="&";out+=part;}if(a==std::string::npos)break;i=a+1;}return base+(out.empty()?"":"?"+out)+frag;}
// Link inspector
inline bool IsShortener(const std::string&h){static const char* x[]={"bit.ly","t.co","tinyurl.com","goo.gl","ow.ly","is.gd","buff.ly","rebrand.ly","cutt.ly","shorturl.at","rb.gy","tiny.cc","s.id"};for(auto*v:x)if(h==v)return true;return false;}
struct LinkInfo{std::string host;bool https=false,shortener=false,redirect_param=false;std::string label;};
inline LinkInfo InspectLink(const std::string&u){LinkInfo i;i.host=HostOfUrl(u);i.https=u.rfind("https://",0)==0;i.shortener=IsShortener(i.host);std::string l=Low(u);i.redirect_param=l.find("redirect=")!=std::string::npos||l.find("url=http")!=std::string::npos||l.find("next=http")!=std::string::npos||l.find("target=http")!=std::string::npos;i.label=(i.https?"HTTPS · ":"Not HTTPS · ")+i.host+(i.shortener?" · shortener, true destination hidden":"")+(i.redirect_param?" · redirect parameter":"");return i;}
// Homograph skeleton: fold common Cyrillic/Greek/fullwidth lookalikes
// (UTF-8 sequences) and digit swaps to ASCII, then compare.
inline std::string Skeleton(const std::string&in){std::string s=in;auto rep=[&](const char*a,const char*b){size_t p=0;while((p=s.find(a,p))!=std::string::npos){s.replace(p,std::string(a).size(),b);p+=std::string(b).size();}};
// Cyrillic а е о р с у х і ј ѕ һ ; Greek ο α ε ρ τ υ χ
rep("\xd0\xb0","a");rep("\xd0\xb5","e");rep("\xd0\xbe","o");rep("\xd1\x80","p");rep("\xd1\x81","c");rep("\xd1\x83","y");rep("\xd1\x85","x");rep("\xd1\x96","i");rep("\xd1\x98","j");rep("\xd1\x95","s");rep("\xd2\xbb","h");
rep("\xce\xbf","o");rep("\xce\xb1","a");rep("\xce\xb5","e");rep("\xce\xc1","p");rep("\xcf\x84","t");rep("\xcf\x85","u");rep("\xcf\x87","x");
rep("rn","m");rep("vv","w");rep("0","o");rep("1","l");rep("3","e");rep("5","s");
std::string o;for(char c:Low(s))if(c!='-'&&c!='_')o+=c;return o;}
inline int EditDist(const std::string&a,const std::string&b){std::vector<int> d(b.size()+1);for(size_t j=0;j<=b.size();j++)d[j]=(int)j;for(size_t i=1;i<=a.size();i++){int prev=d[0];d[0]=(int)i;for(size_t j=1;j<=b.size();j++){int t=d[j];d[j]=std::min({d[j]+1,d[j-1]+1,prev+(a[i-1]==b[j-1]?0:1)});prev=t;}}return d[b.size()];}
inline std::string RegistrableLabel(const std::string&h){auto p=h.rfind('.');std::string no=p==std::string::npos?h:h.substr(0,p);auto q=no.rfind('.');return q==std::string::npos?no:no.substr(q+1);}
struct Lookalike{bool suspicious=false;std::string brand,reason;};
inline Lookalike CheckLookalike(const std::string&host){static const char* brands[]={"paypal","google","microsoft","apple","amazon","facebook","instagram","netflix","github","hsbc","barclays","natwest","lloyds","santander","halifax","nationwide","binance","coinbase","outlook","icloud","yahoo","linkedin","twitter","whatsapp","telegram","steam","ebay","adobe","dropbox","spotify","airbnb","booking","revolut","monzo","chase","wellsfargo","bankofamerica"};
std::string label=RegistrableLabel(host),sk=Skeleton(label);bool nonascii=false;for(unsigned char c:host)if(c>=128)nonascii=true;bool puny=host.find("xn--")!=std::string::npos;
for(auto*b:brands){if(label==b)return{};if(sk==b)return{true,b,nonascii||puny?"homograph characters imitate "+std::string(b):"lookalike spelling imitates "+std::string(b)};int d=EditDist(sk,b);if(d==1&&std::string(b).size()>=5)return{true,b,"one letter different from "+std::string(b)+" (typosquat)"};}
if((nonascii||puny)&&sk!=label)return{true,"","mixed-script host name"};
return{};}
// Cookie banner reject-all button text
inline bool IsRejectAllText(const std::string&t0){std::string t=Low(t0);static const char* x[]={"reject all","reject cookies","decline all","only necessary","necessary only","essential only","only essential","refuse all","deny all","reject optional","use necessary cookies only","allow essential only"};for(auto*v:x)if(t.find(v)!=std::string::npos)return true;return t=="reject"||t=="decline"||t=="refuse";}
// Clipboard guard decision
inline bool Pastejacked(const std::string&selected,const std::string&copied){return !selected.empty()&&!copied.empty()&&selected!=copied;}
// Auto-expiring permissions
struct Expiry{std::map<std::string,int64_t> until; // key -> epoch, 0=session
void Grant(const std::string&k,int64_t now,int minutes){until[k]=minutes<=0?0:now+minutes*60;}
bool Live(const std::string&k,int64_t now){auto it=until.find(k);if(it==until.end())return false;if(it->second&&now>=it->second){until.erase(it);return false;}return true;}
void RevokeTab(const std::string&prefix){for(auto it=until.begin();it!=until.end();)if(it->first.rfind(prefix,0)==0)it=until.erase(it);else ++it;}
int Prune(int64_t now){int n=0;for(auto it=until.begin();it!=until.end();)if(it->second&&now>=it->second){it=until.erase(it);n++;}else ++it;return n;}};
// TLS cert guard: pin fingerprint per sensitive host, warn on change
inline bool SensitiveHost(const std::string&h){static const char* x[]={"bank","login","signin","secure","account","paypal","hsbc","barclays","natwest","lloyds","santander","halifax","nationwide","revolut","monzo","chase"};for(auto*v:x)if(h.find(v)!=std::string::npos)return true;return false;}
struct CertPins{std::map<std::string,std::string> pins; // host -> fingerprint
// returns: "" ok/first-seen recorded, else warning text
std::string Observe(const std::string&host,const std::string&fp){if(host.empty()||fp.empty()||!SensitiveHost(host))return "";auto it=pins.find(host);if(it==pins.end()){pins[host]=fp;return "";}if(it->second==fp)return "";return "Certificate changed for "+host+" since your last visit. On a new Wi-Fi network this can mean interception - do not sign in until you trust this network.";}
std::string Serialise()const{std::string o;for(auto&kv:pins)o+=kv.first+"\t"+kv.second+"\n";return o;}
void Parse(const std::string&t){pins.clear();size_t i=0;while(i<t.size()){size_t n=t.find('\n',i);std::string l=t.substr(i,n==std::string::npos?std::string::npos:n-i);size_t tab=l.find('\t');if(tab!=std::string::npos)pins[l.substr(0,tab)]=l.substr(tab+1);if(n==std::string::npos)break;i=n+1;}}};
// k-anonymity breach check: only a 5-char SHA-1 prefix ever leaves
// the device; suffix matched locally against the range response.
inline bool BreachSuffixInRange(const std::string&suffix,const std::string&body){std::string s=Low(suffix);size_t i=0;while(i<body.size()){size_t n=body.find('\n',i);std::string l=Low(body.substr(i,n==std::string::npos?std::string::npos:n-i));if(l.rfind(s,0)==0)return true;if(n==std::string::npos)break;i=n+1;}return false;}
// Per-container proxy validation: scheme://host:port, no credentials
inline bool ValidProxy(const std::string&p,std::string*why=nullptr){auto bad=[&](const char*m){if(why)*why=m;return false;};if(p.empty())return true;size_t s=p.find("://");if(s==std::string::npos)return bad("Use scheme://host:port");std::string sch=Low(p.substr(0,s));if(sch!="http"&&sch!="https"&&sch!="socks5"&&sch!="socks4")return bad("Proxy scheme must be http, https, socks5 or socks4");std::string rest=p.substr(s+3);if(rest.find('@')!=std::string::npos)return bad("Proxy credentials are refused - they would leak in settings");size_t c=rest.rfind(':');if(c==std::string::npos||c==0||c+1>=rest.size())return bad("Proxy needs host:port");for(size_t i=c+1;i<rest.size();i++)if(!std::isdigit((unsigned char)rest[i]))return bad("Proxy port must be a number");int port=atoi(rest.substr(c+1).c_str());if(port<1||port>65535)return bad("Proxy port out of range");if(rest.find_first_of("/?# \t")!=std::string::npos)return bad("Proxy must be host:port only");return true;}
// Container lock PIN policy (hash stored by caller via Sha256Hex+salt)
inline bool ValidPin(const std::string&p){if(p.size()<4||p.size()>12)return false;for(char c:p)if(!std::isdigit((unsigned char)c))return false;return true;}

// SHA-1 (breach k-anonymity only; never for integrity/security)
inline std::string Sha1Hex(const std::string&in){uint32_t h[5]={0x67452301,0xEFCDAB89,0x98BADCFE,0x10325476,0xC3D2E1F0};std::vector<unsigned char>m(in.begin(),in.end());uint64_t bits=(uint64_t)in.size()*8;m.push_back(0x80);while(m.size()%64!=56)m.push_back(0);for(int i=7;i>=0;i--)m.push_back((unsigned char)(bits>>(i*8)));
for(size_t off=0;off<m.size();off+=64){uint32_t w[80];for(int i=0;i<16;i++)w[i]=(m[off+i*4]<<24)|(m[off+i*4+1]<<16)|(m[off+i*4+2]<<8)|m[off+i*4+3];for(int i=16;i<80;i++){uint32_t x=w[i-3]^w[i-8]^w[i-14]^w[i-16];w[i]=(x<<1)|(x>>31);}uint32_t a=h[0],b=h[1],c=h[2],d=h[3],e=h[4];
for(int i=0;i<80;i++){uint32_t f,k;if(i<20){f=(b&c)|((~b)&d);k=0x5A827999;}else if(i<40){f=b^c^d;k=0x6ED9EBA1;}else if(i<60){f=(b&c)|(b&d)|(c&d);k=0x8F1BBCDC;}else{f=b^c^d;k=0xCA62C1D6;}uint32_t t=((a<<5)|(a>>27))+f+e+k+w[i];e=d;d=c;c=(b<<30)|(b>>2);b=a;a=t;}
h[0]+=a;h[1]+=b;h[2]+=c;h[3]+=d;h[4]+=e;}
const char*hex="0123456789ABCDEF";std::string o;for(int i=0;i<5;i++)for(int j=28;j>=0;j-=4)o+=hex[(h[i]>>j)&15];return o;}
}} // namespace pro, mewpaw
