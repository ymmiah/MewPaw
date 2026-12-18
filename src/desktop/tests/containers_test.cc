// Containers + shred logic tests: defaults, add/remove guards,
// site assignment inheritance, serialise round-trip, hostile input,
// history shred for one site only.
#include <cstdio>
#include <string>
#include "../containers.h"
#include "../library.h"

static int passed = 0, failed = 0;
#define CHECK(cond, name) do { \
  if (cond) { passed++; } else { failed++; \
    printf("FAIL %s (line %d)\n", name, __LINE__); } } while (0)

int main() {
  using namespace mewpaw;
  ContainerStore cs;
  CHECK(cs.defs.size() == 4, "four default containers");
  CHECK(cs.ForHost("example.com") == "personal", "default personal");
  CHECK(cs.Find("banking") && cs.Find("banking")->color == "green",
        "banking green shield");

  // Assignment + subdomain inheritance.
  CHECK(cs.Assign("bank.example.com", "banking"), "assign bank");
  CHECK(cs.ForHost("bank.example.com") == "banking", "exact assign");
  CHECK(cs.ForHost("login.bank.example.com") == "banking",
        "subdomain inherits");
  CHECK(cs.ForHost("example.com") == "personal", "parent not assigned");
  CHECK(cs.ForHost("evilbank.example.com") == "personal",
        "lookalike not assigned");
  CHECK(cs.Assign("https://user@work.example.org:8443/path", "work"),
        "assign parses url");
  CHECK(cs.ForHost("work.example.org") == "work", "url host assigned");
  CHECK(!cs.Assign("localhost", "work"), "bare host refused");
  CHECK(!cs.Assign("x.example.com", "nope"), "unknown container refused");
  cs.Assign("bank.example.com", "personal");
  CHECK(cs.ForHost("bank.example.com") == "personal",
        "reassign to personal clears");

  // Add / remove guards.
  CHECK(cs.Add("Travel", "teal", "globe") == "travel", "add travel");
  CHECK(cs.Add("Travel", "teal", "globe").empty(), "duplicate refused");
  CHECK(cs.Add("../evil", "teal", "globe").empty() ||
            ValidContainerId(ContainerSlug("../evil")),
        "path name cannot escape");
  CHECK(cs.Add("Bad", "pink", "globe").empty(), "bad colour refused");
  CHECK(cs.Add("Bad", "teal", "bomb").empty(), "bad icon refused");
  CHECK(cs.Add("", "teal", "globe").empty(), "empty name refused");
  cs.Assign("trip.example.com", "travel");
  CHECK(cs.Remove("travel"), "remove travel");
  CHECK(cs.ForHost("trip.example.com") == "personal",
        "assignments cleaned on remove");
  CHECK(!cs.Remove("personal"), "personal cannot be removed");

  // Serialise round-trip + hostile file.
  cs.Assign("bank.example.com", "banking");
  ContainerStore back;
  CHECK(back.Parse(cs.Serialize()), "round-trip parses");
  CHECK(back.ForHost("login.bank.example.com") == "banking",
        "round-trip assignment");
  ContainerStore hostile;
  CHECK(hostile.Parse(
            "MEWPAW-CONTAINERS-1\n"
            "C\t../../etc\tEvil\tviolet\tpaw\n"
            "C\twork\tWork\tblue\tbriefcase\n"
            "S\tbank.example.com\t../../etc\n"
            "S\tok.example.com\twork\n"),
        "hostile parses safely");
  CHECK(!hostile.Find("../../etc"), "path id dropped");
  CHECK(hostile.ForHost("bank.example.com") == "personal",
        "hostile assignment dropped");
  CHECK(hostile.ForHost("ok.example.com") == "work", "good row kept");
  CHECK(hostile.Find("personal"), "personal restored when missing");
  CHECK(!hostile.Parse("garbage"), "bad header refused");

  // Shred helpers: site matching + parent domains.
  CHECK(HostInSite("login.bank.example.com", "bank.example.com"),
        "subdomain in site");
  CHECK(!HostInSite("bank.example.com.evil.com", "bank.example.com"),
        "suffix spoof not in site");
  CHECK(!HostInSite("evilbank.example.com", "bank.example.com"),
        "prefix spoof not in site");
  auto parents = ParentDomains("login.bank.example.com");
  CHECK(parents.size() == 3 && parents[0] == "login.bank.example.com" &&
            parents[2] == "example.com",
        "parent domains stop before tld");

  // History shred: one site only, tombstoned for sync.
  Library lib;
  lib.RecordHistory("https://bank.example.com/login", "Bank", 100, false);
  lib.RecordHistory("https://login.bank.example.com/", "Login", 110, false);
  lib.RecordHistory("https://news.example.org/", "News", 120, false);
  int n = lib.ClearHistoryForHost("bank.example.com", 200);
  CHECK(n == 2, "shred clears site + subdomain history");
  CHECK(lib.SearchHistory("").size() == 1, "other history kept");
  CHECK(lib.SearchHistory("news").size() == 1, "news kept");
  Library peer;
  peer.RecordHistory("https://bank.example.com/login", "Bank", 100, false);
  lib.MergeFrom(peer);
  CHECK(lib.SearchHistory("bank").empty(),
        "tombstone stops sync resurrection");

  printf("containers %d/%d\n", passed, passed + failed);
  return failed ? 1 : 0;
}
