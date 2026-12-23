// Library + sync tests: bookmarks/history/suggestions/session/merge,
// encrypted sync blob, private never recorded, tombstones.
#include <cstdio>
#include <string>
#include "../sync.h"

static int passed = 0, failed = 0;
#define CHECK(cond, name) do { \
  if (cond) { passed++; } else { failed++; \
    printf("FAIL %s (line %d)\n", name, __LINE__); } } while (0)

int main() {
  using namespace mewpaw;
  Library a; a.device_id = "dev-a";
  auto* b1 = a.AddBookmark("https://example.com/", "Example", "Work", 100);
  CHECK(b1 != nullptr, "add bookmark");
  a.AddBookmark("https://example.com/", "Example v2", "Work", 110);
  CHECK(a.bookmarks.size() == 1, "dedupe same url+folder");
  CHECK(a.bookmarks[0].title == "Example v2", "dedupe updates title");
  a.AddBookmark("https://news.example.org/story", "News", "Reading", 120);
  CHECK(a.AddBookmark("javascript:alert(1)", "x", "Work", 130) == nullptr,
        "non-web bookmark refused");
  CHECK(a.Folders().size() == 2, "folders listed");
  CHECK(a.SearchBookmarks("example.com").size() == 1, "bookmark search");
  CHECK(a.SearchBookmarks("", "Reading").size() == 1, "folder filter");
  CHECK(a.IsBookmarked("https://example.com/"), "is bookmarked");

  // Import/export round trip incl. escaping + folder.
  std::string html = a.ExportBookmarksHtml();
  Library imp; imp.device_id = "dev-i";
  int n = imp.ImportBookmarksHtml(html, 200);
  CHECK(n == 2, "import count");
  CHECK(imp.SearchBookmarks("", "Work").size() == 1, "import folder kept");
  Library evil;
  evil.ImportBookmarksHtml(
      "<DT><A HREF=\"javascript:alert(1)\">x</A>"
      "<DT><A HREF=\"https://ok.example/\">ok</A>", 200);
  CHECK(evil.bookmarks.size() == 1, "import refuses javascript:");

  // History: private never recorded, counts, clear tombstones.
  a.RecordHistory("https://example.com/", "Example", 300, false);
  a.RecordHistory("https://example.com/", "Example", 310, false);
  a.RecordHistory("https://secret.example/", "Secret", 320, true);
  a.RecordHistory("file:///etc/passwd", "x", 330, false);
  CHECK(a.history.size() == 1, "private/file never in history");
  CHECK(a.history[0].count == 2, "history count");
  CHECK(a.SearchHistory("exam").size() == 1, "history search");

  // Suggestions: bookmark beats history, deduped.
  a.RecordHistory("https://example.org/", "Example Org", 340, false);
  auto sug = a.Suggest("exam");
  CHECK(!sug.empty() && sug[0].kind == "bookmark", "bookmark first");
  bool dup = false;
  for (size_t i = 0; i < sug.size(); i++)
    for (size_t j = i + 1; j < sug.size(); j++)
      if (sug[i].url == sug[j].url) dup = true;
  CHECK(!dup, "suggestions deduped");

  // Session restore excludes non-web.
  a.SaveSession({"https://a.example/", "file:///x", "https://b.example/"}, 5);
  CHECK(a.session_tabs.size() == 2 && a.session_active == 1,
        "session saved clamped");

  // Serialise/parse round trip.
  Library rt;
  CHECK(rt.Parse(a.Serialize()), "parse ok");
  CHECK(rt.bookmarks.size() == a.bookmarks.size() &&
        rt.history.size() == a.history.size() &&
        rt.session_tabs.size() == 2, "round trip counts");
  CHECK(!rt.Parse("garbage"), "garbage refused");

  // Merge: LWW + tombstone wins, cleared history not resurrected.
  Library peer = a;  // peer snapshot before delete/clear
  std::string del_id = a.bookmarks[0].id;
  a.RemoveBookmark(del_id, 400);
  a.ClearHistory(0, 400);
  int changed = peer.MergeFrom(a);
  CHECK(changed >= 2, "merge applied changes");
  CHECK(peer.SearchBookmarks("example.com").empty() ||
        peer.SearchBookmarks("").size() == 1, "tombstone merged");
  CHECK(peer.SearchHistory("").empty(), "cleared history stays cleared");
  Library stale = a;
  stale.MergeFrom(peer);  // peer is newer-or-equal, no resurrection
  CHECK(stale.SearchHistory("").empty(), "no resurrection from stale peer");

  // Encrypted sync blob: round trip, wrong passphrase, tamper, vault
  // exclusion is structural (payload has no vault field).
  std::string blob, why;
  CHECK(SyncSeal(a, "correct horse battery", &blob, &why), "seal ok");
  CHECK(blob.find("example.com") == std::string::npos,
        "blob leaks no urls");
  Library opened;
  CHECK(SyncOpen(blob, "correct horse battery", &opened, &why),
        "open ok");
  CHECK(opened.bookmarks.size() == a.bookmarks.size(), "sync counts");
  Library wrong;
  CHECK(!SyncOpen(blob, "wrong passphrase", &wrong, &why),
        "wrong passphrase refused");
  std::string tampered = blob;
  tampered[tampered.size() - 5] ^= 1;
  Library t;
  CHECK(!SyncOpen(tampered, "correct horse battery", &t, &why),
        "tamper refused");
  std::string short_blob;
  CHECK(!SyncSeal(a, "short", &short_blob, &why),
        "short passphrase refused");
  // Hostile KDF parameters refused.
  std::string hostile = blob;
  size_t p1 = hostile.find('\n');
  size_t p2 = hostile.find('\n', p1 + 1);
  hostile.replace(p2 + 1, hostile.find('\n', p2 + 1) - p2 - 1, "999999");
  Library h;
  CHECK(!SyncOpen(hostile, "correct horse battery", &h, &why),
        "hostile kdf refused");
  // D11: hostile sync headers refused before decode/KDF.
  auto with_line = [](std::string b, int idx,
                      const std::string& val) {
    size_t p = 0;
    for (int i = 0; i < idx; i++) p = b.find('\n', p) + 1;
    size_t e = b.find('\n', p);
    return b.replace(p, e - p, val);
  };
  Library x;
  CHECK(!SyncOpen(with_line(blob, 2, "10"),
                  "correct horse battery", &x, &why),
        "sync ops=10 refused");
  CHECK(!SyncOpen(with_line(blob, 3, "1073741824"),
                  "correct horse battery", &x, &why),
        "sync mem=1GiB refused");
  CHECK(!SyncOpen(with_line(blob, 2, "3abc"),
                  "correct horse battery", &x, &why),
        "sync ops junk refused");
  CHECK(!SyncOpen(with_line(blob, 3, "-1"),
                  "correct horse battery", &x, &why),
        "sync mem sign refused");
  CHECK(!SyncOpen(with_line(blob, 5,
                            std::string(70 * 1024 * 1024, 'A')),
                  "correct horse battery", &x, &why),
        "sync oversize ct refused");
  CHECK(!SyncOpen(blob + "extra\n", "correct horse battery", &x, &why),
        "sync extra line refused");
  CHECK(!SyncOpen(blob + std::string(65 * 1024 * 1024, 'x'),
                  "correct horse battery", &x, &why),
        "sync oversize blob refused");

  printf("library tests: %d passed, %d failed\n", passed, failed);
  return failed ? 1 : 0;
}
