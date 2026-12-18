// Quick error report: pure logic, no CEF, no I/O, no network.
//
// Privacy contract: a report is built only from what the user typed,
// the app version, the operating system name, and the tail of the
// local error log. Nothing here reads the vault, history, bookmarks
// or cookies, and nothing is sent anywhere by this header. Redaction
// runs when the log is written and again when a report is built, so
// a secret pasted into the description or left in an old log line is
// removed before the report can leave the machine.
#pragma once
#include <cctype>
#include <cstddef>
#include <string>
#include <vector>

namespace mewpaw {

struct RedactOptions {
  // Site addresses are removed unless the user explicitly opted in.
  // Even then, secrets, emails, home paths and IP addresses inside
  // the text are still removed.
  bool keep_urls = false;
  // The user's home directory, replaced with "~" wherever it appears.
  std::string home_dir;
};

namespace report_detail {
inline std::string Low(const std::string& s) {
  std::string o = s;
  for (auto& c : o) c = (char)std::tolower((unsigned char)c);
  return o;
}
inline bool WordChar(char c) {
  return std::isalnum((unsigned char)c) || c == '_' || c == '-';
}
inline bool StartsWithAt(const std::string& low, size_t pos,
                         const char* needle) {
  size_t n = std::string(needle).size();
  return pos + n <= low.size() && low.compare(pos, n, needle) == 0;
}
// End of a "value" run: stops at whitespace and common delimiters.
inline size_t ValueEnd(const std::string& s, size_t pos) {
  while (pos < s.size()) {
    char c = s[pos];
    if (std::isspace((unsigned char)c) || c == ',' || c == ';' ||
        c == '&' || c == ')' || c == ']' || c == '}' || c == '<' ||
        c == '>' || c == '"' || c == '\'')
      break;
    pos++;
  }
  return pos;
}

// password=..., token: ..., api_key = "...", Authorization: Bearer x
inline std::string RedactKeyValues(const std::string& in) {
  static const char* kKeys[] = {
      "password", "passwd", "pwd", "passphrase", "token",
      "access_token", "refresh_token", "id_token", "api_key",
      "apikey", "api-key", "secret", "client_secret", "authorization",
      "auth", "cookie", "session_id", "sessionid", "private_key",
      "private-key", "credential", "credentials"};
  std::string low = Low(in), out;
  size_t i = 0;
  while (i < in.size()) {
    bool matched = false;
    if (i == 0 || !WordChar(in[i - 1])) {
      for (const char* key : kKeys) {
        size_t klen = std::string(key).size();
        if (!StartsWithAt(low, i, key)) continue;
        size_t p = i + klen;
        // Optional closing quote of a JSON-style key: "password": ...
        if (p < in.size() && (in[p] == '"' || in[p] == '\'')) p++;
        while (p < in.size() && (in[p] == ' ' || in[p] == '\t')) p++;
        if (p >= in.size() || (in[p] != '=' && in[p] != ':')) continue;
        p++;
        while (p < in.size() && (in[p] == ' ' || in[p] == '\t')) p++;
        // "Authorization: Bearer <token>" / "Basic <token>".
        if (StartsWithAt(low, p, "bearer ") || StartsWithAt(low, p, "basic "))
          p = in.find(' ', p) + 1;
        if (p >= in.size()) continue;
        size_t vstart = p, vend;
        if (in[p] == '"' || in[p] == '\'') {
          char q = in[p];
          vend = in.find(q, p + 1);
          if (vend == std::string::npos) vend = in.size();
          else vend++;  // include the closing quote
          vstart = p;
        } else {
          vend = ValueEnd(in, p);
        }
        if (vend <= vstart) continue;
        out += in.substr(i, vstart - i);
        out += "[removed]";
        i = vend;
        matched = true;
        break;
      }
      // Bare "Bearer <token>" with no key in front of it.
      if (!matched && StartsWithAt(low, i, "bearer ") &&
          i + 7 < in.size() && !std::isspace((unsigned char)in[i + 7])) {
        size_t vend = ValueEnd(in, i + 7);
        if (vend > i + 7 + 7) {  // long enough to be a token, not a word
          out += in.substr(i, 7);
          out += "[removed]";
          i = vend;
          matched = true;
        }
      }
    }
    if (!matched) out += in[i++];
  }
  return out;
}

// Well-known credential shapes, wherever they appear.
inline std::string RedactKnownTokens(const std::string& in) {
  static const char* kPrefixes[] = {
      "github_pat_", "ghp_", "gho_", "ghu_", "ghs_", "ghr_",
      "sk-ant-", "sk-proj-", "sk-", "xoxb-", "xoxp-", "xoxa-",
      "xoxr-", "xoxs-", "glpat-", "hf_", "npm_", "AIza", "AKIA"};
  std::string low = Low(in), out;
  size_t i = 0;
  while (i < in.size()) {
    bool matched = false;
    if (i == 0 || !WordChar(in[i - 1])) {
      for (const char* pre : kPrefixes) {
        size_t plen = std::string(pre).size();
        if (!StartsWithAt(low, i, Low(pre).c_str())) continue;
        size_t vend = i + plen;
        while (vend < in.size() &&
               (std::isalnum((unsigned char)in[vend]) ||
                in[vend] == '_' || in[vend] == '-' || in[vend] == '.'))
          vend++;
        if (vend - (i + plen) < 8) continue;  // too short to be a token
        out += "[token removed]";
        i = vend;
        matched = true;
        break;
      }
      // JSON web token: eyJ........
      if (!matched && StartsWithAt(in, i, "eyJ")) {
        size_t vend = i;
        int dots = 0;
        while (vend < in.size() &&
               (std::isalnum((unsigned char)in[vend]) ||
                in[vend] == '_' || in[vend] == '-' || in[vend] == '.')) {
          if (in[vend] == '.') dots++;
          vend++;
        }
        if (dots == 2 && vend - i >= 30) {
          out += "[token removed]";
          i = vend;
          matched = true;
        }
      }
    }
    if (!matched) out += in[i++];
  }
  return out;
}

inline std::string RedactUrls(const std::string& in, bool keep) {
  static const char* kSchemes[] = {"https://", "http://", "ftp://",
                                   "file://", "wss://", "ws://"};
  std::string low = Low(in), out;
  size_t i = 0;
  while (i < in.size()) {
    size_t scheme_len = 0;
    for (const char* s : kSchemes)
      if (StartsWithAt(low, i, s)) scheme_len = std::string(s).size();
    bool www = StartsWithAt(low, i, "www.") &&
               (i == 0 || !WordChar(in[i - 1]));
    if (scheme_len || www) {
      size_t vend = ValueEnd(in, i);
      // Leave trailing sentence punctuation in place.
      while (vend > i && (in[vend - 1] == '.' || in[vend - 1] == '!' ||
                          in[vend - 1] == '?' || in[vend - 1] == ':'))
        vend--;
      if (keep) {
        std::string url = in.substr(i, vend - i);
        // Even an opted-in address never carries userinfo secrets:
        // scheme://user:password@host -> scheme://[removed]@host
        size_t auth = url.find("://");
        size_t at = url.find('@');
        size_t slash = auth == std::string::npos
                           ? std::string::npos
                           : url.find('/', auth + 3);
        if (auth != std::string::npos && at != std::string::npos &&
            at > auth + 3 &&
            (slash == std::string::npos || at < slash))
          url = url.substr(0, auth + 3) + "[removed]" + url.substr(at);
        out += url;
      } else {
        out += "[address removed]";
      }
      i = vend;
      continue;
    }
    // Bare host/path with no scheme, e.g. example.com/private/page.
    if (!keep && (i == 0 || (!WordChar(in[i - 1]) && in[i - 1] != '.' &&
                             in[i - 1] != '/' && in[i - 1] != '@')) &&
        std::isalnum((unsigned char)in[i])) {
      size_t p = i;
      int labels = 0;
      bool ok = true;
      while (p < in.size()) {
        size_t start = p;
        while (p < in.size() &&
               (std::isalnum((unsigned char)in[p]) || in[p] == '-'))
          p++;
        if (p == start) { ok = false; break; }
        labels++;
        if (p < in.size() && in[p] == '.') { p++; continue; }
        break;
      }
      // host.tld/path always counts. A bare host.tld counts only
      // with a common site ending, so version numbers and file
      // names (main.cc, ui.html, notes.md) are left alone.
      bool has_path = p < in.size() && in[p] == '/';
      if (ok && labels >= 2 && (has_path || p >= in.size() ||
          std::isspace((unsigned char)in[p]) || in[p] == '.' ||
          in[p] == ',' || in[p] == ';' || in[p] == ')' ||
          in[p] == ':' || in[p] == '!' || in[p] == '?')) {
        size_t tld_start = in.rfind('.', p - 1);
        bool tld_letters = tld_start != std::string::npos &&
                           p - tld_start - 1 >= 2;
        for (size_t k = tld_start + 1; tld_letters && k < p; k++)
          if (!std::isalpha((unsigned char)in[k])) tld_letters = false;
        if (tld_letters && !has_path) {
          std::string tld = Low(in.substr(tld_start + 1,
                                          p - tld_start - 1));
          static const char* kTlds[] = {
              "com", "org", "net", "io", "co", "uk", "us", "de",
              "fr", "jp", "au", "ca", "info", "biz", "me", "tv",
              "xyz", "site", "online", "app", "dev", "ai", "gg",
              "edu", "gov", "mil", "int", "eu", "nz", "za", "in",
              "br", "cn", "ru", "kr", "it", "es", "nl", "se", "no",
              "fi", "dk", "pl", "be", "ch", "at", "ie", "pt", "gr",
              "cz", "hu", "ro", "tr", "il", "ae", "sg", "hk", "tw",
              "mx", "ar", "cl", "pe", "ve", "id", "my", "th", "vn",
              "ph", "pk", "bd", "lk", "ng", "ke", "eg", "ma", "dz"};
          bool known = false;
          for (const char* t : kTlds) if (tld == t) known = true;
          // First label of one letter is an initial, not a site.
          if (in.find('.', i) - i < 2) known = false;
          tld_letters = known;
        }
        if (tld_letters) {
          size_t vend = ValueEnd(in, i);
          while (vend > i && (in[vend - 1] == '.' || in[vend - 1] == '!' ||
                              in[vend - 1] == '?'))
            vend--;
          out += "[address removed]";
          i = vend;
          continue;
        }
      }
    }
    out += in[i++];
  }
  return out;
}

inline std::string RedactEmails(const std::string& in) {
  std::string out;
  size_t i = 0;
  while (i < in.size()) {
    if (in[i] == '@' && !out.empty()) {
      size_t start = out.size();
      while (start > 0) {
        char c = out[start - 1];
        if (std::isalnum((unsigned char)c) || c == '.' || c == '_' ||
            c == '-' || c == '+' || c == '%')
          start--;
        else
          break;
      }
      size_t vend = i + 1;
      while (vend < in.size() &&
             (std::isalnum((unsigned char)in[vend]) || in[vend] == '.' ||
              in[vend] == '-' || in[vend] == '_'))
        vend++;
      std::string domain = in.substr(i + 1, vend - i - 1);
      while (!domain.empty() && domain.back() == '.') {
        domain.pop_back();
        vend--;
      }
      if (start < out.size() && domain.find('.') != std::string::npos &&
          domain.size() >= 4) {
        out.resize(start);
        out += "[email removed]";
        i = vend;
        continue;
      }
    }
    out += in[i++];
  }
  return out;
}

inline std::string ReplaceHomePrefix(const std::string& in,
                                     const std::string& home) {
  if (home.size() < 3) return in;
  std::string out;
  size_t i = 0;
  while (i < in.size()) {
    if (in.compare(i, home.size(), home) == 0) {
      size_t after = i + home.size();
      char next = after < in.size() ? in[after] : '\0';
      if (next == '\0' || next == '/' || next == '\\' ||
          std::isspace((unsigned char)next) || next == '"' ||
          next == '\'' || next == ':' || next == ',' || next == ';' ||
          next == ')' || next == ']') {
        out += "~";
        i = after;
        continue;
      }
    }
    out += in[i++];
  }
  return out;
}

inline std::string RedactHomePaths(const std::string& in,
                                   const std::string& home_dir) {
  std::string s = ReplaceHomePrefix(in, home_dir);
  // The same home written with the other slash direction.
  std::string flipped = home_dir;
  for (auto& c : flipped) {
    if (c == '/') c = '\\';
    else if (c == '\\') c = '/';
  }
  if (flipped != home_dir) s = ReplaceHomePrefix(s, flipped);
  // Generic shapes, in case the exact home was not supplied:
  // /home/<user>, /Users/<user>, \Users\<user>, and /root.
  std::string low = Low(s), out;
  size_t i = 0;
  while (i < s.size()) {
    size_t matched = 0;
    for (const char* pre : {"/home/", "/users/", "\\users\\"}) {
      size_t plen = std::string(pre).size();
      if (!StartsWithAt(low, i, pre)) continue;
      size_t p = i + plen;
      while (p < s.size() && s[p] != '/' && s[p] != '\\' &&
             !std::isspace((unsigned char)s[p]) && s[p] != '"' &&
             s[p] != '\'' && s[p] != ':' && s[p] != ',' && s[p] != ';')
        p++;
      if (p > i + plen) matched = p;
    }
    if (!matched && StartsWithAt(low, i, "/root") &&
        (i + 5 >= s.size() || s[i + 5] == '/' ||
         std::isspace((unsigned char)s[i + 5])))
      matched = i + 5;
    if (matched) {
      out += "~";
      i = matched;
      continue;
    }
    out += s[i++];
  }
  return out;
}

inline std::string RedactIps(const std::string& in) {
  std::string out;
  size_t i = 0;
  while (i < in.size()) {
    // IPv4: four decimal octets, each 0-255, not part of a longer
    // dotted number.
    if (std::isdigit((unsigned char)in[i]) &&
        (i == 0 || (!std::isdigit((unsigned char)in[i - 1]) &&
                    in[i - 1] != '.'))) {
      size_t p = i;
      int parts = 0;
      bool ok = true;
      while (parts < 4) {
        size_t start = p;
        int value = 0;
        while (p < in.size() && std::isdigit((unsigned char)in[p]) &&
               p - start < 3) {
          value = value * 10 + (in[p] - '0');
          p++;
        }
        if (p == start || value > 255 ||
            (p < in.size() && std::isdigit((unsigned char)in[p]))) {
          ok = false;
          break;
        }
        parts++;
        if (parts < 4) {
          if (p >= in.size() || in[p] != '.') { ok = false; break; }
          p++;
        }
      }
      if (ok && parts == 4 &&
          (p >= in.size() || (!std::isdigit((unsigned char)in[p]) &&
                              in[p] != '.'))) {
        out += "[ip removed]";
        i = p;
        continue;
      }
    }
    // IPv6-ish: hex/colon run with "::" or at least four colons.
    // Plain times (12:30:45) have two colons and are kept.
    if (std::isxdigit((unsigned char)in[i]) || in[i] == ':') {
      size_t p = i;
      int colons = 0;
      bool dbl = false, hex = false;
      while (p < in.size() &&
             (std::isxdigit((unsigned char)in[p]) || in[p] == ':')) {
        if (in[p] == ':') {
          colons++;
          if (p + 1 < in.size() && in[p + 1] == ':') dbl = true;
        } else {
          hex = true;
        }
        p++;
      }
      if (hex && (dbl || colons >= 4) && p - i >= 4 &&
          (i == 0 || (in[i - 1] != ':' &&
                      !std::isxdigit((unsigned char)in[i - 1])))) {
        out += "[ip removed]";
        i = p;
        continue;
      }
    }
    out += in[i++];
  }
  return out;
}
}  // namespace report_detail

// Remove addresses (unless opted in), emails, secrets, home paths
// and IP addresses from free text. Safe to run twice.
inline std::string RedactReportText(const std::string& in,
                                    const RedactOptions& opt = {}) {
  std::string s = report_detail::RedactKeyValues(in);
  s = report_detail::RedactKnownTokens(s);
  s = report_detail::RedactUrls(s, opt.keep_urls);
  s = report_detail::RedactEmails(s);
  s = report_detail::RedactHomePaths(s, opt.home_dir);
  s = report_detail::RedactIps(s);
  return s;
}

inline std::string ReplaceAll(std::string s, const std::string& from,
                              const std::string& to) {
  if (from.empty()) return s;
  size_t pos = 0;
  while ((pos = s.find(from, pos)) != std::string::npos) {
    s.replace(pos, from.size(), to);
    pos += to.size();
  }
  return s;
}

// Host only from an address or host: scheme, userinfo, port and
// path are all dropped. "https://user@example.com:8443/x" ->
// "example.com". Returns "" for local file pages.
inline std::string ReportHostOnly(const std::string& url_or_host) {
  std::string s = url_or_host;
  size_t scheme = s.find("://");
  if (scheme != std::string::npos) {
    std::string sch = report_detail::Low(s.substr(0, scheme));
    if (sch == "file" || sch == "about" || sch == "data") return "";
    s = s.substr(scheme + 3);
  }
  size_t at = s.rfind('@');
  size_t slash = s.find('/');
  if (at != std::string::npos &&
      (slash == std::string::npos || at < slash))
    s = s.substr(at + 1);
  size_t end = s.find_first_of("/?#");
  if (end != std::string::npos) s = s.substr(0, end);
  if (!s.empty() && s[0] == '[') {  // [ipv6]:port
    size_t close = s.find(']');
    if (close != std::string::npos) s = s.substr(0, close + 1);
  } else {
    size_t colon = s.find(':');
    if (colon != std::string::npos) s = s.substr(0, colon);
  }
  return report_detail::Low(s);
}

// ---- Error log ring buffer (pure helpers; caller does the I/O) ----

// Keep only the newest lines within both caps. A partial first line
// left by the byte cap is dropped, never shown half-cut.
inline std::string TrimLogTail(const std::string& log, size_t max_bytes,
                               size_t max_lines) {
  std::vector<std::string> lines;
  size_t p = 0;
  while (p < log.size()) {
    size_t nl = log.find('\n', p);
    if (nl == std::string::npos) {
      if (p < log.size()) lines.push_back(log.substr(p));
      break;
    }
    lines.push_back(log.substr(p, nl - p));
    p = nl + 1;
  }
  while (!lines.empty() && lines.back().empty()) lines.pop_back();
  if (lines.size() > max_lines)
    lines.erase(lines.begin(), lines.begin() + (lines.size() - max_lines));
  std::string out;
  for (auto& l : lines) out += l + "\n";
  if (out.size() > max_bytes) {
    out = out.substr(out.size() - max_bytes);
    size_t nl = out.find('\n');
    out = nl == std::string::npos ? std::string() : out.substr(nl + 1);
  }
  return out;
}

// Append one already-redacted line and trim to the byte cap. This
// is the rotation: oldest lines fall off, the file never grows
// past max_bytes (plus at most the newest line).
inline std::string AppendLogLine(const std::string& existing,
                                 const std::string& line,
                                 size_t max_bytes) {
  std::string s = existing;
  if (!s.empty() && s.back() != '\n') s += "\n";
  s += line;
  if (s.empty() || s.back() != '\n') s += "\n";
  return TrimLogTail(s, max_bytes, (size_t)-1);
}

// One log line: timestamp, category and a short code only. Category
// and code are reduced to [a-z0-9_-] so a caller can never smuggle
// an address, host or secret into the log through them.
inline std::string ReportLogLine(const std::string& timestamp,
                                 const std::string& category,
                                 const std::string& code) {
  auto clean = [](const std::string& v, const char* fallback) {
    std::string o;
    for (char c : v) {
      char l = (char)std::tolower((unsigned char)c);
      if (std::isalnum((unsigned char)l) || l == '_' || l == '-')
        o += l;
      else if (!o.empty() && o.back() != '-')
        o += '-';
      if (o.size() >= 48) break;
    }
    while (!o.empty() && o.back() == '-') o.pop_back();
    return o.empty() ? std::string(fallback) : o;
  };
  return timestamp + " " + clean(category, "error") + " " +
         clean(code, "unknown");
}

// ---- Report body ----

// The auto-collected preview the user reviews and may edit before
// anything is sent. Version, OS name and the redacted log tail only.
inline std::string BuildReportAutoDetails(const std::string& version,
                                          const std::string& os,
                                          const std::string& log_tail,
                                          const std::string& home_dir) {
  RedactOptions opt;
  opt.home_dir = home_dir;
  std::string log = RedactReportText(
      TrimLogTail(log_tail, 8192, 40), opt);
  while (!log.empty() && (log.back() == '\n' || log.back() == '\r'))
    log.pop_back();
  log = ReplaceAll(log, "```", "'''");
  std::string out = "MewPaw version: " + version +
                    "\nOperating system: " + os +
                    "\nRecent errors (addresses and secrets removed):\n";
  out += log.empty() ? "(no recent errors recorded)" : log;
  return out;
}

struct ReportInput {
  std::string version;
  std::string os;
  std::string description;    // the user's own words
  std::string auto_details;   // edited preview; built if empty
  std::string log_tail;       // used only when auto_details is empty
  std::string current_site;   // address or host of the active tab
  bool include_site = false;  // opt-in, off by default
  bool full_url = false;      // opt-in: full address, not host only
  bool screenshot = false;    // a PNG was saved for manual attach
  std::string home_dir;
};

// Final report text. Description and auto details are redacted here
// again (addresses always removed from free text; the site line is
// the only place an address can appear, and only when opted in).
inline std::string BuildReportBody(const ReportInput& in) {
  RedactOptions opt;
  opt.home_dir = in.home_dir;
  std::string desc = RedactReportText(in.description, opt);
  // Trim surrounding blank lines from the description.
  size_t b = desc.find_first_not_of(" \t\r\n");
  size_t e = desc.find_last_not_of(" \t\r\n");
  desc = b == std::string::npos ? std::string()
                                : desc.substr(b, e - b + 1);
  std::string auto_details = in.auto_details.empty()
      ? BuildReportAutoDetails(in.version, in.os, in.log_tail,
                               in.home_dir)
      : RedactReportText(in.auto_details, opt);
  std::string out = "## What happened\n\n";
  out += desc.empty() ? "(no description given)" : desc;
  out += "\n\n## Details collected by MewPaw (reviewed by me)\n\n";
  out += ReplaceAll(auto_details, "```", "'''");
  if (in.include_site && !in.current_site.empty()) {
    if (in.full_url) {
      RedactOptions keep;
      keep.keep_urls = true;
      keep.home_dir = in.home_dir;
      std::string site = RedactReportText(in.current_site, keep);
      if (!site.empty()) out += "\n\nSite where it happened: " + site;
    } else {
      std::string host = ReportHostOnly(in.current_site);
      // An IP host is still an IP: never include it.
      if (!host.empty() &&
          RedactReportText(host, opt).find("[ip removed]") ==
              std::string::npos)
        out += "\n\nSite where it happened (host only): " + host;
    }
  }
  if (in.screenshot)
    out += "\n\nScreenshot: I saved a PNG and will attach it to "
           "this report manually.";
  out += "\n\n---\nPrepared in MewPaw's Report problem panel and "
         "reviewed by me before sending. Passwords, history, "
         "bookmarks and vault contents are never included.";
  return out;
}

// Issue title from the first line of the description, redacted and
// capped. Never carries an address or secret into the title.
inline std::string BuildReportTitle(const std::string& description,
                                    const std::string& version,
                                    const std::string& home_dir) {
  RedactOptions opt;
  opt.home_dir = home_dir;
  std::string first = description.substr(0, description.find('\n'));
  first = RedactReportText(first, opt);
  size_t b = first.find_first_not_of(" \t\r");
  size_t e = first.find_last_not_of(" \t\r");
  first = b == std::string::npos ? std::string()
                                 : first.substr(b, e - b + 1);
  if (first.empty()) first = "Problem report";
  if (first.size() > 90) {
    first = first.substr(0, 90);
    while (!first.empty() &&
           ((unsigned char)first.back() & 0xC0) == 0x80)
      first.pop_back();
    if (!first.empty() && (unsigned char)first.back() >= 0xC0)
      first.pop_back();
    first += "...";
  }
  return "[MewPaw " + version + "] " + first;
}

// ---- Prefilled issue-form link ----

inline std::string ReportPercentEncode(const std::string& s) {
  std::string out;
  const char* hex = "0123456789ABCDEF";
  for (unsigned char c : s) {
    if (std::isalnum(c) || c == '-' || c == '_' || c == '.' || c == '~')
      out += (char)c;
    else {
      out += '%';
      out += hex[c >> 4];
      out += hex[c & 15];
    }
  }
  return out;
}

// Prefilled new-issue form for the MewPaw repository. The user
// reviews it there and presses submit themselves; this link alone
// sends nothing. Body is truncated (with a visible note) so the
// whole link stays within max_url_len.
inline std::string BuildIssueUrl(const std::string& title,
                                 const std::string& body,
                                 size_t max_url_len = 7000) {
  const std::string base =
      "https://github.com/ymmiah/MewPaw/issues/new?title=" +
      ReportPercentEncode(title) + "&body=";
  std::string full = base + ReportPercentEncode(body);
  if (full.size() <= max_url_len) return full;
  const std::string note =
      "\n\n[Report shortened to fit this form link. The full text "
      "was copied with Copy report in MewPaw.]";
  // Largest body prefix that still fits with the note attached.
  size_t lo = 0, hi = body.size();
  while (lo < hi) {
    size_t mid = lo + (hi - lo + 1) / 2;
    std::string candidate =
        base + ReportPercentEncode(body.substr(0, mid) + note);
    if (candidate.size() <= max_url_len) lo = mid;
    else hi = mid - 1;
  }
  std::string cut = body.substr(0, lo);
  while (!cut.empty() && ((unsigned char)cut.back() & 0xC0) == 0x80)
    cut.pop_back();
  if (!cut.empty() && (unsigned char)cut.back() >= 0xC0) cut.pop_back();
  return base + ReportPercentEncode(cut + note);
}

}  // namespace mewpaw
