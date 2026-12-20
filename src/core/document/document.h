#pragma once
#include <algorithm>
#include <cctype>
#include <cstdlib>
#include <string>
#include <vector>
namespace mewpaw::doc {
inline std::string Low(std::string s){for(char&c:s)c=tolower((unsigned char)c);return s;}
inline std::string FormatOf(const std::string& n){auto p=n.find_last_of('.');if(p==std::string::npos)return "";std::string e=Low(n.substr(p+1));auto q=e.find_first_of("?#");if(q!=std::string::npos)e=e.substr(0,q);
 return (e=="pdf"||e=="docx"||e=="xlsx"||e=="pptx"||e=="md"||e=="txt")?e:"";}
inline bool Supported(const std::string& n){return !FormatOf(n).empty();}
inline bool IsOffice(const std::string& n){auto f=FormatOf(n);return f=="docx"||f=="xlsx"||f=="pptx";}
inline std::string OfficePart(const std::string& f){return f=="docx"?"word/document.xml":f=="xlsx"?"xl/sharedStrings.xml":"ppt/slides/slide1.xml";}
struct Annotation{int page=1;std::string kind,text;bool permanent=false;};
struct DocState{std::string name,format;int pages=1;std::vector<Annotation> notes;std::string signature;
 void Add(int p,const std::string&k,const std::string&t){notes.push_back({std::max(1,p),k,t,k=="redaction"});}
 std::string ExportHighlights()const{std::string o;for(auto&a:notes)if(a.kind=="highlight"||a.kind=="note")o+="p."+std::to_string(a.page)+" ["+a.kind+"] "+a.text+"\n";return o;}
 int Redactions()const{int n=0;for(auto&a:notes)if(a.permanent)n++;return n;}};
inline std::vector<int> ParsePages(const std::string& s,int total){
 std::vector<int> out;std::string cur;auto flush=[&]{if(cur.empty())return;auto d=cur.find('-');
  if(d==std::string::npos){int p=atoi(cur.c_str());if(p>=1&&p<=total)out.push_back(p);}
  else{int a=atoi(cur.substr(0,d).c_str()),b=atoi(cur.substr(d+1).c_str());int step=a<=b?1:-1;
   for(int p=a;p!=b+step;p+=step)if(p>=1&&p<=total)out.push_back(p);}cur.clear();};
 for(char c:s){if(c==','||c==' ')flush();else cur+=c;}flush();
 if(out.empty()){for(int i=1;i<=total;i++)out.push_back(i);}
 return out;}
inline std::vector<int> Reorder(std::vector<int> p,int from,int to){
 if(from<0||to<0||from>=(int)p.size()||to>=(int)p.size()){return p;}
 int v=p[from];p.erase(p.begin()+from);p.insert(p.begin()+to,v);return p;}
inline std::vector<int> DeletePages(std::vector<int> p,const std::vector<int>& del){
 p.erase(std::remove_if(p.begin(),p.end(),[&](int x){return std::find(del.begin(),del.end(),x)!=del.end();}),p.end());return p;}
inline std::vector<std::vector<int>> Split(const std::vector<int>& p,int at){
 if(at<=0||at>=(int)p.size()){return {p};}
 return {{p.begin(),p.begin()+at},{p.begin()+at,p.end()}};}
inline std::vector<int> MergePages(std::vector<int> a,const std::vector<int>& b){a.insert(a.end(),b.begin(),b.end());return a;}
struct PrintPlan{std::vector<int> pages;int per_sheet=1;bool booklet=false,strip_headers=true,ink_saver=false,page_numbers=false;
 std::string watermark;int margin_mm=10;bool password=false;
 int Sheets()const{if(pages.empty())return 0;int n=booklet?2:std::max(1,per_sheet);return (int)((pages.size()+n-1)/n);}
 std::vector<int> BookletOrder()const{std::vector<int> p=pages;while(p.size()%4)p.push_back(0);std::vector<int> o;
  for(size_t i=0;i<p.size()/2;i+=2){o.push_back(p[p.size()-1-i]);o.push_back(p[i]);o.push_back(p[i+1]);o.push_back(p[p.size()-2-i]);}return o;}
 std::string Summary()const{return std::to_string(pages.size())+" pages on "+std::to_string(Sheets())+" sheets, margins "+
  std::to_string(margin_mm)+"mm"+(ink_saver?", ink-saver B&W":"")+(strip_headers?", no URL/date headers":"")+
  (watermark.empty()?"":", watermark")+ (password?", password-protected PDF":"");}};
inline std::string CleanCopy(std::string s){std::string o;bool sp=false;
 for(char c:s){if(c=='\r')continue;if(c==' '||c=='\t'){if(!sp)o+=c;sp=true;}else{o+=c;sp=false;}}return o;}
inline std::vector<std::string> Outline(const std::string& text){std::vector<std::string> o;std::string line;
 auto flush=[&]{std::string t=line;line.clear();size_t i=t.find_first_not_of(" #\t");if(i==std::string::npos)return;
  if(t[i]=='#'||(t.size()<90&&t.find('.')==std::string::npos&&isupper((unsigned char)t[i])))o.push_back(t.substr(i));};
 for(char c:text){if(c=='\n')flush();else line+=c;}flush();return o;}
inline int SearchCount(const std::string& text,const std::string& q){if(q.empty())return 0;std::string a=Low(text),b=Low(q);int n=0;size_t p=0;
 while((p=a.find(b,p))!=std::string::npos){n++;p+=b.size();}return n;}
inline size_t StreamChunk(size_t total,size_t offset,size_t cap=262144){return offset>=total?0:std::min(cap,total-offset);}
inline bool RemoveBlock(const std::string& kind){return kind=="ad"||kind=="sidebar"||kind=="header"||kind=="comments"||kind=="blank";}
}
