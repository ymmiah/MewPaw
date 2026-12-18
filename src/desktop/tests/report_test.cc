// Quick error report tests: redaction, opt-in site, issue-link
// encoding/truncation and log trimming. Pure logic, no CEF.
// Build: g++ -std=c++20 -Wall -Wextra tests/report_test.cc -o /tmp/report_test
#include "../report.h"
#include <cstdio>
#include <string>
static int fails = 0, total = 0;
#define CHECK(c) do { total++; if (!(c)) { fails++; \
  printf("FAIL %s:%d %s\n", __FILE__, __LINE__, #c); } } while (0)
static bool Has(const std::string& s, const std::string& needle) {
  return s.find(needle) != std::string::npos;
}
int main() {
  using namespace mewpaw;
  RedactOptions opt;
  opt.home_dir = "/home/alice";

  // --- URLs removed by default, kept only on opt-in ---
  std::string r = RedactReportText(
      "broke on https://example.com/private/page?x=1 and "
      "www.shop.example/checkout plus example.org/account", opt);
  CHECK(!Has(r, "example.com"));
  CHECK(!Has(r, "shop.example"));
  CHECK(!Has(r, "example.org"));
  CHECK(!Has(r, "/private/page"));
  CHECK(Has(r, "[address removed]"));
  RedactOptions keep = opt;
  keep.keep_urls = true;
  r = RedactReportText("see https://example.com/page?a=1 please", keep);
  CHECK(Has(r, "https://example.com/page?a=1"));
  // Opted-in address still loses userinfo secrets.
  r = RedactReportText("https://alice:hunter2@example.com/x", keep);
  CHECK(!Has(r, "hunter2"));
  CHECK(Has(r, "example.com"));
  // File names and versions are not addresses.
  r = RedactReportText("main.cc ui.html version 0.1.0 notes.md", opt);
  CHECK(Has(r, "main.cc") && Has(r, "0.1.0") && Has(r, "notes.md"));

  // --- Emails ---
  r = RedactReportText("mail alice.smith+tag@example.co.uk now", opt);
  CHECK(!Has(r, "alice.smith"));
  CHECK(!Has(r, "example.co.uk"));
  CHECK(Has(r, "[email removed]"));

  // --- Secrets: key=value, quoted, bearer, known token shapes ---
  r = RedactReportText(
      "password=hunter2 token: abc123secret api_key=\"sk-live-123456789\" "
      "Authorization: Bearer abcdefghijklmnopqrstuvwxyz", opt);
  CHECK(!Has(r, "hunter2"));
  CHECK(!Has(r, "abc123secret"));
  CHECK(!Has(r, "sk-live"));
  CHECK(!Has(r, "abcdefghijklmnopqrstuvwxyz"));
  r = RedactReportText(
      "keys ghp_1234567890abcdefghij and "
      "github_pat_11ABCDEFG0aBcDeFgHiJkL and "
      "eyJhbGciOiJIUzI1NiJ9.eyJzdWIiOiIxIn0.signaturepart", opt);
  CHECK(!Has(r, "ghp_"));
  CHECK(!Has(r, "github_pat_"));
  CHECK(!Has(r, "eyJhbGci"));
  CHECK(Has(r, "[token removed]"));
  // Ordinary words survive.
  r = RedactReportText("the password field was empty", opt);
  CHECK(Has(r, "password field was empty"));

  // --- Home paths: exact home, generic, Windows shape ---
  r = RedactReportText("log at /home/alice/.local/share/mewpaw/x.txt", opt);
  CHECK(!Has(r, "alice"));
  CHECK(Has(r, "~/.local/share/mewpaw/x.txt"));
  r = RedactReportText("also /home/bob/secret and /Users/carol/docs", opt);
  CHECK(!Has(r, "bob") && !Has(r, "carol"));
  r = RedactReportText("win C:\\Users\\dave\\Documents\\a.txt", opt);
  CHECK(!Has(r, "dave"));
  // A longer name sharing the prefix is a different user.
  r = RedactReportText("/home/alice2/file", opt);
  CHECK(!Has(r, "alice2"));

  // --- IP addresses; times and versions survive ---
  r = RedactReportText("from 192.168.1.20 and 2001:db8::1 at 21:31:05", opt);
  CHECK(!Has(r, "192.168.1.20"));
  CHECK(!Has(r, "2001:db8"));
  CHECK(Has(r, "21:31:05"));
  CHECK(Has(r, "[ip removed]"));

  // --- Host-only extraction ---
  CHECK(ReportHostOnly("https://user:pass@Example.COM:8443/x?y=1") ==
        "example.com");
  CHECK(ReportHostOnly("file:///home/alice/start.html") == "");
  CHECK(ReportHostOnly("example.com/path") == "example.com");

  // --- Report body: defaults include no site, no secrets ---
  ReportInput in;
  in.version = "0.1.0";
  in.os = "Linux";
  in.description = "Crashed on https://example.com/secret, "
                   "password=hunter2, mail alice@example.com";
  in.log_tail = "2026-12-18T21:00:00Z load-error -105\n"
                "2026-12-18T21:01:00Z phishing-block block\n";
  in.current_site = "https://example.com/secret/page";
  in.home_dir = "/home/alice";
  std::string body = BuildReportBody(in);
  CHECK(Has(body, "MewPaw version: 0.1.0"));
  CHECK(Has(body, "Operating system: Linux"));
  CHECK(Has(body, "load-error -105"));
  CHECK(!Has(body, "example.com"));
  CHECK(!Has(body, "hunter2"));
  CHECK(!Has(body, "alice@example.com"));
  CHECK(!Has(body, "Site where it happened"));
  // Opt-in host only: host appears, path never does.
  in.include_site = true;
  body = BuildReportBody(in);
  CHECK(Has(body, "Site where it happened (host only): example.com"));
  CHECK(!Has(body, "/secret/page"));
  // Opt-in full address: full address appears.
  in.full_url = true;
  body = BuildReportBody(in);
  CHECK(Has(body, "https://example.com/secret/page"));
  // Edited preview is respected but re-redacted.
  in.include_site = false;
  in.full_url = false;
  in.auto_details = "MewPaw version: 0.1.0\nmy note token=abc123secret";
  body = BuildReportBody(in);
  CHECK(Has(body, "my note"));
  CHECK(!Has(body, "abc123secret"));
  // Screenshot note carries no local path.
  in.screenshot = true;
  body = BuildReportBody(in);
  CHECK(Has(body, "attach it"));
  CHECK(!Has(body, "/home/"));

  // --- Title ---
  std::string title = BuildReportTitle(
      "Broke on https://example.com/x\nmore", "0.1.0", "/home/alice");
  CHECK(Has(title, "[MewPaw 0.1.0]"));
  CHECK(!Has(title, "example.com"));
  CHECK(Has(BuildReportTitle("", "0.1.0", ""), "Problem report"));

  // --- Issue URL encoding + truncation ---
  std::string url = BuildIssueUrl("a b&c=d", "line1\nline2 #tag +plus");
  CHECK(url.rfind("https://github.com/ymmiah/MewPaw/issues/new?title=", 0) == 0);
  CHECK(Has(url, "title=a%20b%26c%3Dd"));
  CHECK(Has(url, "body=line1%0Aline2%20%23tag%20%2Bplus"));
  std::string big(50000, 'x');
  url = BuildIssueUrl("t", big);
  CHECK(url.size() <= 7000);
  CHECK(Has(url, "shortened"));
  url = BuildIssueUrl("t", big, 500);
  CHECK(url.size() <= 500);

  // --- Log ring buffer ---
  std::string log;
  for (int i = 0; i < 100; i++)
    log = AppendLogLine(log, "2026-12-18T21:00:00Z load-error -" +
                                 std::to_string(i),
                        1024);
  CHECK(log.size() <= 1024);
  CHECK(Has(log, "-99"));
  CHECK(!Has(log, "-0\n"));
  std::string tail = TrimLogTail("a\nb\nc\nd\n", 100, 2);
  CHECK(tail == "c\nd\n");
  tail = TrimLogTail("0123456789\nabcdefghij\n", 12, 40);
  CHECK(tail == "abcdefghij\n");  // no half-cut first line
  CHECK(AppendLogLine("", "one", 100) == "one\n");
  CHECK(AppendLogLine("one", "two", 100) == "one\ntwo\n");

  // --- Log line sanitising: no address/host/secret can ride in ---
  std::string line = ReportLogLine("2026-12-18T21:00:00Z", "load error",
                                   "https://example.com/?token=abc");
  CHECK(!Has(line, "example.com"));
  CHECK(!Has(line, "://"));
  CHECK(!Has(line, "="));
  CHECK(ReportLogLine("t", "", "") == "t error unknown");

  // --- Exact scrub helper (environment token defence) ---
  CHECK(ReplaceAll("a SECRET b SECRET", "SECRET", "[removed]") ==
        "a [removed] b [removed]");
  CHECK(ReplaceAll("abc", "", "x") == "abc");

  printf("report tests %d/%d\n", total - fails, total);
  return fails ? 1 : 0;
}
