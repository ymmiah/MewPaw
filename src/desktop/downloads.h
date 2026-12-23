// MewPaw download manager core: segmented planning, categories,
// quarantine verdicts, HLS/DASH playlist parsing. Original code.
// Engine choice (researched): own segmented engine over the browser
// engine's network stack - no extra dependency, no extra licence,
// TLS/cookies/proxy already handled. Segmented libraries under
// strong copyleft were rejected (dual-licensing conflict); a second
// TLS stack was rejected as needless weight.
#pragma once
#include <algorithm>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <initializer_list>
#include <string>
#include <vector>
#include "filterlist.h"  // Sha256Hex, FLow
#include "../core/downloader/mewpaw_dl_core.h"  // shared PAW-03 core

namespace mewpaw {

// Segment state (idle|active|done|error) lives in the shared core so
// desktop/Android/iOS agree on launch/retry/steal rules.
using Segment = dl::Segment;

inline std::vector<Segment> PlanSegments(int64_t total, int want) {
  // Turbo adaptive segmentation from the shared core (4-16 streams).
  return dl::PlanSegments(total, want);
}
inline int64_t SegmentsDone(const std::vector<Segment>& segs) {
  return dl::SegmentsDone(segs);
}
inline std::string ExtOf(const std::string& name) {
  std::string n = FLow(name);
  auto q = n.find_first_of("?#"); if (q != std::string::npos) n = n.substr(0, q);
  auto slash = n.find_last_of('/');
  if (slash != std::string::npos) n = n.substr(slash + 1);
  auto dot = n.find_last_of('.');
  return dot == std::string::npos ? "" : n.substr(dot + 1);
}
inline std::string CategoryOf(const std::string& name) {
  std::string e = ExtOf(name);
  auto in = [&](std::initializer_list<const char*> xs) {
    for (auto x : xs) if (e == x) return true;
    return false;
  };
  if (in({"exe","msi","dmg","pkg","deb","rpm","appimage","apk","iso","img"})) return "Programs";
  if (in({"mp4","webm","mkv","mov","avi","mp3","wav","ogg","flac","m4a","ts"})) return "Media";
  if (in({"pdf","doc","docx","xls","xlsx","ppt","pptx","odt","txt","md","csv"})) return "Documents";
  if (in({"zip","tar","gz","xz","bz2","7z","rar","zst"})) return "Archives";
  if (in({"png","jpg","jpeg","gif","webp","svg","bmp"})) return "Images";
  return "Other";
}
inline std::string FileNameOf(const std::string& url) {
  std::string u = url;
  auto q = u.find_first_of("?#"); if (q != std::string::npos) u = u.substr(0, q);
  auto slash = u.find_last_of('/');
  std::string n = slash == std::string::npos ? u : u.substr(slash + 1);
  return n.empty() ? "download" : n;
}
// Duplicate handling: name (2).ext, name (3).ext ...
inline std::string DedupeName(const std::string& name,
                              const std::vector<std::string>& existing) {
  auto taken = [&](const std::string& n) {
    return std::find(existing.begin(), existing.end(), n) != existing.end();
  };
  if (!taken(name)) return name;
  std::string ext = ExtOf(name);
  std::string stem = ext.empty() ? name : name.substr(0, name.size() - ext.size() - 1);
  for (int i = 2; i < 1000; i++) {
    std::string c = stem + " (" + std::to_string(i) + ")" +
                    (ext.empty() ? "" : "." + ext);
    if (!taken(c)) return c;
  }
  return name;
}
inline int RetryDelaySeconds(int attempt) {  // exponential backoff, capped
  int d = 2 << std::min(attempt, 5);
  return std::min(d, 60);
}
// Scheduler: run only inside [start_hour, end_hour); -1 = always.
inline bool InScheduleWindow(int hour, int start_hour, int end_hour) {
  if (start_hour < 0 || end_hour < 0 || start_hour == end_hour) return true;
  if (start_hour < end_hour) return hour >= start_hour && hour < end_hour;
  return hour >= start_hour || hour < end_hour;  // overnight window
}

// ---- Quarantine verdict (before release; speed never bypasses) ----
struct Quarantine {
  std::string verdict;   // "clean" | "caution" | "danger"
  std::vector<std::string> findings;
  std::string sha256;
};
inline bool StartsWith(const std::string& d, const char* magic, size_t n) {
  return d.size() >= n && d.compare(0, n, magic, n) == 0;
}
inline Quarantine QuarantineCheck(const std::string& filename,
                                  const std::string& data,
                                  const std::string& expected_sha256) {
  Quarantine q;
  q.sha256 = Sha256Hex(data);
  std::string ext = ExtOf(filename);
  std::string low_name = FLow(filename);
  bool danger = false, caution = false;
  if (!expected_sha256.empty() && FLow(expected_sha256) != q.sha256) {
    q.findings.push_back("SHA-256 does not match the expected hash");
    danger = true;
  }
  // Double extension: invoice.pdf.exe
  {
    std::string stem = low_name;
    auto d1 = stem.find_last_of('.');
    if (d1 != std::string::npos && d1 > 0) {
      std::string inner = ExtOf(stem.substr(0, d1));
      static const char* doc[] = {"pdf","doc","docx","xls","xlsx","jpg","png","txt"};
      static const char* run[] = {"exe","scr","bat","cmd","ps1","vbs","js","jar","msi","com","hta","lnk"};
      bool docish = false, runish = false;
      for (auto x : doc) if (inner == x) docish = true;
      for (auto x : run) if (ext == x) runish = true;
      if (docish && runish) {
        q.findings.push_back("Double extension disguises a program as a document");
        danger = true;
      }
    }
  }
  bool is_mz = StartsWith(data, "MZ", 2);
  bool is_elf = StartsWith(data, "\x7f""ELF", 4);
  bool is_zip = StartsWith(data, "PK\x03\x04", 4);
  bool is_pdf = StartsWith(data, "%PDF", 4);
  bool is_html = false;
  {
    std::string head = FLow(data.substr(0, 512));
    is_html = head.find("<html") != std::string::npos ||
              head.find("<!doctype") != std::string::npos ||
              head.find("<script") != std::string::npos;
  }
  auto ext_in = [&](std::initializer_list<const char*> xs) {
    for (auto x : xs) if (ext == x) return true;
    return false;
  };
  if (is_mz && !ext_in({"exe","dll","scr","msi","com"})) {
    q.findings.push_back("File is really a Windows program but named ." + ext);
    danger = true;
  }
  if (is_elf && ext_in({"pdf","jpg","png","txt","docx","mp4"})) {
    q.findings.push_back("File is really a Linux program but named ." + ext);
    danger = true;
  }
  if (is_mz || is_elf || ext_in({"exe","msi","dmg","pkg","scr","bat","ps1","vbs","hta","lnk","jar","apk"})) {
    q.findings.push_back("Program file: only run it if you trust the source. "
                         "Publisher signature is not verified by MewPaw yet");
    caution = true;
  }
  if (ext == "pdf" && !is_pdf && !data.empty()) {
    q.findings.push_back("Named .pdf but the contents are not a PDF");
    danger = true;
  }
  if (is_html && ext_in({"pdf","doc","docx","xls","xlsx","zip","png","jpg"})) {
    q.findings.push_back("HTML page disguised as ." + ext +
                         " (possible HTML smuggling)");
    danger = true;
  }
  if (is_html && (ext == "html" || ext == "htm")) {
    std::string low = FLow(data);
    if (low.find("atob(") != std::string::npos &&
        (low.find("blob") != std::string::npos ||
         low.find("download") != std::string::npos)) {
      q.findings.push_back("Page builds a download in code (HTML smuggling pattern)");
      caution = true;
    }
  }
  // Macro documents: Office zip containing a macro project, or legacy OLE.
  if (is_zip && ext_in({"docx","xlsx","pptx","docm","xlsm","pptm","zip"})) {
    if (data.find("vbaProject") != std::string::npos ||
        data.find("macros/") != std::string::npos) {
      q.findings.push_back("Document contains macros - they can run code");
      caution = true;
    }
  }
  if (StartsWith(data, "\xd0\xcf\x11\xe0", 4) &&
      ext_in({"doc","xls","ppt"})) {
    q.findings.push_back("Old-format Office document - macros possible, "
                         "open with macros disabled");
    caution = true;
  }
  if (ext_in({"iso","img","vhd","vhdx"})) {
    q.findings.push_back("Disk image: contents bypass normal download checks");
    caution = true;
  }
  if (data.empty()) { q.findings.push_back("File is empty"); caution = true; }
  q.verdict = danger ? "danger" : caution ? "caution" : "clean";
  if (q.findings.empty())
    q.findings.push_back("No suspicious signs found. SHA-256 recorded.");
  return q;
}

// ---- Video streams: HLS / DASH parsing, protected refusal ----
struct VideoVariant {
  std::string url, label, kind;  // kind: video|audio|subtitles
  int bandwidth = 0, width = 0, height = 0;
};
struct Playlist {
  bool ok = false, is_protected = false;
  std::string protection_note;
  std::vector<VideoVariant> variants;   // master playlist choices
  std::vector<std::string> segments;    // media playlist segment URLs
  std::string init_segment;             // DASH/HLS init segment if any
};
inline std::string ResolveUrl(const std::string& base, const std::string& rel) {
  if (rel.rfind("http://", 0) == 0 || rel.rfind("https://", 0) == 0) return rel;
  auto scheme_end = base.find("://");
  if (scheme_end == std::string::npos) return rel;
  auto host_end = base.find('/', scheme_end + 3);
  std::string origin = host_end == std::string::npos ? base
                                                     : base.substr(0, host_end);
  if (rel.rfind("//", 0) == 0)
    return base.substr(0, scheme_end) + ":" + rel;
  if (!rel.empty() && rel[0] == '/') return origin + rel;
  std::string dir = base.substr(0, base.find_last_of('/') + 1);
  return dir + rel;
}
inline std::string Attr(const std::string& line, const std::string& key) {
  auto p = line.find(key + "=");
  if (p == std::string::npos) return "";
  p += key.size() + 1;
  if (p < line.size() && line[p] == '"') {
    auto e = line.find('"', p + 1);
    return e == std::string::npos ? "" : line.substr(p + 1, e - p - 1);
  }
  auto e = line.find_first_of(", \r\n", p);
  return line.substr(p, e == std::string::npos ? std::string::npos : e - p);
}
inline int64_t ClampAttrInt(const std::string& v, int64_t lo, int64_t hi) {
  if (v.empty()) return lo;
  char* end = nullptr;
  long long n = std::strtoll(v.c_str(), &end, 10);
  if (end == v.c_str()) return lo;
  return std::max(lo, std::min(hi, (int64_t)n));
}
inline Playlist ParseHls(const std::string& text, const std::string& base) {
  Playlist pl;
  if (text.find("#EXTM3U") == std::string::npos) return pl;
  pl.ok = true;
  std::vector<std::string> lines;
  size_t pos = 0;
  while (pos <= text.size()) {
    auto e = text.find('\n', pos);
    std::string line = text.substr(pos, e == std::string::npos
                                            ? std::string::npos : e - pos);
    if (!line.empty() && line.back() == '\r') line.pop_back();
    lines.push_back(line);
    if (e == std::string::npos) break;
    pos = e + 1;
  }
  for (size_t i = 0; i < lines.size(); i++) {
    const std::string& line = lines[i];
    if (line.rfind("#EXT-X-KEY", 0) == 0) {
      std::string method = Attr(line, "METHOD");
      if (!method.empty() && FLow(method) != "none") {
        pl.is_protected = true;
        pl.protection_note = "This stream is encrypted/protected (" + method +
            "). MewPaw does not download protected streams.";
      }
    } else if (line.rfind("#EXT-X-SESSION-KEY", 0) == 0) {
      pl.is_protected = true;
      pl.protection_note = "This stream declares protected playback. "
                           "MewPaw does not download protected streams.";
    } else if (line.rfind("#EXT-X-MEDIA", 0) == 0) {
      std::string type = FLow(Attr(line, "TYPE"));
      std::string uri = Attr(line, "URI");
      if (!uri.empty() && (type == "audio" || type == "subtitles")) {
        VideoVariant v;
        v.kind = type; v.url = ResolveUrl(base, uri);
        v.label = Attr(line, "NAME");
        std::string lang = Attr(line, "LANGUAGE");
        if (!lang.empty()) v.label += " (" + lang + ")";
        if (v.label.empty()) v.label = type;
        if (pl.variants.size() < 10000) pl.variants.push_back(v);
      }
    } else if (line.rfind("#EXT-X-STREAM-INF", 0) == 0) {
      VideoVariant v; v.kind = "video";
      v.bandwidth = (int)ClampAttrInt(Attr(line, "BANDWIDTH"), 0, 2000000000);
      std::string res = Attr(line, "RESOLUTION");
      auto x = res.find('x');
      if (x != std::string::npos) {
        v.width = (int)ClampAttrInt(res.substr(0, x), 0, 100000);
        v.height = (int)ClampAttrInt(res.substr(x + 1), 0, 100000);
      }
      v.label = v.height ? std::to_string(v.height) + "p" : "video";
      if (v.bandwidth)
        v.label += " · " + std::to_string(v.bandwidth / 1000) + " kbps";
      for (size_t j = i + 1; j < lines.size(); j++)
        if (!lines[j].empty() && lines[j][0] != '#') {
          v.url = ResolveUrl(base, lines[j]); break;
        }
      if (!v.url.empty() && pl.variants.size() < 10000) pl.variants.push_back(v);
    } else if (line.rfind("#EXT-X-MAP", 0) == 0) {
      std::string uri = Attr(line, "URI");
      if (!uri.empty()) pl.init_segment = ResolveUrl(base, uri);
    } else if (!line.empty() && line[0] != '#') {
      if (pl.segments.size() >= 10000) break;
      pl.segments.push_back(ResolveUrl(base, line));
    }
  }
  std::sort(pl.variants.begin(), pl.variants.end(),
            [](const VideoVariant& a, const VideoVariant& b) {
              if (a.kind != b.kind) return (a.kind=="video") > (b.kind=="video");
              return a.bandwidth > b.bandwidth;
            });
  return pl;
}
inline Playlist ParseDash(const std::string& text, const std::string& base) {
  Playlist pl;
  if (text.find("<MPD") == std::string::npos) return pl;
  pl.ok = true;
  std::string low = FLow(text);
  if (low.find("contentprotection") != std::string::npos) {
    pl.is_protected = true;
    pl.protection_note = "This stream declares protected playback (DRM). "
                         "MewPaw does not download protected streams.";
    return pl;
  }
  // Basic: representation list with bandwidth/resolution; segment
  // templates resolved for the chosen representation at download time.
  size_t pos = 0;
  for (int tags = 0; tags < 10000; tags++) {
    auto p = text.find("<Representation", pos);
    if (p == std::string::npos) break;
    size_t after = p + 15;
    if (after < text.size() && text[after] != ' ' && text[after] != '>' &&
        text[after] != '/' && text[after] != '\t' && text[after] != '\n') {
      pos = after; continue;
    }
    auto e = text.find('>', p);
    if (e == std::string::npos) { pl.ok = false; return pl; }  // D21
    std::string tag = text.substr(p, e - p);
    VideoVariant v; v.kind = "video";
    v.bandwidth = (int)ClampAttrInt(Attr(tag, "bandwidth"), 0, 2000000000);
    v.width = (int)ClampAttrInt(Attr(tag, "width"), 0, 100000);
    v.height = (int)ClampAttrInt(Attr(tag, "height"), 0, 100000);
    v.label = v.height ? std::to_string(v.height) + "p" : "video";
    if (v.bandwidth)
      v.label += " · " + std::to_string(v.bandwidth / 1000) + " kbps";
    v.url = base;
    pl.variants.push_back(v);
    pos = e + 1;
  }
  if (pl.variants.empty()) {
    VideoVariant v; v.kind = "video"; v.label = "video"; v.url = base;
    pl.variants.push_back(v);
  }
  return pl;
}
// DASH segment URLs for one representation index (SegmentTemplate +
// SegmentTimeline-free $Number$ form; other forms labelled partial).
inline std::vector<std::string> DashSegmentUrls(const std::string& text,
                                                const std::string& base,
                                                std::string* init_out) {
  std::vector<std::string> out;
  std::string media = Attr(text, "media");
  std::string init = Attr(text, "initialization");
  if (init_out && !init.empty()) *init_out = ResolveUrl(base, init);
  if (media.empty() || media.find("$Number$") == std::string::npos)
    return out;  // unsupported template form - caller labels partial
  int64_t start = ClampAttrInt(Attr(text, "startNumber"), 1, 1000000000);
  int64_t count = 0;
  size_t pos = 0;
  for (int tags = 0; tags < 10000; tags++) {
    auto p = text.find("<S ", pos);
    if (p == std::string::npos) break;
    auto e = text.find('>', p);
    if (e == std::string::npos) return {};  // D21
    std::string tag = text.substr(p, e - p);
    int64_t r = ClampAttrInt(Attr(tag, "r"), 0, 10000);
    count += 1 + (r > 0 ? r : 0);
    if (count > 10000) return {};
    pos = e + 1;
  }
  if (count <= 0) count = 0;
  for (int64_t i = 0; i < count; i++) {
    std::string u = media;
    auto p = u.find("$Number$");
    u.replace(p, 8, std::to_string(start + i));
    out.push_back(ResolveUrl(base, u));
  }
  return out;
}
inline bool LooksLikeStream(const std::string& url) {
  std::string e = ExtOf(url);
  return e == "m3u8" || e == "mpd";
}
inline bool LooksLikeMediaFile(const std::string& url) {
  std::string e = ExtOf(url);
  return e == "mp4" || e == "webm" || e == "mkv" || e == "mov" ||
         e == "mp3" || e == "m4a" || e == "ogg";
}

// ---- Download manager v2 helpers (pure, tested) ----
// Category rules: "epub=Documents,iso=Programs" overrides CategoryOf.
inline std::string CategoryWithRules(const std::string& name,
                                     const std::string& rules) {
  std::string ext = ExtOf(name);
  size_t pos = 0;
  while (pos < rules.size()) {
    auto comma = rules.find(',', pos);
    std::string one = rules.substr(
        pos, comma == std::string::npos ? std::string::npos : comma - pos);
    auto eq = one.find('=');
    if (eq != std::string::npos) {
      std::string e = FLow(one.substr(0, eq));
      std::string cat = one.substr(eq + 1);
      while (!e.empty() && (e.front() == ' ' || e.front() == '.')) e.erase(e.begin());
      while (!e.empty() && e.back() == ' ') e.pop_back();
      while (!cat.empty() && cat.front() == ' ') cat.erase(cat.begin());
      while (!cat.empty() && cat.back() == ' ') cat.pop_back();
      // Category becomes a folder name: letters/digits/space/-/_ only.
      std::string clean;
      for (char c : cat)
        if (isalnum((unsigned char)c) || c == ' ' || c == '-' || c == '_')
          clean += c;
      if (!ext.empty() && e == ext && !clean.empty() && clean == cat)
        return clean;  // any stripped char = rule refused, not guessed
    }
    if (comma == std::string::npos) break;
    pos = comma + 1;
  }
  return CategoryOf(name);
}
// Import list: one http/https address per line; blanks/comments skipped,
// duplicates removed, anything else refused (never guessed).
inline std::vector<std::string> ParseImportList(const std::string& text) {
  std::vector<std::string> out;
  size_t pos = 0;
  while (pos <= text.size()) {
    auto nl = text.find('\n', pos);
    std::string line = text.substr(
        pos, nl == std::string::npos ? std::string::npos : nl - pos);
    while (!line.empty() && (line.back() == '\r' || line.back() == ' ' ||
                             line.back() == '\t')) line.pop_back();
    size_t b = line.find_first_not_of(" \t");
    if (b != std::string::npos) line = line.substr(b); else line.clear();
    if (!line.empty() && line[0] != '#' &&
        (line.rfind("https://", 0) == 0 || line.rfind("http://", 0) == 0) &&
        line.find_first_of(" \t\"'<>") == std::string::npos &&
        std::find(out.begin(), out.end(), line) == out.end())
      out.push_back(line);
    if (nl == std::string::npos) break;
    pos = nl + 1;
  }
  return out;
}
inline std::string ExportList(const std::vector<std::string>& urls) {
  std::string out;
  for (auto& u : urls) { out += u; out += "\n"; }
  return out;
}
inline int64_t EtaSeconds(int64_t done, int64_t total, double speed) {
  if (total <= 0 || done >= total || speed <= 0) return -1;
  return (int64_t)((double)(total - done) / speed) + 1;
}
// Mirror fallback: attempt 0 = primary, then mirrors in order, wrapping.
inline std::string MirrorUrl(const std::string& primary,
                             const std::vector<std::string>& mirrors,
                             int attempt) {
  if (mirrors.empty() || attempt <= 0) return primary;
  return mirrors[(size_t)(attempt - 1) % mirrors.size()];
}
inline bool BulkApplies(const std::string& op, const std::string& status) {
  if (op == "pause")
    return status == "downloading" || status == "queued" ||
           status == "scheduled";
  if (op == "resume") return status == "paused" || status == "error";
  if (op == "cancel") return status != "done" && status != "quarantine";
  if (op == "clear-done") return status == "done";
  return false;
}

// A restored quarantine row is only releasable if it names a file
// directly inside the quarantine directory and carries the SHA-256
// recorded when it was checked. Anything else is refused, never guessed.
inline bool QuarantineIdentityValid(const std::string& final_path,
                                    const std::string& quarantine_dir,
                                    const std::string& sha256) {
  if (final_path.empty() || quarantine_dir.empty()) return false;
  std::string prefix = quarantine_dir + "/";
  if (final_path.rfind(prefix, 0) != 0) return false;
  std::string leaf = final_path.substr(prefix.size());
  if (leaf.empty() || leaf.find('/') != std::string::npos ||
      leaf.find('\\') != std::string::npos || leaf == "." || leaf == "..")
    return false;
  if (sha256.size() != 64) return false;
  for (char c : sha256)
    if (!((c >= '0' && c <= '9') || (c >= 'a' && c <= 'f'))) return false;
  return true;
}

// Move a quarantined file to its release destination, verifying the
// result. Returns true only if dest exists with the expected SHA-256;
// on false the source is retained and no partial dest is left behind.
// force_copy exists so tests can exercise the copy path on one volume.
inline bool ReleaseQuarantineFile(const std::string& src,
                                  const std::string& dest,
                                  const std::string& expected_sha256,
                                  bool force_copy = false) {
  if (src.empty() || dest.empty() || expected_sha256.size() != 64)
    return false;
  if (dl::StreamSha256File(src) != expected_sha256) return false;
  if (!force_copy && std::rename(src.c_str(), dest.c_str()) == 0) {
    if (dl::StreamSha256File(dest) == expected_sha256) return true;
    std::rename(dest.c_str(), src.c_str());  // put it back; report failure
    return false;
  }
  std::string partial = dest + ".releasing";
  int64_t copied = 0;
  {
    std::ifstream in(src, std::ios::binary);
    if (!in) return false;
    std::ofstream out(partial, std::ios::binary | std::ios::trunc);
    if (!out) return false;
    std::vector<char> chunk(256 * 1024);
    while (in) {
      in.read(chunk.data(), (std::streamsize)chunk.size());
      std::streamsize got = in.gcount();
      if (got > 0) {
        out.write(chunk.data(), got);
        if (!out) { std::remove(partial.c_str()); return false; }
        copied += got;
      }
    }
    if (in.bad()) { std::remove(partial.c_str()); return false; }
    out.flush();
    if (!out) { std::remove(partial.c_str()); return false; }
  }  // close before hashing/renaming (Windows)
  if (copied != dl::DiskFileSize(src) ||
      dl::StreamSha256File(partial) != expected_sha256 ||
      std::rename(partial.c_str(), dest.c_str()) != 0) {
    std::remove(partial.c_str());
    return false;
  }
  std::remove(src.c_str());  // only after dest is verified in place
  return true;
}

}  // namespace mewpaw
