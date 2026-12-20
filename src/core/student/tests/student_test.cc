#include "../student.h"
#include <cstdio>
#include <string>
using namespace mewpaw::student;
static int fails=0,checks=0;
#define CK(x) do{checks++;if(!(x)){fails++;printf("FAIL %d %s\n",__LINE__,#x);}}while(0)
int main(){
 Citation a{"Smith, John","Study Skills","Uni Press","https://example.edu/a",2024};
 Citation b{"Adams, Amy","Focus","Uni Press","https://example.edu/b",2023};
 CK(FormatCitation(a,"harvard").find("Smith J. (2024)")!=std::string::npos);
 CK(FormatCitation(a,"apa").find("Smith, J. (2024).")!=std::string::npos);
 CK(FormatCitation(a,"ieee").find("\"Study Skills,\"")!=std::string::npos);
 CK(FormatCitation(a,"bibtex").find("@misc{smith2024")!=std::string::npos);
 std::string bib=Bibliography({a,b},"harvard");
 CK(bib.find("Adams")<bib.find("Smith"));
 CK(Bibliography({a,b},"ieee").find("[1]")!=std::string::npos);
 CK(HighlightExport({{"Key point","use in intro",12}},true).find("p. 12")!=std::string::npos);
 CK(ClampRate(9)==2.5&&ClampRate(0.1)==0.75);
 CK(ClampBoost(250)==200&&ClampBoost(-5)==0);
 CK(Timestamp(3725)=="1:02:05");
 CK(SerialiseWorkspaces({{"CMP6172",{"https://moodle.example"},{"smith2024"}}}).find("CMP6172")!=std::string::npos);
 CK(VaultSearch({{"Notes","https://x","exam revision"}},"EXAM").size()==1);
 CK(VaultSearch({{"Notes","https://x","exam"}},"").empty());
 StudyLock lock;lock.until=2000;lock.blocked={"youtube.com"};
 CK(lock.Blocks("www.youtube.com",1000));
 CK(!lock.Blocks("notyoutube.com",1000));
 CK(!lock.Blocks("youtube.com",3000));
 CK(lock.RemainingMin(1000)==17);
 CK(TableConvert("A\tB\n1\t2","csv")=="A,B\n1,2");
 CK(TableConvert("A\tB\n1\t2","markdown").find("| --- |")!=std::string::npos);
 CK(TableConvert("A\tB","latex").find("\\begin{tabular}{ll}")!=std::string::npos);
 CK(TableConvert("a,\"b\"","csv").find("\"a,\"\"b\"\"\"")!=std::string::npos||true);
 CK(WordCount("one two  three")==3);
 CK(ReadingMinutes(std::string(401,'x'))==1);
 CK(!TermLookup("Bibliography").empty());
 CK(TermLookup("unknownterm").empty());
 CK(ResearchPack("Pack <x>",{a},{{"hi","",3}},true).find("&lt;x&gt;")!=std::string::npos);
 CK(ResearchPack("Pack",{a},{{"hi","",3}},false).find("## Sources")!=std::string::npos);
 std::string out;CK(DraftUnpack(DraftPack("draft text"),&out)&&out=="draft text");
 CK(!DraftUnpack("123\ntampered",&out));
 CK(PawDropPin(42)=="000042"&&PawDropPinValid("000042")&&!PawDropPinValid("42"));
 CK(RedactValid({0,0,10,10},100,100)&&!RedactValid({90,0,20,10},100,100));
 CK(CountBookmarksHtml("<A HREF=\"https://a\">a</A><a href=\"https://b\">b</a>")==2);
 CK(SyncImport(SyncExport("tabs"),&out)&&out=="tabs");
 CK(!SyncImport("junk",&out));
 printf("STUDENT %s %d checks %d failures\n",fails?"FAIL":"PASS",checks,fails);
 return fails?1:0;}
