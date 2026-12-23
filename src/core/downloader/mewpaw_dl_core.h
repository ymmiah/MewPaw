// MewPaw shared download core (mewpaw_dl_core).
//
// One portable C++17 core used by the desktop CEF shell, the Android
// NDK/JNI service and the iOS static library, so pause/resume behaves
// identically everywhere. Transport (CEF URLRequest on desktop,
// URLSession on iOS, the platform stack on Android) stays outside;
// everything that decides whether bytes may be appended, where a
// resume starts, when a segment is stolen/retried and how a finished
// file is verified lives here and is unit-tested against a real local
// HTTP server. Original code, no third-party dependency.
#pragma once
#include <algorithm>
#include <cctype>
#include <chrono>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <numeric>
#include <string>
#include <vector>
#ifdef _WIN32
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#else
#include <fcntl.h>
#include <sys/stat.h>
#include <unistd.h>
#endif

namespace mewpaw {
namespace dl {

// Hard bound on one download, advertised or received. Servers
// advertising more are refused before any segment is planned;
// bodies delivering more are cut off. One constant, all platforms.
inline constexpr int64_t kMaxDownloadBytes = 16LL * 1024 * 1024 * 1024;
inline bool AdvertisedSizeAllowed(int64_t total) {
  return total >= 0 && total <= kMaxDownloadBytes;
}
// Strict unsigned decimal -> int64, checked. No sign, no spaces
// inside, no trailing junk (caller trims). Replaces atoll/sscanf
// on every server- or manifest-supplied number.
inline bool ParseInt64Strict(const std::string& v, int64_t& out) {
  if (v.empty()) return false;
  int64_t n = 0;
  for (char c : v) {
    if (c < '0' || c > '9') return false;
    int digit = c - '0';
    if (n > (INT64_MAX - digit) / 10) return false;  // D20
    n = n * 10 + digit;
  }
  out = n;
  return true;
}
inline std::string LowerAscii(std::string s) {
  for (auto& c : s) c = (char)tolower((unsigned char)c);
  return s;
}

// ------------------------------------------------------------------
// Segments
// ------------------------------------------------------------------
enum class SegState { Idle, Active, Done, Error };

struct Segment {
  int64_t start = 0;
  int64_t end = -1;  // inclusive; -1 = open-ended (unknown total)
  int64_t done = 0;  // bytes flushed to the .part file for this segment
  SegState state = SegState::Idle;
  int64_t last_data_ms = 0;
  int attempts = 0;
  int64_t Length() const {
    if (end < 0) return -1;
    if (end < start) return 0;
    int64_t diff = end - start;
    return diff == INT64_MAX ? INT64_MAX : diff + 1;
  }
  int64_t Remaining() const {
    int64_t len = Length();
    if (len < 0) return -1;
    return done >= len ? 0 : len - done;
  }
  bool Complete() const { int64_t len = Length(); return len >= 0 && done >= len; }
  int64_t ResumeOffset() const {
    if (done > 0 && start > INT64_MAX - done) return INT64_MAX;
    return start + done;
  }
};

inline const char* SegStateName(SegState s) {
  switch (s) {
    case SegState::Active: return "active";
    case SegState::Done: return "done";
    case SegState::Error: return "error";
    default: return "idle";
  }
}
inline SegState SegStateFromName(const std::string& s) {
  if (s == "active") return SegState::Active;
  if (s == "done") return SegState::Done;
  if (s == "error") return SegState::Error;
  return SegState::Idle;
}
// A segment may only be (re)launched from idle/error. Launching an
// active segment is how duplicate streams used to append to one .part.
inline bool CanLaunch(const Segment& s) {
  return !s.Complete() &&
         (s.state == SegState::Idle || s.state == SegState::Error);
}

// Adaptive stream count: 4-16 parallel Range streams tuned to file
// size, RTT and measured throughput; 1 when ranges are unsupported.
inline int AdaptiveStreamCount(int64_t total, bool range_ok,
                               int64_t rtt_ms, int64_t throughput_bps) {
  if (!range_ok || total <= 0) return 1;
  if (total < 1024 * 1024) return 1;
  int n = 4;
  if (total >= 64 * 1024 * 1024) n = 8;
  if (total >= 512 * 1024 * 1024) n = 12;
  if (total >= 2LL * 1024 * 1024 * 1024) n = 16;
  // High RTT: more streams hide latency. Fast pipe: more streams fill it.
  if (rtt_ms > 150) n += 2;
  if (rtt_ms > 400) n += 2;
  if (throughput_bps > 50LL * 1024 * 1024) n += 2;
  if (throughput_bps > 0 && throughput_bps < 256 * 1024) n = std::min(n, 4);
  // Never split below 256 KiB per segment.
  while (n > 1 && total / n < 256 * 1024) n--;
  return std::max(1, std::min(16, n));
}

inline std::vector<Segment> PlanSegments(int64_t total, int want) {
  std::vector<Segment> out;
  if (total <= 0) { out.push_back(Segment()); return out; }
  if (!AdvertisedSizeAllowed(total)) return out;  // caller must error
  int n = std::max(1, std::min(16, want));
  while (n > 1 && total / n < 256 * 1024) n--;
  int64_t chunk = total / n + (total % n != 0 ? 1 : 0);
  for (int i = 0; i < n; i++) {
    Segment s;
    s.start = (int64_t)i * chunk;
    s.end = std::min(total - 1, s.start + chunk - 1);
    if (s.start > s.end) break;
    out.push_back(s);
  }
  return out;
}

inline int64_t SegmentsDone(const std::vector<Segment>& segs) {
  int64_t d = 0;
  for (auto& s : segs) {
    if (s.done <= 0) continue;
    d += std::min(s.done, kMaxDownloadBytes - d);
    if (d >= kMaxDownloadBytes) break;
  }
  return d;
}
inline bool AllComplete(const std::vector<Segment>& segs) {
  if (segs.empty()) return false;
  for (auto& s : segs) if (!s.Complete()) return false;
  return true;
}

// Work-stealing: when a stream finishes early, split the segment with
// the most remaining bytes in half. The donor keeps its flushed bytes
// and its (now shorter) range; the new segment starts exactly where
// the donor now ends. Returns the new segment index, or -1 when no
// segment is large enough to split. The caller must cancel and
// relaunch the donor if it was active, because its end moved.
inline int SplitSlowest(std::vector<Segment>& segs,
                        int64_t min_remaining = 512 * 1024) {
  int best = -1;
  int64_t best_rem = min_remaining;
  for (size_t i = 0; i < segs.size(); i++) {
    int64_t rem = segs[i].Remaining();
    if (rem > best_rem) { best_rem = rem; best = (int)i; }
  }
  if (best < 0) return -1;
  Segment& donor = segs[best];
  int64_t split_at = donor.ResumeOffset() + donor.Remaining() / 2;
  Segment tail;
  tail.start = split_at;
  tail.end = donor.end;
  tail.done = 0;
  tail.state = SegState::Idle;
  donor.end = split_at - 1;
  if (donor.Complete()) donor.state = SegState::Done;
  segs.push_back(tail);
  return (int)segs.size() - 1;
}

// Donor of the most recent split: the segment whose end is tail.start-1.
inline int DonorIndexForTail(const std::vector<Segment>& segs, int tail) {
  if (tail < 0 || tail >= (int)segs.size()) return -1;
  int64_t want_end = segs[tail].start - 1;
  for (size_t i = 0; i < segs.size(); i++) {
    if ((int)i == tail) continue;
    if (segs[i].end == want_end) return (int)i;
  }
  return -1;
}

// Assembly order is start-offset order, never list/append order.
// Work-stealing appends the new tail at the end of the vector, so
// concatenating .part files in list order would scramble the file.
inline std::vector<size_t> SegmentOrderByStart(
    const std::vector<Segment>& segs) {
  std::vector<size_t> idx(segs.size());
  std::iota(idx.begin(), idx.end(), 0);
  std::sort(idx.begin(), idx.end(), [&](size_t a, size_t b) {
    if (segs[a].start != segs[b].start) return segs[a].start < segs[b].start;
    return a < b;
  });
  return idx;
}

// Bytes this segment is still allowed to accept. -1 = unbounded.
inline int64_t WritableRoom(const Segment& s) { return s.Remaining(); }

// Steady millisecond clock for stall watchdog, token-bucket refill
// and manifest flush. time(nullptr)*1000 only has 1-second resolution.
inline int64_t NowMs() {
  using clock = std::chrono::steady_clock;
  return std::chrono::duration_cast<std::chrono::milliseconds>(
             clock::now().time_since_epoch())
      .count();
}

// Shrink-only. resize_file() EXTENDS a short file with zeroes;
// reconciling/completing a short .part must never fabricate the
// missing bytes (D13). A short file stays short and incomplete.
inline bool TruncateFile(const std::string& path, int64_t length) {
  if (length < 0) return true;
  std::error_code ec;
  if (!std::filesystem::exists(path, ec)) return length == 0;
  uintmax_t size = std::filesystem::file_size(path, ec);
  if (ec) return false;
  if (size <= (uintmax_t)length) return true;  // never extend
  std::filesystem::resize_file(path, (uintmax_t)length, ec);
  return !ec;
}

inline bool PathExists(const std::string& path) {
  std::error_code ec;
  return std::filesystem::exists(path, ec);
}

// Unique filename in dir: name, then "name (2).ext", never overwrite.
inline std::string UniqueFileName(const std::string& dir,
                                  const std::string& name) {
  std::string candidate = name.empty() ? "download.bin" : name;
  if (!PathExists(dir + "/" + candidate)) return candidate;
  auto dot = candidate.find_last_of('.');
  std::string ext = (dot == std::string::npos || dot == 0)
                        ? ""
                        : candidate.substr(dot + 1);
  std::string stem =
      ext.empty() ? candidate
                  : candidate.substr(0, candidate.size() - ext.size() - 1);
  for (int i = 2; i < 1000; i++) {
    std::string c = stem + " (" + std::to_string(i) + ")" +
                    (ext.empty() ? "" : "." + ext);
    if (!PathExists(dir + "/" + c)) return c;
  }
  return stem + " (" + std::to_string(NowMs()) + ")" +
         (ext.empty() ? "" : "." + ext);
}

// ------------------------------------------------------------------
// HTTP response validation: the anti-corruption gate.
// Bytes may be appended to a .part only when the response proves it
// is the exact continuation that was asked for.
// ------------------------------------------------------------------
struct ContentRange {
  bool valid = false;
  bool unsatisfied = false;  // "bytes */<total>" (416)
  int64_t first = -1, last = -1, total = -1;  // total -1 = "*"
  int64_t Length() const {
    if (!valid || unsatisfied) return -1;
    int64_t diff = last - first;
    return diff == INT64_MAX ? INT64_MAX : diff + 1;
  }
};
// Strict: optional surrounding spaces, "bytes" unit (any case),
// exactly first-last/total or */total, checked digits, no junk.
inline ContentRange ParseContentRange(const std::string& v) {
  ContentRange cr;
  size_t p = 0;
  while (p < v.size() && v[p] == ' ') p++;
  if (v.size() - p < 5 || LowerAscii(v.substr(p, 5)) != "bytes") return cr;
  p += 5;
  if (p >= v.size() || v[p] != ' ') return cr;
  while (p < v.size() && v[p] == ' ') p++;
  auto num = [&](int64_t& out) {
    size_t begin = p;
    int64_t n = 0;
    while (p < v.size() && v[p] >= '0' && v[p] <= '9') {
      int digit = v[p] - '0';
      if (n > (INT64_MAX - digit) / 10) return false;  // D20
      n = n * 10 + digit;
      p++;
    }
    if (p == begin) return false;
    out = n;
    return true;
  };
  if (p < v.size() && v[p] == '*') {
    p++;
    if (p >= v.size() || v[p++] != '/') return cr;
    if (!num(cr.total)) return cr;
    cr.unsatisfied = true;
  } else {
    if (!num(cr.first)) return cr;
    if (p >= v.size() || v[p++] != '-') return cr;
    if (!num(cr.last)) return cr;
    if (p >= v.size() || v[p++] != '/') return cr;
    if (p < v.size() && v[p] == '*') { cr.total = -1; p++; }
    else if (!num(cr.total)) return cr;
    if (cr.last < cr.first) return cr;
    if (cr.total >= 0 && cr.last >= cr.total) return cr;
  }
  while (p < v.size() && v[p] == ' ') p++;
  if (p != v.size()) return ContentRange();  // trailing junk
  cr.valid = true;
  return cr;
}

enum class AppendVerdict {
  Append,
  RestartSingle,
  Reject,
  ExpiredLink,
  CompleteAlready,  // 416 and offset == total
};
inline bool IsExpiredLinkStatus(int status) {
  return status == 401 || status == 403 || status == 410;
}
inline bool IsStrongETag(const std::string& e) {
  return e.size() >= 2 && e.front() == '"' && e.back() == '"';
}
struct AppendContext {
  int status = 0;
  std::string content_range;
  int64_t expected_from = 0;
  int64_t segment_end = -1;
  int64_t saved_total = -1;
  std::string saved_etag, saved_last_modified;
  std::string resp_etag, resp_last_modified;
  int64_t content_length = -1;
  bool content_encoded = false;
  bool require_validators = true;
};
struct AppendResult {
  AppendVerdict verdict = AppendVerdict::Reject;
  ContentRange range;
  int64_t promised = -1;
  int64_t resp_total = -1;
  bool permanent = false;
};
inline AppendResult ValidateAppendEx(const AppendContext& c) {
  AppendResult r;
  if (IsExpiredLinkStatus(c.status)) {
    r.verdict = AppendVerdict::ExpiredLink; return r;
  }
  if (c.status == 416) {
    r.range = ParseContentRange(c.content_range);
    if (r.range.valid && r.range.unsatisfied &&
        AdvertisedSizeAllowed(r.range.total) &&
        c.expected_from == r.range.total &&
        (c.saved_total < 0 || c.saved_total == r.range.total)) {
      r.verdict = AppendVerdict::CompleteAlready;
      r.resp_total = r.range.total; r.promised = 0;
    } else r.permanent = true;
    return r;
  }
  if (c.status >= 400 || c.status < 200) {
    r.permanent = c.status >= 400 && c.status != 408 && c.status != 429;
    return r;
  }
  if (c.status == 200) {
    if (c.expected_from != 0 || c.segment_end >= 0) {
      r.verdict = AppendVerdict::RestartSingle; return r;
    }
    if (!c.content_encoded && c.content_length >= 0) {
      if (!AdvertisedSizeAllowed(c.content_length)) {
        r.permanent = true; return r;
      }
      r.promised = c.content_length;
      r.resp_total = c.content_length;
    }
    r.verdict = AppendVerdict::Append;
    return r;
  }
  if (c.status != 206) { r.permanent = true; return r; }
  r.range = ParseContentRange(c.content_range);
  if (!r.range.valid || r.range.unsatisfied) return r;
  if (r.range.first != c.expected_from) return r;
  if (c.segment_end >= 0 && r.range.last > c.segment_end) return r;
  if (r.range.last >= kMaxDownloadBytes ||
      (r.range.total >= 0 && !AdvertisedSizeAllowed(r.range.total))) {
    r.permanent = true; return r;
  }
  if (c.saved_total > 0 && r.range.total >= 0 &&
      r.range.total != c.saved_total) {
    r.verdict = AppendVerdict::RestartSingle; return r;
  }
  if (c.require_validators && c.expected_from > 0) {
    bool ok = false;
    if (IsStrongETag(c.saved_etag))
      ok = (c.resp_etag == c.saved_etag);
    else if (!c.saved_last_modified.empty())
      ok = (c.resp_last_modified == c.saved_last_modified &&
            c.saved_total > 0 && r.range.total == c.saved_total);
    if (!ok) { r.verdict = AppendVerdict::RestartSingle; return r; }
  }
  r.promised = r.range.Length();
  r.resp_total = r.range.total;
  if (!c.content_encoded && c.content_length >= 0 &&
      c.content_length != r.promised)
    return AppendResult();
  r.verdict = AppendVerdict::Append;
  return r;
}
// Legacy wrapper. No validator/total check: do not use in new code.
inline AppendVerdict ValidateAppend(int status,
                                    const std::string& content_range,
                                    int64_t expected_from,
                                    int64_t segment_end) {
  AppendContext c;
  c.status = status; c.content_range = content_range;
  c.expected_from = expected_from; c.segment_end = segment_end;
  c.require_validators = false;
  AppendVerdict v = ValidateAppendEx(c).verdict;
  return v == AppendVerdict::CompleteAlready ? AppendVerdict::Reject : v;
}

// Validators persisted in the manifest and sent as If-Range on resume.
struct Validators {
  std::string etag;
  std::string last_modified;
  bool range_ok = false;
  std::string IfRangeValue() const {
    return !etag.empty() ? etag : last_modified;
  }
};

// ------------------------------------------------------------------
// Crash recovery: the disk is the truth, the manifest is a hint.
// ------------------------------------------------------------------
inline int64_t ReconcileDone(int64_t manifest_done, int64_t disk_size,
                             int64_t segment_length) {
  int64_t done = disk_size < 0 ? 0 : disk_size;
  if (segment_length >= 0) done = std::min(done, segment_length);
  (void)manifest_done;  // deliberately ignored: flushed bytes win
  return done;
}
// Live progress from a completed disk write. A stale or truncated
// snapshot must never pull the reported byte count backwards while
// later writes are still queued; leftover bytes past the segment
// end are not counted.
inline int64_t MonotonicWriteDone(int64_t reported, int64_t disk_size,
                                  int64_t segment_length) {
  int64_t flushed = disk_size < 0 ? 0 : disk_size;
  if (segment_length >= 0) flushed = std::min(flushed, segment_length);
  if (reported < 0) reported = 0;
  return std::max(reported, flushed);
}
// After a disk-thread truncate that ran behind queued writes, the
// flushed size is authoritative and capped to the current range.
inline int64_t TruncatedSegmentDone(int64_t disk_size,
                                    int64_t segment_length) {
  return ReconcileDone(0, disk_size, segment_length);
}
// Manifest flush policy: every 2 s or 1 MiB of new data.
inline bool ShouldFlushManifest(int64_t now_ms, int64_t last_flush_ms,
                                int64_t bytes_since_flush) {
  return bytes_since_flush >= 1024 * 1024 ||
         (bytes_since_flush > 0 && now_ms - last_flush_ms >= 2000);
}

inline std::string AtomicWriteParentDir(const std::string& path) {
  auto slash = path.find_last_of("/\\");
  if (slash == std::string::npos) return ".";
  if (slash == 0) return path.substr(0, 1);
  return path.substr(0, slash);
}

// Write `data` to `tmp`, flush, and fsync. POSIX files are created
// 0600 so state/metadata never land world-readable.
inline bool WriteSyncedTempFile(const std::string& tmp,
                                const std::string& data) {
#ifdef _WIN32
  HANDLE h = CreateFileA(tmp.c_str(), GENERIC_WRITE, 0, nullptr, CREATE_ALWAYS,
                         FILE_ATTRIBUTE_NORMAL, nullptr);
  if (h == INVALID_HANDLE_VALUE) return false;
  const char* p = data.data();
  size_t left = data.size();
  while (left > 0) {
    DWORD chunk = (DWORD)std::min(left, (size_t)0x7fffffff);
    DWORD written = 0;
    if (!WriteFile(h, p, chunk, &written, nullptr) || written != chunk) {
      CloseHandle(h);
      DeleteFileA(tmp.c_str());
      return false;
    }
    p += written;
    left -= written;
  }
  BOOL flushed = FlushFileBuffers(h);
  CloseHandle(h);
  if (!flushed) {
    DeleteFileA(tmp.c_str());
    return false;
  }
  return true;
#else
  int fd = ::open(tmp.c_str(), O_WRONLY | O_CREAT | O_TRUNC, 0600);
  if (fd < 0) return false;
  if (::fchmod(fd, 0600) != 0) {
    ::close(fd);
    ::unlink(tmp.c_str());
    return false;
  }
  const char* p = data.data();
  size_t left = data.size();
  while (left > 0) {
    ssize_t n = ::write(fd, p, left);
    if (n <= 0) {
      ::close(fd);
      ::unlink(tmp.c_str());
      return false;
    }
    p += n;
    left -= (size_t)n;
  }
  if (::fsync(fd) != 0) {
    ::close(fd);
    ::unlink(tmp.c_str());
    return false;
  }
  if (::close(fd) != 0) {
    ::unlink(tmp.c_str());
    return false;
  }
  return true;
#endif
}

inline bool ReplaceFileAtomic(const std::string& tmp, const std::string& path) {
#ifdef _WIN32
  // Replace without a pre-unlink window. WRITE_THROUGH waits until
  // the rename is on stable storage.
  return MoveFileExA(tmp.c_str(), path.c_str(),
                     MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH) != 0;
#else
  return std::rename(tmp.c_str(), path.c_str()) == 0;
#endif
}

inline void SyncParentDir(const std::string& path) {
#ifndef _WIN32
  std::string dir = AtomicWriteParentDir(path);
  int fd = ::open(dir.c_str(), O_RDONLY);
  if (fd < 0) return;
  ::fsync(fd);
  ::close(fd);
#else
  (void)path;
#endif
}

// Atomic file replace: write temp in the same directory, fsync,
// rename over the target. Never unlinks the destination first, so a
// crash mid-save leaves either the old file or the new one. POSIX
// metadata files are 0600.
inline bool AtomicWriteFile(const std::string& path,
                            const std::string& data) {
  std::string tmp = path + ".tmp";
  if (!WriteSyncedTempFile(tmp, data)) return false;
  if (!ReplaceFileAtomic(tmp, path)) {
    std::remove(tmp.c_str());
    return false;
  }
#ifndef _WIN32
  ::chmod(path.c_str(), 0600);
#endif
  SyncParentDir(path);
  return true;
}
inline int64_t DiskFileSize(const std::string& path) {
  std::ifstream f(path, std::ios::binary | std::ios::ate);
  if (!f) return -1;
  return (int64_t)f.tellg();
}

// ------------------------------------------------------------------
// Stall watchdog + retry backoff
// ------------------------------------------------------------------
inline bool IsStalled(const Segment& s, int64_t now_ms,
                      int64_t stall_ms = 15000) {
  return s.state == SegState::Active && s.last_data_ms > 0 &&
         now_ms - s.last_data_ms > stall_ms;
}
inline int RetryDelaySeconds(int attempt) {
  int d = 2 << std::min(std::max(attempt, 0), 5);
  return std::min(d, 60);
}

// ------------------------------------------------------------------
// Token-bucket rate limiting (global + per-download share one bucket
// type; the caller consumes from both and waits the longer wait).
// ------------------------------------------------------------------
struct TokenBucket {
  int64_t rate_bps = 0;       // 0 = unlimited
  double tokens = 0;
  int64_t last_ms = 0;
  void Refill(int64_t now_ms) {
    if (rate_bps <= 0) return;
    if (last_ms == 0) { last_ms = now_ms; tokens = (double)rate_bps; return; }
    double add = (double)rate_bps * (double)(now_ms - last_ms) / 1000.0;
    tokens = std::min((double)rate_bps, tokens + add);
    last_ms = now_ms;
  }
  // Consume n bytes; returns ms the caller should pause before the
  // next request (0 = within budget). Debt is recorded, not dropped,
  // so the long-run rate is exact.
  int64_t Consume(int64_t n, int64_t now_ms) {
    if (rate_bps <= 0) return 0;
    Refill(now_ms);
    tokens -= (double)n;
    if (tokens >= 0) return 0;
    return (int64_t)(-tokens * 1000.0 / (double)rate_bps) + 1;
  }
};

// ------------------------------------------------------------------
// Incremental SHA-256 (streaming; never load a whole file into RAM)
// ------------------------------------------------------------------
struct Sha256 {
  uint32_t h[8] = {0x6a09e667,0xbb67ae85,0x3c6ef372,0xa54ff53a,
                   0x510e527f,0x9b05688c,0x1f83d9ab,0x5be0cd19};
  uint64_t total = 0;
  unsigned char buf[64];
  size_t buflen = 0;
  static uint32_t Rotr(uint32_t x, int n) { return (x >> n) | (x << (32 - n)); }
  void Block(const unsigned char* p) {
    static const uint32_t K[64] = {
      0x428a2f98,0x71374491,0xb5c0fbcf,0xe9b5dba5,0x3956c25b,0x59f111f1,0x923f82a4,0xab1c5ed5,
      0xd807aa98,0x12835b01,0x243185be,0x550c7dc3,0x72be5d74,0x80deb1fe,0x9bdc06a7,0xc19bf174,
      0xe49b69c1,0xefbe4786,0x0fc19dc6,0x240ca1cc,0x2de92c6f,0x4a7484aa,0x5cb0a9dc,0x76f988da,
      0x983e5152,0xa831c66d,0xb00327c8,0xbf597fc7,0xc6e00bf3,0xd5a79147,0x06ca6351,0x14292967,
      0x27b70a85,0x2e1b2138,0x4d2c6dfc,0x53380d13,0x650a7354,0x766a0abb,0x81c2c92e,0x92722c85,
      0xa2bfe8a1,0xa81a664b,0xc24b8b70,0xc76c51a3,0xd192e819,0xd6990624,0xf40e3585,0x106aa070,
      0x19a4c116,0x1e376c08,0x2748774c,0x34b0bcb5,0x391c0cb3,0x4ed8aa4a,0x5b9cca4f,0x682e6ff3,
      0x748f82ee,0x78a5636f,0x84c87814,0x8cc70208,0x90befffa,0xa4506ceb,0xbef9a3f7,0xc67178f2};
    uint32_t w[64];
    for (int i = 0; i < 16; i++)
      w[i] = ((uint32_t)p[i*4] << 24) | ((uint32_t)p[i*4+1] << 16) |
             ((uint32_t)p[i*4+2] << 8) | (uint32_t)p[i*4+3];
    for (int i = 16; i < 64; i++) {
      uint32_t s0 = Rotr(w[i-15],7) ^ Rotr(w[i-15],18) ^ (w[i-15] >> 3);
      uint32_t s1 = Rotr(w[i-2],17) ^ Rotr(w[i-2],19) ^ (w[i-2] >> 10);
      w[i] = w[i-16] + s0 + w[i-7] + s1;
    }
    uint32_t a=h[0],b=h[1],c=h[2],d=h[3],e=h[4],f=h[5],g=h[6],hh=h[7];
    for (int i = 0; i < 64; i++) {
      uint32_t S1 = Rotr(e,6) ^ Rotr(e,11) ^ Rotr(e,25);
      uint32_t ch = (e & f) ^ (~e & g);
      uint32_t t1 = hh + S1 + ch + K[i] + w[i];
      uint32_t S0 = Rotr(a,2) ^ Rotr(a,13) ^ Rotr(a,22);
      uint32_t mj = (a & b) ^ (a & c) ^ (b & c);
      uint32_t t2 = S0 + mj;
      hh=g; g=f; f=e; e=d+t1; d=c; c=b; b=a; a=t1+t2;
    }
    h[0]+=a;h[1]+=b;h[2]+=c;h[3]+=d;h[4]+=e;h[5]+=f;h[6]+=g;h[7]+=hh;
  }
  void Update(const void* data, size_t n) {
    const unsigned char* p = (const unsigned char*)data;
    total += n;
    while (n > 0) {
      size_t take = std::min(n, 64 - buflen);
      std::memcpy(buf + buflen, p, take);
      buflen += take; p += take; n -= take;
      if (buflen == 64) { Block(buf); buflen = 0; }
    }
  }
  std::string FinalHex() {
    uint64_t bits = total * 8;
    unsigned char pad = 0x80;
    // Feed padding without disturbing `total` bookkeeping for bits.
    auto feed = [&](unsigned char c) {
      buf[buflen++] = c;
      if (buflen == 64) { Block(buf); buflen = 0; }
    };
    feed(pad);
    while (buflen != 56) feed(0);
    for (int i = 7; i >= 0; i--) feed((unsigned char)(bits >> (i * 8)));
    const char* hex = "0123456789abcdef";
    std::string out;
    for (int i = 0; i < 8; i++)
      for (int s = 28; s >= 0; s -= 4) out += hex[(h[i] >> s) & 15];
    return out;
  }
};

// Stream .part files (256 KiB chunks) into a temp file while hashing,
// then atomically rename temp -> final and delete the parts. Returns
// the SHA-256 hex, or "" on any I/O failure (parts are kept then).
inline std::string StreamAssemble(const std::vector<std::string>& parts,
                                  const std::string& final_path,
                                  int64_t* bytes_out = nullptr,
                                  const std::vector<int64_t>* lengths = nullptr) {
  std::string tmp = final_path + ".assembling";
  Sha256 sha;
  int64_t total = 0;
  {
    std::ofstream out(tmp, std::ios::binary | std::ios::trunc);
    if (!out) return "";
    std::vector<char> chunk(256 * 1024);
    for (size_t pi = 0; pi < parts.size(); pi++) {
      const std::string& part = parts[pi];
      int64_t limit = -1;
      if (lengths && pi < lengths->size()) limit = (*lengths)[pi];
      if (limit >= 0 && !TruncateFile(part, limit)) {
        std::remove(tmp.c_str());
        return "";
      }
      std::ifstream in(part, std::ios::binary);
      if (!in) { std::remove(tmp.c_str()); return ""; }
      int64_t taken = 0;
      while (in) {
        std::streamsize want = (std::streamsize)chunk.size();
        if (limit >= 0) {
          int64_t left = limit - taken;
          if (left <= 0) break;
          if (left < (int64_t)want) want = (std::streamsize)left;
        }
        in.read(chunk.data(), want);
        std::streamsize got = in.gcount();
        if (got > 0) {
          out.write(chunk.data(), got);
          if (!out) { std::remove(tmp.c_str()); return ""; }
          sha.Update(chunk.data(), (size_t)got);
          total += got;
          taken += got;
        }
      }
      if (limit >= 0 && taken != limit) {
        std::remove(tmp.c_str());
        return "";
      }
      if (total > kMaxDownloadBytes) { std::remove(tmp.c_str()); return ""; }
    }
    out.flush();
    if (!out) { std::remove(tmp.c_str()); return ""; }
  }
  if (std::rename(tmp.c_str(), final_path.c_str()) != 0) {
    std::remove(final_path.c_str());
    if (std::rename(tmp.c_str(), final_path.c_str()) != 0) {
      std::remove(tmp.c_str());
      return "";
    }
  }
  for (auto& part : parts) std::remove(part.c_str());
  if (bytes_out) *bytes_out = total;
  return sha.FinalHex();
}
// Hash one file by streaming it (quarantine re-check at release).
inline std::string StreamSha256File(const std::string& path,
                                    std::string* head_out = nullptr,
                                    int64_t* bytes_out = nullptr) {
  std::ifstream in(path, std::ios::binary);
  if (!in) return "";
  Sha256 sha;
  int64_t total = 0;
  std::vector<char> chunk(256 * 1024);
  bool first = true;
  while (in) {
    in.read(chunk.data(), (std::streamsize)chunk.size());
    std::streamsize got = in.gcount();
    if (got > 0) {
      if (first && head_out)
        head_out->assign(chunk.data(),
                         (size_t)std::min<std::streamsize>(got, 8192));
      first = false;
      sha.Update(chunk.data(), (size_t)got);
      total += got;
    }
  }
  if (bytes_out) *bytes_out = total;
  return sha.FinalHex();
}

// ------------------------------------------------------------------
// Magic-byte safety: real signature vs claimed extension/MIME.
// ------------------------------------------------------------------
inline std::string ExtOfName(const std::string& name) {
  std::string n = LowerAscii(name);
  auto q = n.find_first_of("?#");
  if (q != std::string::npos) n = n.substr(0, q);
  auto slash = n.find_last_of('/');
  if (slash != std::string::npos) n = n.substr(slash + 1);
  auto dot = n.find_last_of('.');
  return dot == std::string::npos ? "" : n.substr(dot + 1);
}
struct MagicVerdict {
  bool mismatch = false;   // signature contradicts extension/MIME
  bool executable = false; // real program, whatever it is called
  std::string detected;    // "windows-program", "pdf", "zip", ...
  std::string finding;
};
inline MagicVerdict MagicByteCheck(const std::string& filename,
                                   const std::string& head,
                                   const std::string& mime = "") {
  MagicVerdict v;
  std::string ext = ExtOfName(filename);
  auto starts = [&](const char* m, size_t n) {
    return head.size() >= n && head.compare(0, n, m, n) == 0;
  };
  bool mz = starts("MZ", 2);
  bool elf = starts("\x7f""ELF", 4);
  bool macho = starts("\xfe\xed\xfa\xce", 4) || starts("\xce\xfa\xed\xfe", 4) ||
               starts("\xfe\xed\xfa\xcf", 4) || starts("\xcf\xfa\xed\xfe", 4) ||
               starts("\xca\xfe\xba\xbe", 4);
  bool zip = starts("PK\x03\x04", 4) || starts("PK\x05\x06", 4);
  bool pdf = starts("%PDF", 4);
  bool png = starts("\x89PNG", 4);
  bool jpg = starts("\xff\xd8\xff", 3);
  bool gif = starts("GIF8", 4);
  bool iso = head.size() > 32773 && head.compare(32769, 5, "CD001", 5) == 0;
  std::string low_head = LowerAscii(head.substr(0, 512));
  bool html = low_head.find("<html") != std::string::npos ||
              low_head.find("<!doctype") != std::string::npos ||
              low_head.find("<script") != std::string::npos;
  if (mz) v.detected = "windows-program";
  else if (elf) v.detected = "linux-program";
  else if (macho) v.detected = "macos-program";
  else if (pdf) v.detected = "pdf";
  else if (zip) v.detected = "zip";
  else if (png) v.detected = "png";
  else if (jpg) v.detected = "jpeg";
  else if (gif) v.detected = "gif";
  else if (iso) v.detected = "iso";
  else if (html) v.detected = "html";
  v.executable = mz || elf || macho;
  auto ext_in = [&](std::initializer_list<const char*> xs) {
    for (auto x : xs) if (ext == x) return true;
    return false;
  };
  if (v.executable &&
      !ext_in({"exe","dll","scr","msi","com","dmg","pkg","appimage","elf","bin"})) {
    v.mismatch = true;
    v.finding = "Disguised executable: real signature is " + v.detected +
                " but the name ends ." + ext;
  } else if (ext == "pdf" && !head.empty() && !pdf) {
    v.mismatch = true;
    v.finding = "Named .pdf but the signature is " +
                (v.detected.empty() ? std::string("not a PDF") : v.detected);
  } else if (ext_in({"png"}) && !head.empty() && !png) {
    v.mismatch = true; v.finding = "Named .png but the signature is not PNG";
  } else if (ext_in({"jpg","jpeg"}) && !head.empty() && !jpg) {
    v.mismatch = true; v.finding = "Named ." + ext + " but the signature is not JPEG";
  } else if (html && ext_in({"pdf","doc","docx","xls","xlsx","zip","png","jpg","iso"})) {
    v.mismatch = true;
    v.finding = "HTML page disguised as ." + ext;
  }
  std::string m = LowerAscii(mime);
  if (!v.mismatch && v.executable &&
      (m.rfind("application/pdf", 0) == 0 || m.rfind("image/", 0) == 0 ||
       m.rfind("text/", 0) == 0)) {
    v.mismatch = true;
    v.finding = "Executable signature served as " + mime;
  }
  return v;
}

// Auto-categorisation folder routing by type.
inline std::string CategoryRoute(const std::string& name) {
  std::string e = ExtOfName(name);
  auto in = [&](std::initializer_list<const char*> xs) {
    for (auto x : xs) if (e == x) return true;
    return false;
  };
  if (in({"pdf","doc","docx","xls","xlsx","ppt","pptx","odt","txt","md","csv","epub"}))
    return "Documents";
  if (in({"zip","tar","gz","xz","bz2","7z","rar","zst"})) return "Archives";
  if (in({"exe","msi","dmg","pkg","deb","rpm","appimage","apk","iso","img"}))
    return "Software";
  if (in({"mp4","webm","mkv","mov","avi","mp3","wav","ogg","flac","m4a","ts"}))
    return "Media";
  if (in({"png","jpg","jpeg","gif","webp","svg","bmp"})) return "Images";
  if (in({"json","parquet","arrow","feather","h5","hdf5","npy","npz","sqlite","db"}))
    return "Datasets";
  return "Other";
}

// ------------------------------------------------------------------
// Smart queue + scheduler
// ------------------------------------------------------------------
struct QueuePolicy {
  int max_parallel = 2;
  bool sequential = false;
  int sched_start_hour = -1;  // -1 = always
  int sched_end_hour = -1;
  bool wifi_only = false;
};
inline bool InScheduleWindow(int hour, int start_hour, int end_hour) {
  if (start_hour < 0 || end_hour < 0 || start_hour == end_hour) return true;
  if (start_hour < end_hour) return hour >= start_hour && hour < end_hour;
  return hour >= start_hour || hour < end_hour;
}
inline bool QueueMayStart(const QueuePolicy& p, int active, int hour,
                          bool on_wifi) {
  if (p.wifi_only && !on_wifi) return false;
  if (!InScheduleWindow(hour, p.sched_start_hour, p.sched_end_hour))
    return false;
  int limit = p.sequential ? 1 : std::max(1, p.max_parallel);
  return active < limit;
}

// ------------------------------------------------------------------
// 1-click page grabber: direct downloadable files on a page.
// Non-DRM only: stream manifests are left to the video flow, and
// anything declaring protection is never offered.
// ------------------------------------------------------------------
inline bool IsGrabbableUrl(const std::string& url) {
  std::string e = ExtOfName(url);
  static const char* ok[] = {"pdf","iso","img","zip","tar","gz","xz","7z",
    "rar","deb","rpm","dmg","pkg","msi","exe","apk","csv","json","parquet",
    "mp4","webm","mkv","mov","mp3","wav","ogg","flac","epub","docx","xlsx",
    "pptx","odt"};
  for (auto x : ok) if (e == x) return true;
  return false;
}
inline std::string ResolveRelative(const std::string& base,
                                   const std::string& rel) {
  if (rel.rfind("http://", 0) == 0 || rel.rfind("https://", 0) == 0)
    return rel;
  auto scheme_end = base.find("://");
  if (scheme_end == std::string::npos) return rel;
  auto host_end = base.find('/', scheme_end + 3);
  std::string origin =
      host_end == std::string::npos ? base : base.substr(0, host_end);
  if (rel.rfind("//", 0) == 0)
    return base.substr(0, scheme_end) + ":" + rel;
  if (!rel.empty() && rel[0] == '/') return origin + rel;
  auto slash = base.find_last_of('/');
  return (slash == std::string::npos ? origin + "/"
                                     : base.substr(0, slash + 1)) + rel;
}
inline std::vector<std::string> ExtractDownloadCandidates(
    const std::string& html, const std::string& base_url) {
  std::vector<std::string> out;
  std::string low = LowerAscii(html);
  if (low.find("contentprotection") != std::string::npos ||
      low.find("widevine") != std::string::npos ||
      low.find("fairplay") != std::string::npos)
    return out;  // protected page: offer nothing
  size_t pos = 0;
  while (pos < low.size()) {
    size_t p = low.find("href", pos);
    size_t s = low.find("src", pos);
    size_t at = std::min(p == std::string::npos ? low.size() : p,
                         s == std::string::npos ? low.size() : s);
    if (at >= low.size()) break;
    size_t eq = low.find('=', at);
    if (eq == std::string::npos) break;
    size_t q = eq + 1;
    while (q < html.size() && (html[q] == ' ' || html[q] == '\t')) q++;
    if (q >= html.size() || (html[q] != '"' && html[q] != '\'')) {
      pos = eq + 1;
      continue;
    }
    char quote = html[q++];
    size_t end = html.find(quote, q);
    if (end == std::string::npos) break;
    std::string url = html.substr(q, end - q);
    pos = end + 1;
    if (url.empty() || url[0] == '#' ||
        url.rfind("javascript:", 0) == 0 || url.rfind("data:", 0) == 0 ||
        url.rfind("blob:", 0) == 0)
      continue;
    std::string abs = ResolveRelative(base_url, url);
    if (!IsGrabbableUrl(abs)) continue;
    if (std::find(out.begin(), out.end(), abs) == out.end())
      out.push_back(abs);
  }
  return out;
}

}  // namespace dl
}  // namespace mewpaw
