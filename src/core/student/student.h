// PAW-11 Student Suite + Daily-Driver Productivity core.
// Own zero-dependency C++17 (cost 0, no licence risk). Research:
// citation managers / reference suites and cloud study tools were
// rejected for size, licence and because student text must not
// leave the device; every format below is plain text the user can
// copy into Word, Moodle or a group pack. No network, no account.
#pragma once
#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstdint>
#include <map>
#include <string>
#include <vector>
namespace mewpaw::student {
inline std::string Trim(const std::string& s){size_t a=0,b=s.size();
  while(a<b&&isspace((unsigned char)s[a]))a++;
  while(b>a&&isspace((unsigned char)s[b-1]))b--;
  return s.substr(a,b-a);}
inline std::string Lower(std::string s){for(char&c:s)c=tolower((unsigned char)c);return s;}
inline std::string HtmlEscape(const std::string& s){std::string o;
  for(char c:s){if(c=='&')o+="&amp;";else if(c=='<')o+="&lt;";
    else if(c=='>')o+="&gt;";else if(c=='"')o+="&quot;";else o+=c;}return o;}
inline std::vector<std::string> Split(const std::string& s,char d){
  std::vector<std::string> o;size_t i=0;
  while(i<=s.size()){size_t j=s.find(d,i);
    o.push_back(s.substr(i,j==std::string::npos?s.size()-i:j-i));
    if(j==std::string::npos)break;
    i=j+1;}return o;}
// ---- Citation Grabber + Bibliography Builder ----
struct Citation{std::string author,title,publisher,url;int year=0;};
inline std::string Surname(const std::string& a){
  std::string t=Trim(a);size_t c=t.find(',');
  if(c!=std::string::npos)return Trim(t.substr(0,c));
  size_t sp=t.rfind(' ');return sp==std::string::npos?t:t.substr(sp+1);}
inline std::string Initials(const std::string& a){
  std::string o;for(auto&w:Split(Trim(a),' ')){
    if(w.empty()||w.back()==',')continue;
    if(w==Surname(a))continue;
    o+=toupper((unsigned char)w[0]);o+=". ";}
  return Trim(o);}
inline std::string BibKey(const Citation& c){
  std::string k=Lower(Surname(c.author));
  std::string o;for(char ch:k)if(isalnum((unsigned char)ch))o+=ch;
  return o+(c.year?std::to_string(c.year):std::string("nd"));}
inline std::string FormatCitation(const Citation& c,const std::string& style){
  std::string y=c.year?std::to_string(c.year):"n.d.";
  std::string sur=Surname(c.author),ini=Initials(c.author);
  if(style=="apa")return sur+(ini.empty()?"":", "+ini)+" ("+y+"). "+c.title+"."+
    (c.publisher.empty()?"":" "+c.publisher+".")+(c.url.empty()?"":" "+c.url);
  if(style=="ieee")return (ini.empty()?"":ini+" ")+sur+", \""+c.title+",\" "+
    (c.publisher.empty()?"":c.publisher+", ")+y+"."+(c.url.empty()?"":" [Online]. Available: "+c.url);
  if(style=="bibtex")return "@misc{"+BibKey(c)+",\n  author = {"+c.author+"},\n  title = {"+c.title+"},\n  year = {"+y+"}"+
    (c.publisher.empty()?"":",\n  publisher = {"+c.publisher+"}")+
    (c.url.empty()?"":",\n  url = {"+c.url+"}")+"\n}";
  // Harvard (default)
  return sur+(ini.empty()?"":" "+ini)+" ("+y+") "+c.title+"."+
    (c.publisher.empty()?"":" "+c.publisher+".")+
    (c.url.empty()?"":" Available at: "+c.url+" (Accessed: today).");}
inline std::string Bibliography(std::vector<Citation> v,const std::string& style){
  std::sort(v.begin(),v.end(),[](const Citation&a,const Citation&b){
    std::string x=Lower(Surname(a.author)),y=Lower(Surname(b.author));
    return x!=y?x<y:a.year<b.year;});
  std::string o;for(size_t i=0;i<v.size();i++){
    if(style=="ieee")o+="["+std::to_string(i+1)+"] ";
    o+=FormatCitation(v[i],style);if(i+1<v.size())o+="\n\n";}
  return o;}
// ---- Annotator highlight export ----
struct Highlight{std::string text,note;int page=0;};
inline std::string HighlightExport(const std::vector<Highlight>& v,bool markdown){
  std::string o;for(auto&h:v){
    o+=markdown?"> ":"\"";o+=h.text;o+=markdown?"\n":"\"\n";
    if(h.page>0)o+=(markdown?"— p. ":"(p. ")+std::to_string(h.page)+(markdown?"\n":")\n");
    if(!h.note.empty())o+=(markdown?"Note: ":"Note: ")+h.note+"\n";
    o+="\n";}return Trim(o);}
// ---- Lecture PiP / audio ----
inline double ClampRate(double r){return std::max(0.75,std::min(2.5,r));}
inline int ClampBoost(int pct){return std::max(0,std::min(200,pct));}
inline std::string Timestamp(int sec){if(sec<0)sec=0;
  char b[16];snprintf(b,sizeof b,"%d:%02d:%02d",sec/3600,(sec/60)%60,sec%60);
  return b;}
// ---- Workspaces / session snapshots / offline vault ----
struct Workspace{std::string name;std::vector<std::string> tabs,citations;};
inline std::string SerialiseWorkspaces(const std::vector<Workspace>& v){
  std::string o;for(auto&w:v){o+=w.name+"\t";
    for(size_t i=0;i<w.tabs.size();i++){if(i)o+=",";o+=w.tabs[i];}
    o+="\t";for(size_t i=0;i<w.citations.size();i++){if(i)o+=",";o+=w.citations[i];}
    o+="\n";}return o;}
struct VaultPage{std::string title,url,text;};
inline std::vector<int> VaultSearch(const std::vector<VaultPage>& v,
    const std::string& q){
  std::vector<int> o;std::string needle=Lower(Trim(q));
  if(needle.empty())return o;
  for(size_t i=0;i<v.size();i++)
    if(Lower(v[i].title+" "+v[i].url+" "+v[i].text).find(needle)!=std::string::npos)
      o.push_back((int)i);
  return o;}
// ---- Deep Study Lock / Focus Shield ----
struct StudyLock{int64_t until=0;std::vector<std::string> blocked;
  bool Active(int64_t now)const{return until>now;}
  int RemainingMin(int64_t now)const{
    return Active(now)?(int)((until-now+59)/60):0;}
  bool Blocks(const std::string& host,int64_t now)const{
    if(!Active(now))return false;
    std::string h=Lower(host);
    for(auto&b:blocked){std::string x=Lower(Trim(b));
      if(!x.empty()&&(h==x||(h.size()>x.size()&&
        h.compare(h.size()-x.size(),x.size(),x)==0&&
        h[h.size()-x.size()-1]=='.')))return true;}
    return false;}};
// ---- Table / Code / Formula copier ----
inline std::string TableConvert(const std::string& tsv,const std::string& fmt){
  auto rows=Split(Trim(tsv),'\n');std::string o;
  if(fmt=="raw")return tsv;
  if(fmt=="latex"){o="\\begin{tabular}{";
    size_t cols=rows.empty()?0:Split(rows[0],'\t').size();
    for(size_t i=0;i<cols;i++)o+="l";
    o+="}\n";
    for(auto&r:rows){auto c=Split(r,'\t');
      for(size_t i=0;i<c.size();i++){if(i)o+=" & ";o+=Trim(c[i]);}
      o+=" \\\\\n";}
    return o+"\\end{tabular}";}
  for(size_t r=0;r<rows.size();r++){auto c=Split(rows[r],'\t');
    if(fmt=="csv"){for(size_t i=0;i<c.size();i++){if(i)o+=",";
        std::string x=Trim(c[i]);
        if(x.find(',')!=std::string::npos||x.find('"')!=std::string::npos){
          o+="\"";for(char ch:x){if(ch=='"')o+="\"\"";else o+=ch;}o+="\"";}
        else o+=x;}o+="\n";}
    else{ // markdown
      o+="|";for(auto&x:c)o+=" "+Trim(x)+" |";o+="\n";
      if(r==0){o+="|";for(size_t i=0;i<c.size();i++)o+=" --- |";o+="\n";}}}
  return Trim(o);}
// ---- Smart Study Reader ----
inline int WordCount(const std::string& s){int n=0;bool in=false;
  for(char c:s){if(isspace((unsigned char)c))in=false;
    else if(!in){in=true;n++;}}return n;}
inline int ReadingMinutes(const std::string& s,int wpm=200){
  if(wpm<=0)wpm=200;
  int w=WordCount(s);
  return w?(w+wpm-1)/wpm:0;}
// ---- Term lookup (local glossary, no network) ----
inline std::string TermLookup(const std::string& term){
  static const std::map<std::string,std::string> g={
   {"harvard referencing","Author-date citation style: Surname (Year) in text, full list at the end."},
   {"bibliography","Alphabetical list of every source used, in one consistent style."},
   {"plagiarism","Presenting another person's work or words as your own without credit."},
   {"critical analysis","Weighing evidence for and against, not just describing it."},
   {"methodology","The justified approach used to collect and analyse evidence."},
   {"abstract","Short summary of the whole piece: aim, method, findings, conclusion."},
   {"appendix","Supporting material placed after the main text and references."},
   {"peer review","Checking of research by other experts before publication."}};
  auto it=g.find(Lower(Trim(term)));
  return it==g.end()?"":it->second;}
// ---- Research Pack export ----
inline std::string ResearchPack(const std::string& title,
    const std::vector<Citation>& cites,const std::vector<Highlight>& hl,
    bool html){
  if(html)return "<!doctype html><title>"+HtmlEscape(title)+"</title><h1>"+
    HtmlEscape(title)+"</h1><h2>Sources</h2><pre>"+
    HtmlEscape(Bibliography(cites,"harvard"))+"</pre><h2>Highlights</h2><pre>"+
    HtmlEscape(HighlightExport(hl,false))+"</pre>";
  return "# "+title+"\n\n## Sources\n\n"+Bibliography(cites,"harvard")+
    "\n\n## Highlights\n\n"+HighlightExport(hl,true);}
// ---- Draft recovery (checksum-guarded local blob) ----
inline uint32_t Checksum(const std::string& s){uint32_t h=2166136261u;
  for(unsigned char c:s){h^=c;h*=16777619u;}return h;}
inline std::string DraftPack(const std::string& draft){
  return std::to_string(Checksum(draft))+"\n"+draft;}
inline bool DraftUnpack(const std::string& blob,std::string* out){
  size_t n=blob.find('\n');if(n==std::string::npos)return false;
  std::string body=blob.substr(n+1);
  if(std::to_string(Checksum(body))!=blob.substr(0,n))return false;
  if(out)*out=body;
  return true;}
// ---- PawDrop PIN + payload (local LAN, no account) ----
inline std::string PawDropPin(uint32_t seed){
  char b[8];snprintf(b,sizeof b,"%06u",seed%1000000u);return b;}
inline bool PawDropPinValid(const std::string& pin){
  if(pin.size()!=6)return false;
  for(char c:pin)if(!isdigit((unsigned char)c))return false;
  return true;}
// ---- Capture & privacy redact plan ----
struct RedactBox{int x,y,w,h;};
inline bool RedactValid(const RedactBox& b,int page_w,int page_h){
  return b.x>=0&&b.y>=0&&b.w>0&&b.h>0&&b.x+b.w<=page_w&&b.y+b.h<=page_h;}
// ---- Migration wizard: bookmark HTML from any browser ----
inline int CountBookmarksHtml(const std::string& html){
  std::string h=Lower(html);int n=0;size_t i=0;
  while((i=h.find("<a ",i))!=std::string::npos){
    if(h.find("href=",i)!=std::string::npos)n++;
    i+=3;}
  return n;}
inline const char* MigrationBrowsers(){
  return "Chrome, Brave, Edge, Firefox (bookmark HTML export)";}
// ---- No-account sync blob via user's own storage ----
inline std::string SyncExport(const std::string& payload){
  return "MEWPAW-SYNC-1\n"+DraftPack(payload);}
inline bool SyncImport(const std::string& blob,std::string* out){
  const std::string head="MEWPAW-SYNC-1\n";
  if(blob.rfind(head,0)!=0)return false;
  return DraftUnpack(blob.substr(head.size()),out);}
}  // namespace mewpaw::student
