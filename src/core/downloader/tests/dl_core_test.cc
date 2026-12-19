// PAW-03 download-core tests against a REAL local HTTP server.
// The Python harness (dl_core_http_test.py) serves Range/ETag/drop/
// stall scenarios on 127.0.0.1; this binary fetches over a socket and
// drives mewpaw_dl_core exactly as the desktop shell does: validate
// before append, reconcile from disk, steal work, hash by streaming.
#include "../mewpaw_dl_core.h"
#include <cassert>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include <vector>
#ifdef _WIN32
#include <winsock2.h>
#include <ws2tcpip.h>
#pragma comment(lib, "ws2_32.lib")
typedef int socklen_t;
#else
#include <arpa/inet.h>
#include <netinet/in.h>
#include <sys/socket.h>
#include <unistd.h>
#define closesocket close
#endif

using namespace mewpaw::dl;
static int g_checks = 0;
static void Check(bool ok, const char* what) {
  g_checks++;
  if (!ok) { printf("FAIL: %s\n", what); exit(1); }
  printf("ok: %s\n", what);
}

struct HttpResult {
  int status = 0;
  std::string headers;  // lower-cased block
  std::string body;
  bool dropped = false;
  std::string Header(const std::string& name) const {
    std::string key = name + ":";
    size_t p = headers.find(key);
    if (p == std::string::npos) return "";
    p += key.size();
    while (p < headers.size() && headers[p] == ' ') p++;
    size_t e = headers.find("\r\n", p);
    return headers.substr(p, e - p);
  }
};

// Minimal HTTP/1.1 client for the local test server only. Production
// transports are CEF (desktop) / URLSession (iOS) / platform (Android).
static HttpResult HttpGet(const std::string& host, int port,
                          const std::string& path, int64_t from = -1,
                          int64_t to = -1, const std::string& if_range = "") {
  HttpResult r;
#ifdef _WIN32
  WSADATA wsa; WSAStartup(MAKEWORD(2, 2), &wsa);
#endif
  int s = (int)socket(AF_INET, SOCK_STREAM, 0);
  sockaddr_in addr{};
  addr.sin_family = AF_INET;
  addr.sin_port = htons((uint16_t)port);
  inet_pton(AF_INET, host.c_str(), &addr.sin_addr);
  if (connect(s, (sockaddr*)&addr, sizeof(addr)) != 0) {
    r.dropped = true; closesocket(s); return r;
  }
  std::string req = "GET " + path + " HTTP/1.1\r\nHost: " + host +
                    "\r\nConnection: close\r\n";
  if (from >= 0) {
    req += "Range: bytes=" + std::to_string(from) + "-";
    if (to >= 0) req += std::to_string(to);
    req += "\r\n";
    if (!if_range.empty()) req += "If-Range: " + if_range + "\r\n";
  }
  req += "\r\n";
  send(s, req.data(), (int)req.size(), 0);
  std::string all;
  char buf[16384];
  while (true) {
    int n = (int)recv(s, buf, sizeof(buf), 0);
    if (n <= 0) break;
    all.append(buf, (size_t)n);
  }
  closesocket(s);
  size_t split = all.find("\r\n\r\n");
  if (split == std::string::npos) { r.dropped = true; return r; }
  std::string head = all.substr(0, split);
  r.body = all.substr(split + 4);
  r.headers = LowerAscii(head);
  size_t sp = head.find(' ');
  r.status = sp == std::string::npos ? 0 : atoi(head.c_str() + sp + 1);
  // A body shorter than Content-Length means the connection dropped.
  std::string cl = r.Header("content-length");
  if (!cl.empty() && (int64_t)r.body.size() < atoll(cl.c_str()))
    r.dropped = true;
  return r;
}

static std::string Pattern(int64_t n, int seed) {
  std::string s;
  s.resize((size_t)n);
  for (int64_t i = 0; i < n; i++) s[(size_t)i] = (char)((i * 31 + seed) % 251);
  return s;
}
static void WritePart(const std::string& path, const std::string& data,
                      bool append) {
  std::ofstream f(path, std::ios::binary |
                            (append ? std::ios::app : std::ios::trunc));
  f.write(data.data(), (std::streamsize)data.size());
}
static std::string ReadAll(const std::string& path) {
  std::ifstream f(path, std::ios::binary);
  return std::string(std::istreambuf_iterator<char>(f),
                     std::istreambuf_iterator<char>());
}

int main(int argc, char** argv) {
  if (argc < 3) { printf("usage: dl_core_test <host> <port> [workdir]\n"); return 2; }
  std::string host = argv[1];
  int port = atoi(argv[2]);
  std::string dir = argc > 3 ? argv[3] : ".";
  const int64_t kTotal = 300000;

  // --- pure core checks -------------------------------------------
  Check(AdaptiveStreamCount(2LL<<30, true, 300, 0) >= 12, "adaptive streams scale up");
  Check(AdaptiveStreamCount(2LL<<30, false, 300, 0) == 1, "no-range falls back to 1 stream");
  Check(AdaptiveStreamCount(500000, true, 10, 0) == 1, "small file single stream");
  {
    TokenBucket b; b.rate_bps = 100000;
    Check(b.Consume(50000, 1000) == 0, "token bucket within budget");
    int64_t wait = b.Consume(200000, 1000);
    Check(wait >= 1000 && wait <= 1600, "token bucket wait matches debt");
  }
  {
    Segment s; s.state = SegState::Active; s.last_data_ms = 1000;
    Check(IsStalled(s, 1000 + 15001), "stall watchdog fires after 15s");
    Check(!IsStalled(s, 1000 + 14999), "stall watchdog quiet before 15s");
  }
  Check(ValidateAppend(206, "bytes 100-199/300", 100, 199) == AppendVerdict::Append,
        "206 matching range appends");
  Check(ValidateAppend(206, "bytes 0-199/300", 100, 199) == AppendVerdict::Reject,
        "206 wrong offset rejected");
  Check(ValidateAppend(200, "", 100, 199) == AppendVerdict::RestartSingle,
        "200 on resume restarts single-stream");
  Check(ValidateAppend(502, "", 100, 199) == AppendVerdict::Reject,
        "5xx body never written");
  Check(ValidateAppend(403, "", 100, 199) == AppendVerdict::ExpiredLink,
        "403 is expired-link, parts kept");
  Check(MagicByteCheck("invoice.pdf", "MZ....").mismatch,
        "magic-byte disguised executable caught");
  Check(!MagicByteCheck("doc.pdf", "%PDF-1.7").mismatch,
        "magic-byte real pdf passes");
  Check(CategoryRoute("data.parquet") == "Datasets", "category routing datasets");
  {
    auto cands = ExtractDownloadCandidates(
        "<a href=\"/files/report.pdf\">r</a><a href=\"movie.mp4\">m</a>"
        "<a href=\"/page.html\">p</a><a href=\"javascript:x()\">j</a>",
        "https://example.com/dir/page");
    Check(cands.size() == 2, "grabber finds direct files only");
    auto none = ExtractDownloadCandidates(
        "<a href=\"/movie.mp4\">m</a> widevine", "https://example.com/");
    Check(none.empty(), "grabber offers nothing on protected page");
  }
  {
    QueuePolicy p; p.max_parallel = 2; p.wifi_only = true;
    Check(!QueueMayStart(p, 0, 12, false), "wifi-only queue waits off wifi");
    Check(QueueMayStart(p, 1, 12, true), "queue starts under parallel limit");
    Check(!QueueMayStart(p, 2, 12, true), "queue respects parallel limit");
  }

  // --- 206 pause/resume + crash reconcile + streaming SHA ----------
  {
    auto probe = HttpGet(host, port, "/file", 0, 0);
    Check(probe.status == 206, "probe gets 206");
    ContentRange cr = ParseContentRange(probe.Header("content-range"));
    Check(cr.valid && cr.total == kTotal, "probe learns total from Content-Range");
    Validators v;
    v.etag = probe.Header("etag");
    v.last_modified = probe.Header("last-modified");
    v.range_ok = true;
    Check(!v.IfRangeValue().empty(), "validators captured for If-Range");

    auto segs = PlanSegments(kTotal, AdaptiveStreamCount(kTotal, true, 50, 0));
    Check(segs.size() >= 1, "segments planned");
    std::vector<std::string> parts;
    // Download half of segment 0, then "crash": manifest claims more
    // than disk has; reconcile must trust disk exactly.
    auto& s0 = segs[0];
    int64_t half = s0.Length() / 2;
    auto r1 = HttpGet(host, port, "/file", s0.start, s0.start + half - 1,
                      v.IfRangeValue());
    Check(ValidateAppend(r1.status, r1.Header("content-range"), s0.start,
                         s0.start + half - 1) == AppendVerdict::Append,
          "first chunk validates");
    std::string p0 = dir + "/seg0.part";
    WritePart(p0, r1.body, false);
    int64_t disk = DiskFileSize(p0);
    int64_t reconciled = ReconcileDone(half + 99999, disk, s0.Length());
    Check(reconciled == disk && disk == half,
          "crash reconcile resumes from exact disk offset");
    s0.done = reconciled;
    // Resume the rest of segment 0 from the disk offset.
    auto r2 = HttpGet(host, port, "/file", s0.ResumeOffset(), s0.end,
                      v.IfRangeValue());
    Check(r2.status == 206, "resume gets 206 with If-Range");
    WritePart(p0, r2.body, true);
    s0.done = DiskFileSize(p0);
    Check(s0.Complete(), "segment 0 complete after resume");
    parts.push_back(p0);
    for (size_t i = 1; i < segs.size(); i++) {
      auto& s = segs[i];
      auto r = HttpGet(host, port, "/file", s.start, s.end, v.IfRangeValue());
      Check(r.status == 206, "segment fetch 206");
      std::string p = dir + "/seg" + std::to_string(i) + ".part";
      WritePart(p, r.body, false);
      s.done = DiskFileSize(p);
      parts.push_back(p);
    }
    Check(AllComplete(segs), "all segments complete");
    int64_t bytes = 0;
    std::string sha = StreamAssemble(parts, dir + "/assembled.bin", &bytes);
    Check(bytes == kTotal, "streaming assembly byte count");
    Check(ReadAll(dir + "/assembled.bin") == Pattern(kTotal, 7),
          "assembled bytes identical to served file");
    Sha256 expect; std::string pat = Pattern(kTotal, 7);
    expect.Update(pat.data(), pat.size());
    Check(sha == expect.FinalHex(), "streaming SHA-256 matches");
    Check(DiskFileSize(p0) == -1, "part files deleted after assembly");
  }

  // --- work-stealing re-split, no duplicate appends ----------------
  {
    auto segs = PlanSegments(4 * 1024 * 1024, 4);
    segs[0].done = segs[0].Length(); segs[0].state = SegState::Done;
    int tail = SplitSlowest(segs);
    Check(tail >= 0, "work-stealing splits slowest segment");
    // Coverage invariant: sorted segments tile [0,total) exactly.
    auto sorted = segs;
    std::sort(sorted.begin(), sorted.end(),
              [](const Segment& a, const Segment& b) { return a.start < b.start; });
    int64_t expect = 0; bool tiles = true;
    for (auto& s : sorted) { if (s.start != expect) tiles = false; expect = s.end + 1; }
    Check(tiles && expect == 4 * 1024 * 1024,
          "re-split tiles exactly, zero overlap/gap");
    Segment active; active.state = SegState::Active;
    Check(!CanLaunch(active), "active segment never relaunched (no duplicates)");
  }

  // --- 200 non-range fallback --------------------------------------
  {
    auto r = HttpGet(host, port, "/norange", 1000, 1999);
    Check(r.status == 200, "non-range server answers 200");
    Check(ValidateAppend(r.status, r.Header("content-range"), 1000, 1999) ==
              AppendVerdict::RestartSingle,
          "200 fallback truncates instead of splicing");
  }

  // --- ETag change: If-Range mismatch -> 200 -> clean restart ------
  {
    auto first = HttpGet(host, port, "/etag", 0, 99);
    std::string etag1 = first.Header("etag");
    auto stale = HttpGet(host, port, "/etag", 100, 199, etag1);
    // Server changed the file after first fetch: stale If-Range must
    // not yield a 206 splice.
    Check(stale.status == 200, "etag change refuses range splice");
    Check(ValidateAppend(stale.status, stale.Header("content-range"), 100,
                         199) == AppendVerdict::RestartSingle,
          "etag change restarts cleanly");
  }

  // --- mid-transfer drop + resume ----------------------------------
  {
    auto r = HttpGet(host, port, "/drop", 0, 99999);
    Check(r.dropped && !r.body.empty(), "drop leaves partial body");
    std::string p = dir + "/drop.part";
    WritePart(p, r.body, false);
    int64_t have = DiskFileSize(p);
    auto r2 = HttpGet(host, port, "/file", have, 99999);
    Check(r2.status == 206, "resume after drop gets 206");
    WritePart(p, r2.body, true);
    Check(ReadAll(p) == Pattern(100000, 7),
          "drop+resume bytes identical, zero restart");
  }

  // --- expired link keeps parts, fresh link resumes ----------------
  {
    auto r = HttpGet(host, port, "/expired", 5000, 5999);
    Check(IsExpiredLinkStatus(r.status), "expired signed link detected");
    auto fresh = HttpGet(host, port, "/file", 5000, 5999);
    Check(fresh.status == 206 &&
              fresh.body == Pattern(kTotal, 7).substr(5000, 1000),
          "fresh link resumes onto existing offset");
  }

  // --- manifest atomic write ---------------------------------------
  {
    std::string path = dir + "/manifest.txt";
    Check(AtomicWriteFile(path, "etag=\"abc\"\nrange_ok=1\n"),
          "manifest atomic write");
    Check(ReadAll(path).find("range_ok=1") != std::string::npos,
          "manifest content intact");
    Check(ShouldFlushManifest(3000, 0, 10), "manifest flush by time");
    Check(ShouldFlushManifest(100, 0, 2 * 1024 * 1024),
          "manifest flush by bytes");
  }

  printf("dl_core_test: %d checks passed\n", g_checks);
  return 0;
}
