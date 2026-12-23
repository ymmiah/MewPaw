#include "../downloads.h"
#include <cassert>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <string>
int main() {
  int n = 0;
  auto check = [&](bool ok) { assert(ok); n++; };
  // Segment planning covers exactly, no gaps/overlaps.
  auto segs = mewpaw::PlanSegments(100 * 1024 * 1024, 8);
  check(segs.size() == 8);
  int64_t expect = 0;
  for (auto& s : segs) { check(s.start == expect); expect = s.end + 1; }
  check(expect == 100 * 1024 * 1024);
  check(mewpaw::PlanSegments(500, 8).size() == 1);
  check(mewpaw::PlanSegments(-1, 8).size() == 1);
  check(mewpaw::CategoryOf("setup.exe") == "Programs");
  check(mewpaw::CategoryOf("film.MP4?x=1") == "Media");
  check(mewpaw::CategoryOf("report.pdf") == "Documents");
  check(mewpaw::DedupeName("a.pdf", {"a.pdf", "a (2).pdf"}) == "a (3).pdf");
  check(mewpaw::RetryDelaySeconds(0) == 2);
  check(mewpaw::RetryDelaySeconds(99) == 60);
  check(mewpaw::InScheduleWindow(3, 22, 6));    // overnight
  check(!mewpaw::InScheduleWindow(12, 22, 6));
  check(mewpaw::InScheduleWindow(12, -1, -1));
  // Quarantine.
  auto q1 = mewpaw::QuarantineCheck("invoice.pdf.exe", "MZ....", "");
  check(q1.verdict == "danger");
  auto q2 = mewpaw::QuarantineCheck("photo.jpg", "MZ....", "");
  check(q2.verdict == "danger");
  auto q3 = mewpaw::QuarantineCheck("doc.pdf", "<html><script>x</script>", "");
  check(q3.verdict == "danger");
  std::string zip = std::string("PK\x03\x04", 4) + "word/vbaProject.bin";
  auto q4 = mewpaw::QuarantineCheck("letter.docx", zip, "");
  check(q4.verdict == "caution");
  auto q5 = mewpaw::QuarantineCheck("notes.txt", "hello", "");
  check(q5.verdict == "clean" && q5.sha256.size() == 64);
  auto q6 = mewpaw::QuarantineCheck("notes.txt", "hello",
                                     std::string(64, '0'));
  check(q6.verdict == "danger");  // hash mismatch
  auto q7 = mewpaw::QuarantineCheck("setup.exe", "MZ....", "");
  check(q7.verdict == "caution");
  // HLS master with audio + subtitles.
  std::string master =
      "#EXTM3U\n"
      "#EXT-X-MEDIA:TYPE=AUDIO,GROUP-ID=\"a\",NAME=\"English\","
      "LANGUAGE=\"en\",URI=\"audio/en.m3u8\"\n"
      "#EXT-X-MEDIA:TYPE=SUBTITLES,GROUP-ID=\"s\",NAME=\"Subs\","
      "LANGUAGE=\"en\",URI=\"subs/en.m3u8\"\n"
      "#EXT-X-STREAM-INF:BANDWIDTH=800000,RESOLUTION=640x360\n360/index.m3u8\n"
      "#EXT-X-STREAM-INF:BANDWIDTH=2500000,RESOLUTION=1280x720\n720/index.m3u8\n";
  auto pl = mewpaw::ParseHls(master, "https://cdn.example.com/v/master.m3u8");
  check(pl.ok && !pl.is_protected && pl.variants.size() == 4);
  check(pl.variants[0].label.find("720p") == 0);  // best first
  bool has_audio = false, has_subs = false;
  for (auto& v : pl.variants) {
    if (v.kind == "audio") has_audio = true;
    if (v.kind == "subtitles") has_subs = true;
    check(v.url.rfind("https://cdn.example.com/v/", 0) == 0);
  }
  check(has_audio && has_subs);
  // HLS media playlist + protected refusal.
  auto media = mewpaw::ParseHls(
      "#EXTM3U\n#EXTINF:6,\nseg1.ts\n#EXTINF:6,\nseg2.ts\n",
      "https://cdn.example.com/v/720/index.m3u8");
  check(media.segments.size() == 2);
  check(media.segments[0] == "https://cdn.example.com/v/720/seg1.ts");
  auto prot = mewpaw::ParseHls(
      "#EXTM3U\n#EXT-X-KEY:METHOD=AES-128,URI=\"key.bin\"\n#EXTINF:6,\nseg1.ts\n",
      "https://cdn.example.com/v/index.m3u8");
  check(prot.is_protected);
  auto clear = mewpaw::ParseHls(
      "#EXTM3U\n#EXT-X-KEY:METHOD=NONE\n#EXTINF:6,\nseg1.ts\n",
      "https://cdn.example.com/v/index.m3u8");
  check(!clear.is_protected);
  // DASH protected + clear.
  auto dash_prot = mewpaw::ParseDash(
      "<MPD><Period><AdaptationSet><ContentProtection/></AdaptationSet>"
      "</Period></MPD>", "https://cdn.example.com/manifest.mpd");
  check(dash_prot.is_protected);
  std::string dash =
      "<MPD><Period><AdaptationSet>"
      "<SegmentTemplate media=\"seg-$Number$.m4s\" "
      "initialization=\"init.mp4\" startNumber=\"1\">"
      "<SegmentTimeline><S t=\"0\" d=\"6000\" r=\"2\"/></SegmentTimeline>"
      "</SegmentTemplate>"
      "<Representation bandwidth=\"1500000\" width=\"1280\" height=\"720\"/>"
      "</AdaptationSet></Period></MPD>";
  auto dash_pl = mewpaw::ParseDash(dash, "https://cdn.example.com/v/manifest.mpd");
  check(dash_pl.ok && !dash_pl.is_protected && dash_pl.variants.size() == 1);
  std::string init;
  auto urls = mewpaw::DashSegmentUrls(dash, "https://cdn.example.com/v/manifest.mpd", &init);
  check(urls.size() == 3 && init == "https://cdn.example.com/v/init.mp4");
  // D21: unterminated tags terminate, repeats cannot overflow.
  auto dash_unterm = mewpaw::ParseDash(
      "<MPD><Representation bandwidth=\"1\"",
      "https://cdn.example.com/manifest.mpd");
  check(!dash_unterm.ok);
  std::string dash_s_unterm =
      "<MPD><SegmentTemplate media=\"seg-$Number$.m4s\" "
      "initialization=\"init.mp4\" startNumber=\"1\">"
      "<SegmentTimeline><S t=\"0\" d=\"6000\"";
  check(mewpaw::DashSegmentUrls(
            dash_s_unterm, "https://cdn.example.com/v/manifest.mpd",
            &init).empty());
  std::string dash_s_huge =
      "<MPD><SegmentTemplate media=\"seg-$Number$.m4s\" "
      "initialization=\"init.mp4\" startNumber=\"1\">"
      "<SegmentTimeline><S t=\"0\" d=\"6000\" r=\"2000000000\"/>"
      "</SegmentTimeline></SegmentTemplate></MPD>";
  check(mewpaw::DashSegmentUrls(
            dash_s_huge, "https://cdn.example.com/v/manifest.mpd",
            &init).empty());
  {
    std::string many = "<MPD>";
    for (int i = 0; i < 10001; i++)
      many += "<Representation bandwidth=\"1\"/>";
    many += "</MPD>";
    auto bounded = mewpaw::ParseDash(
        many, "https://cdn.example.com/manifest.mpd");
    check(bounded.variants.size() <= 10000);
  }
  check(mewpaw::LooksLikeStream("https://x/a.m3u8?token=1"));
  check(mewpaw::LooksLikeMediaFile("https://x/a.mp4"));

  // v2: category rules, import/export, ETA, mirrors, bulk.
  check(mewpaw::CategoryWithRules("book.epub","epub=Documents")=="Documents");
  check(mewpaw::CategoryWithRules("a.iso","epub=Documents")=="Programs");
  check(mewpaw::CategoryWithRules("a.epub","epub=../evil")=="Other");
  auto imp=mewpaw::ParseImportList("https://x/a.zip\n# note\nhttps://x/a.zip\nfile:///etc/passwd\nhttps://y/b.pdf \n");
  check(imp.size()==2);
  check(mewpaw::ExportList(imp)=="https://x/a.zip\nhttps://y/b.pdf\n");
  check(mewpaw::EtaSeconds(50,150,10)==11);
  check(mewpaw::EtaSeconds(150,150,10)==-1);
  check(mewpaw::MirrorUrl("https://a/f",{"https://b/f","https://c/f"},0)=="https://a/f");
  check(mewpaw::MirrorUrl("https://a/f",{"https://b/f","https://c/f"},2)=="https://c/f");
  check(mewpaw::MirrorUrl("https://a/f",{"https://b/f"},5)=="https://b/f");
  check(mewpaw::BulkApplies("pause","downloading")&&!mewpaw::BulkApplies("pause","done"));
  check(mewpaw::BulkApplies("clear-done","done")&&!mewpaw::BulkApplies("cancel","quarantine"));

  // D18: quarantine identity must be contained + carry a real hash.
  check(mewpaw::QuarantineIdentityValid("/data/quarantine/a-dl1", "/data/quarantine",
                                        std::string(64, 'a')));
  check(!mewpaw::QuarantineIdentityValid("", "/data/quarantine", std::string(64, 'a')));
  check(!mewpaw::QuarantineIdentityValid("/data/quarantine/a-dl1", "/data/quarantine", ""));
  check(!mewpaw::QuarantineIdentityValid("/etc/passwd", "/data/quarantine",
                                         std::string(64, 'a')));
  check(!mewpaw::QuarantineIdentityValid("/data/quarantine/../state.txt",
                                         "/data/quarantine", std::string(64, 'a')));
  check(!mewpaw::QuarantineIdentityValid("/data/quarantine/sub/a", "/data/quarantine",
                                         std::string(64, 'a')));
  check(!mewpaw::QuarantineIdentityValid("/data/quarantine/a", "/data/quarantine",
                                         std::string(64, 'A')));  // lowercase hex only

  // D27: verified release - failure reported, source retained, no dest.
  {
    namespace fs = std::filesystem;
    std::error_code ec;
    fs::path dir = fs::temp_directory_path(ec) / "mewpaw-dl-test-E";
    fs::remove_all(dir, ec);
    fs::create_directories(dir, ec);
    auto write_file = [](const fs::path& p, const std::string& body) {
      std::ofstream out(p, std::ios::binary);
      out << body;
    };
    std::string src = (dir / "src.bin").string();
    std::string dest = (dir / "dest.bin").string();
    write_file(src, "checked bytes");
    std::string real_sha = mewpaw::dl::StreamSha256File(src);
    check(real_sha.size() == 64);
    check(!mewpaw::ReleaseQuarantineFile((dir / "nope").string(), dest,
                                         std::string(64, 'a')));
    check(!mewpaw::dl::PathExists(dest));
    // Wrong expected hash: refused before touching anything.
    check(!mewpaw::ReleaseQuarantineFile(src, dest, std::string(64, '0')));
    check(mewpaw::dl::PathExists(src) && !mewpaw::dl::PathExists(dest));
    // Dest in a missing directory (copy path): false, source retained.
    check(!mewpaw::ReleaseQuarantineFile(
        src, (dir / "missing" / "x").string(), real_sha, true));
    check(mewpaw::dl::PathExists(src));
    check(!mewpaw::dl::PathExists((dir / "missing" / "x.releasing").string()));
    // Copy path (forced): verified dest, source removed, no partial left.
    check(mewpaw::ReleaseQuarantineFile(src, dest, real_sha, true));
    check(!mewpaw::dl::PathExists(src));
    check(!mewpaw::dl::PathExists(dest + ".releasing"));
    check(mewpaw::dl::StreamSha256File(dest) == real_sha);
    // Rename path: same guarantees.
    std::string src2 = (dir / "src2.bin").string();
    std::string dest2 = (dir / "dest2.bin").string();
    write_file(src2, "rename me");
    std::string sha2 = mewpaw::dl::StreamSha256File(src2);
    check(mewpaw::ReleaseQuarantineFile(src2, dest2, sha2));
    check(!mewpaw::dl::PathExists(src2));
    check(mewpaw::dl::StreamSha256File(dest2) == sha2);
    fs::remove_all(dir, ec);
  }
  printf("DOWNLOADS TESTS %d/%d passed\n", n, n);
  return 0;
}
