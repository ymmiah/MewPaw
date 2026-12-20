#include "../document.h"
#include <cstdio>
static int f=0,n=0;static void T(bool x,const char*m){n++;if(!x){f++;printf("FAIL %s\n",m);}}
int main(){using namespace mewpaw::doc;
 T(FormatOf("a.PDF")=="pdf","pdf");T(Supported("x.docx")&&Supported("x.xlsx")&&Supported("x.pptx")&&Supported("x.md")&&Supported("x.txt"),"formats");
 T(!Supported("x.exe"),"reject");T(OfficePart("docx")=="word/document.xml","part");
 DocState d;d.pages=5;d.Add(2,"highlight","key");d.Add(3,"redaction","secret");d.Add(2,"note","check");
 T(d.ExportHighlights().find("key")!=std::string::npos,"export");T(d.Redactions()==1,"redact");
 T(ParsePages("1,3-5",5)==std::vector<int>({1,3,4,5}),"parse");T(ParsePages("",3).size()==3,"all");
 T(Reorder({1,2,3},0,2)==std::vector<int>({2,3,1}),"reorder");T(DeletePages({1,2,3},{2})==std::vector<int>({1,3}),"delete");
 T(Split({1,2,3,4},2).size()==2,"split");T(MergePages({1},{2}).size()==2,"merge");
 PrintPlan p;p.pages={1,2,3,4,5};p.per_sheet=2;T(p.Sheets()==3,"2up");p.per_sheet=4;T(p.Sheets()==2,"4up");
 p.booklet=true;T(p.BookletOrder().size()==8,"booklet");T(p.Summary().find("5 pages")!=std::string::npos,"summary");
 T(CleanCopy("a  \t b")=="a b","clean");T(Outline("# Title\nbody\nNext Head\n").size()>=2,"outline");
 T(SearchCount("Cat cat CAT","cat")==3,"search");T(StreamChunk(1000000,0)==262144&&StreamChunk(10,20)==0,"stream");
 T(RemoveBlock("ad")&&RemoveBlock("blank")&&!RemoveBlock("article"),"blocks");
 printf("DOC %s %d checks %d failures\n",f?"FAIL":"PASS",n,f);return f?1:0;}
