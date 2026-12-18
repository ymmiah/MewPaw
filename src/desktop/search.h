// Private search picker (desktop). Header-only, pure and testable.
//
// Research comparison (2026-12-18): a single hard-coded engine
// (rejected: one company sees every query and the user cannot trade
// result quality against index independence), an own web index
// (rejected for now: crawling/indexing the web is a hosting-scale
// problem, not a browser feature), chosen: a picker of independent
// engines with honest labels - who sees the query, whose index
// answers, GET vs POST - plus an on-device "My web" search over
// bookmarks/history that sends nothing anywhere. Suggestions are
// OFF by default because they send what you type as you type, and
// private tabs never fetch them even when enabled. POST is used
// where the engine offers it so the query stays out of the address
// bar, history URL and referrer; the GET form is kept as a labelled
// fallback only.
#pragma once
#include <cctype>
#include <string>
#include <vector>

namespace mewpaw {

struct SearchEngine {
  std::string id, name;
  std::string url_template;   // %s = encoded query (GET); POST target
  std::string method;         // GET | POST
  std::string post_field;     // form field for POST (e.g. "q")
  std::string suggest_url;    // %s template, empty = none offered
  std::string index_source;   // own | syndicated | proxied | local...
  std::string who_sees;       // plain-language who receives the query
  std::string notes;
  std::string fallback_url;   // labelled GET fallback for POST engines
};

inline const std::vector<SearchEngine>& SearchEngines() {
  static const std::vector<SearchEngine> kEngines = {
      {"duckduckgo", "DuckDuckGo", "https://html.duckduckgo.com/html/",
       "POST", "q", "https://duckduckgo.com/ac/?q=%s&type=list",
       "mostly syndicated (labelled)",
       "DuckDuckGo sees your query and IP address; results are mostly "
       "syndicated from other indexes, so those providers can also "
       "see the query through DuckDuckGo.",
       "POST keeps the query out of the address bar and history URL.",
       "https://duckduckgo.com/?q=%s"},
      {"mojeek", "Mojeek", "https://www.mojeek.com/search?q=%s", "GET",
       "", "", "own index",
       "Mojeek sees your query and IP address. Its index is its own, "
       "so no upstream search provider receives the query.",
       "Independent crawler and index; smaller than the big indexes.",
       ""},
      {"brave", "Brave Search", "https://search.brave.com/search?q=%s",
       "GET", "", "", "own index",
       "Brave sees your query and IP address. Its index is its own, "
       "so no upstream search provider receives the query.",
       "Independent index; some results may be blended from other "
       "sources by Brave.",
       ""},
      {"startpage", "Startpage",
       "https://www.startpage.com/sp/search?query=%s", "GET", "", "",
       "proxied major index (labelled)",
       "Startpage sees your query and IP address and proxies it to a "
       "major search index, which receives the query without your IP "
       "address attached by Startpage.",
       "Major-index results with a proxy in between; the upstream "
       "provider still sees the query text.",
       ""},
      {"qwant", "Qwant", "https://www.qwant.com/?q=%s", "GET", "", "",
       "own + syndicated",
       "Qwant sees your query and IP address; part of its results "
       "come from syndicated indexes, whose providers can also see "
       "the query through Qwant.",
       "European engine mixing its own index with syndicated results.",
       ""},
      {"ecosia", "Ecosia", "https://www.ecosia.org/search?q=%s", "GET",
       "", "", "syndicated + ads",
       "Ecosia sees your query and IP address; results and ads are "
       "syndicated from major providers, which can also see the "
       "query through Ecosia.",
       "Ad-funded; profits are stated to fund tree planting.",
       ""},
      {"marginalia", "Marginalia",
       "https://search.marginalia.nu/search?query=%s", "GET", "", "",
       "own small index",
       "Marginalia sees your query and IP address. Its index is its "
       "own, so no upstream search provider receives the query.",
       "Small independent index favouring non-commercial sites; "
       "coverage is much narrower.",
       ""},
      {"myweb", "My web (this device)", "", "GET", "", "",
       "on-device only",
       "Nobody. The query never leaves this device; only your own "
       "bookmarks and history are searched.",
       "No network request is made. Results are pages you already "
       "saved or visited.",
       ""},
      {"custom", "Custom engine", "", "GET", "", "", "your choice",
       "Whoever runs the address you entered sees your query and IP "
       "address.",
       "Your own https template with %s where the query goes.",
       ""},
  };
  return kEngines;
}

inline const SearchEngine* FindSearchEngine(const std::string& id) {
  for (auto& e : SearchEngines())
    if (e.id == id) return &e;
  return nullptr;
}

// ---- encoding helpers ----
inline std::string SearchTrim(const std::string& s) {
  size_t a = 0, b = s.size();
  while (a < b && std::isspace((unsigned char)s[a])) a++;
  while (b > a && std::isspace((unsigned char)s[b - 1])) b--;
  return s.substr(a, b - a);
}
inline std::string SearchLow(std::string s) {
  for (auto& c : s) c = (char)std::tolower((unsigned char)c);
  return s;
}
// Percent-encode for a URL template slot (space -> %20).
inline std::string SearchEncode(const std::string& s) {
  static const char* hex = "0123456789ABCDEF";
  std::string o;
  for (unsigned char c : s) {
    if (std::isalnum(c) || c == '-' || c == '_' || c == '.' || c == '~')
      o += (char)c;
    else {
      o += '%'; o += hex[c >> 4]; o += hex[c & 15];
    }
  }
  return o;
}
// application/x-www-form-urlencoded body value (space -> +).
inline std::string SearchFormEncode(const std::string& s) {
  static const char* hex = "0123456789ABCDEF";
  std::string o;
  for (unsigned char c : s) {
    if (std::isalnum(c) || c == '-' || c == '_' || c == '.' || c == '~')
      o += (char)c;
    else if (c == ' ')
      o += '+';
    else {
      o += '%'; o += hex[c >> 4]; o += hex[c & 15];
    }
  }
  return o;
}
inline std::string FillTemplate(const std::string& tmpl,
                                const std::string& query) {
  std::string out, enc = SearchEncode(query);
  for (size_t i = 0; i < tmpl.size(); i++) {
    if (tmpl[i] == '%' && i + 1 < tmpl.size() && tmpl[i + 1] == 's') {
      out += enc; i++;
    } else out += tmpl[i];
  }
  return out;
}

// ---- custom engine validation ----
// https only, except http on localhost / loopback (a self-hosted
// engine on your own machine). Must contain %s, no credentials in
// the address, no spaces or control characters.
inline bool ValidateCustomTemplate(const std::string& tmpl,
                                   std::string* why = nullptr) {
  auto fail = [&](const char* m) { if (why) *why = m; return false; };
  std::string t = SearchTrim(tmpl);
  if (t.empty() || t.size() > 2048)
    return fail("Custom address is empty or too long.");
  for (unsigned char c : t)
    if (c <= 0x20 || c == 0x7f)
      return fail("Custom address must not contain spaces.");
  if (t.find("%s") == std::string::npos)
    return fail("Custom address must contain %s where the query goes.");
  bool https = t.rfind("https://", 0) == 0;
  bool http = t.rfind("http://", 0) == 0;
  if (!https && !http)
    return fail("Custom address must start with https:// "
                "(http:// only for localhost).");
  std::string rest = t.substr(https ? 8 : 7);
  std::string host = rest.substr(0, rest.find_first_of("/?#:"));
  if (!rest.empty() && rest[0] == '[') {
    size_t close = rest.find(']');
    host = close == std::string::npos ? rest : rest.substr(0, close + 1);
  }
  if (host.empty()) return fail("Custom address has no host.");
  if (rest.find('@') != std::string::npos &&
      rest.find('@') < rest.find_first_of("/?#"))
    return fail("Custom address must not contain a username/password.");
  std::string h = SearchLow(host);
  bool local = h == "localhost" || h == "127.0.0.1" || h == "[::1]" ||
               (h.size() > 6 && h.compare(h.size() - 6, 6, ".local") == 0);
  if (http && !local)
    return fail("http:// custom engines are only allowed on "
                "localhost; use https:// otherwise.");
  if (!local && h.find('.') == std::string::npos)
    return fail("Custom host must be a full domain name.");
  for (unsigned char c : h)
    if (!(std::isalnum(c) || c == '.' || c == '-' || c == '[' ||
          c == ']' || c == ':'))
      return fail("Custom host contains invalid characters.");
  if (why) *why = "";
  return true;
}
inline std::string SanitiseSearchField(std::string s, size_t cap = 2048) {
  for (auto& c : s)
    if (c == '\n' || c == '\r' || c == '\t') c = ' ';
  s = SearchTrim(s);
  if (s.size() > cap) s = s.substr(0, cap);
  return s;
}

// ---- settings ----
struct SearchSettings {
  std::string engine = "duckduckgo";        // normal tabs
  std::string private_engine = "mojeek";    // private tabs (separate)
  bool suggestions = false;   // OFF: sends what you type, opt-in only
  bool myweb_first = true;    // bookmarks/history above web search
  std::string custom_name;
  std::string custom_template;

  std::string EngineFor(bool is_private) const {
    return is_private ? private_engine : engine;
  }
  std::string Serialise() const {
    return "search_engine=" + SanitiseSearchField(engine, 64) +
           "\nsearch_private_engine=" +
           SanitiseSearchField(private_engine, 64) +
           "\nsearch_suggestions=" + (suggestions ? "1" : "0") +
           "\nsearch_myweb_first=" + (myweb_first ? "1" : "0") +
           "\nsearch_custom_name=" + SanitiseSearchField(custom_name, 64) +
           "\nsearch_custom_template=" +
           SanitiseSearchField(custom_template) + "\n";
  }
  // One settings line; returns true if it was a search_* key.
  bool ParseLine(const std::string& line) {
    auto val = [&](const char* key) -> const char* {
      size_t n = std::string(key).size();
      return line.rfind(key, 0) == 0 ? line.c_str() + n : nullptr;
    };
    if (const char* v = val("search_engine=")) {
      if (FindSearchEngine(v)) engine = v;
      return true;
    }
    if (const char* v = val("search_private_engine=")) {
      if (FindSearchEngine(v)) private_engine = v;
      return true;
    }
    if (const char* v = val("search_suggestions=")) {
      suggestions = std::string(v) == "1";
      return true;
    }
    if (const char* v = val("search_myweb_first=")) {
      myweb_first = std::string(v) != "0";
      return true;
    }
    if (const char* v = val("search_custom_name=")) {
      custom_name = SanitiseSearchField(v, 64);
      return true;
    }
    if (const char* v = val("search_custom_template=")) {
      custom_template = SanitiseSearchField(v);
      return true;
    }
    return false;
  }
  void Parse(const std::string& text) {
    size_t p = 0;
    while (p <= text.size()) {
      size_t nl = text.find('\n', p);
      std::string line = text.substr(
          p, nl == std::string::npos ? std::string::npos : nl - p);
      if (!line.empty() && line.back() == '\r') line.pop_back();
      ParseLine(line);
      if (nl == std::string::npos) break;
      p = nl + 1;
    }
  }
  // Resolved engine definition (custom filled in from settings).
  SearchEngine Resolve(const std::string& id) const {
    const SearchEngine* e = FindSearchEngine(id);
    SearchEngine out = e ? *e : *FindSearchEngine("duckduckgo");
    if (out.id == "custom") {
      if (!custom_name.empty()) out.name = custom_name;
      out.url_template = custom_template;
    }
    return out;
  }
};

// ---- bangs ----
// Privacy bangs switch engine for one search; site bangs search one
// site. No bang routes to a tracking-heavy default engine.
struct Bang {
  bool found = false;
  std::string engine_id;    // for engine bangs
  std::string site_name;    // for site bangs
  std::string site_template;
  std::string query;        // remainder after the bang
};
inline Bang ParseBang(const std::string& input) {
  Bang b;
  std::string t = SearchTrim(input);
  if (t.size() < 2 || t[0] != '!') return b;
  size_t sp = t.find_first_of(" \t");
  std::string word = SearchLow(t.substr(1, sp == std::string::npos
                                               ? std::string::npos
                                               : sp - 1));
  std::string rest = sp == std::string::npos
                         ? "" : SearchTrim(t.substr(sp + 1));
  if (rest.empty()) return b;  // a lone bang is just a query
  struct E { const char* bang; const char* id; };
  static const E kEngineBangs[] = {
      {"ddg", "duckduckgo"}, {"duckduckgo", "duckduckgo"},
      {"mojeek", "mojeek"},  {"brave", "brave"},
      {"sp", "startpage"},   {"startpage", "startpage"},
      {"qwant", "qwant"},    {"ecosia", "ecosia"},
      {"marg", "marginalia"}, {"marginalia", "marginalia"},
      {"my", "myweb"},       {"myweb", "myweb"},
      {"custom", "custom"},
  };
  for (auto& e : kEngineBangs)
    if (word == e.bang) {
      b.found = true; b.engine_id = e.id; b.query = rest; return b;
    }
  if (word == "w" || word == "wiki" || word == "wikipedia") {
    b.found = true; b.site_name = "Wikipedia";
    b.site_template = "https://en.wikipedia.org/w/index.php?search=%s";
    b.query = rest; return b;
  }
  if (word == "gh" || word == "github") {
    b.found = true; b.site_name = "GitHub";
    b.site_template = "https://github.com/search?q=%s";
    b.query = rest; return b;
  }
  return b;  // unknown bang: whole input stays the query
}

// ---- address-bar classification ----
enum class InputKind { Empty, Navigate, Search };
struct ClassifiedInput {
  InputKind kind = InputKind::Empty;
  std::string url;         // Navigate: final URL
  std::string query;       // Search: query text (bang stripped)
  std::string engine_id;   // Search: bang override, else empty
  std::string site_name, site_template;  // Search: site bang
};
inline bool IsIpv4(const std::string& h) {
  int parts = 0; size_t p = 0;
  while (p <= h.size()) {
    size_t dot = h.find('.', p);
    std::string part = h.substr(p, dot == std::string::npos
                                       ? std::string::npos : dot - p);
    if (part.empty() || part.size() > 3) return false;
    int v = 0;
    for (char c : part) {
      if (!std::isdigit((unsigned char)c)) return false;
      v = v * 10 + (c - '0');
    }
    if (v > 255) return false;
    parts++;
    if (dot == std::string::npos) break;
    p = dot + 1;
  }
  return parts == 4;
}
inline bool IsPrivateIpv4(const std::string& h) {
  return h.rfind("127.", 0) == 0 || h.rfind("10.", 0) == 0 ||
         h.rfind("192.168.", 0) == 0 || h.rfind("172.16.", 0) == 0 ||
         h.rfind("172.17.", 0) == 0 || h.rfind("172.18.", 0) == 0 ||
         h.rfind("172.19.", 0) == 0 || h.rfind("172.2", 0) == 0 ||
         h.rfind("172.30.", 0) == 0 || h.rfind("172.31.", 0) == 0 ||
         h.rfind("169.254.", 0) == 0;
}
inline bool LooksLikeHost(const std::string& host, bool* local) {
  std::string h = SearchLow(host);
  *local = false;
  if (h == "localhost" ||
      (h.size() > 6 && h.compare(h.size() - 6, 6, ".local") == 0)) {
    *local = true; return true;
  }
  if (h.size() > 2 && h.front() == '[' && h.back() == ']') {
    // Bracketed IPv6 literal: hex digits, colons and dots only.
    for (size_t i = 1; i + 1 < h.size(); i++) {
      char c = h[i];
      if (!(std::isxdigit((unsigned char)c) || c == ':' || c == '.'))
        return false;
    }
    *local = h == "[::1]" || h.rfind("[fe80:", 0) == 0 ||
             h.rfind("[fc", 0) == 0 || h.rfind("[fd", 0) == 0;
    return h.find(':') != std::string::npos;
  }
  if (IsIpv4(h)) { *local = IsPrivateIpv4(h); return true; }
  if (h.find('.') == std::string::npos) return false;
  size_t p = 0; std::string last;
  while (p <= h.size()) {
    size_t dot = h.find('.', p);
    std::string label = h.substr(p, dot == std::string::npos
                                        ? std::string::npos : dot - p);
    if (label.empty() || label.size() > 63 || label.front() == '-' ||
        label.back() == '-')
      return false;
    for (unsigned char c : label)
      if (!(std::isalnum(c) || c == '-' || c >= 0x80)) return false;
    last = label;
    if (dot == std::string::npos) break;
    p = dot + 1;
  }
  // Final label: at least two letters (or an IDN/punycode label).
  if (last.size() < 2) return false;
  for (unsigned char c : last)
    if (!(std::isalpha(c) || c >= 0x80 ||
          (last.rfind("xn--", 0) == 0 &&
           (std::isalnum(c) || c == '-'))))
      return false;
  return true;
}
inline ClassifiedInput ClassifyInput(const std::string& raw) {
  ClassifiedInput out;
  std::string t = SearchTrim(raw);
  if (t.empty()) return out;
  Bang bang = ParseBang(t);
  if (bang.found) {
    out.kind = InputKind::Search;
    out.query = bang.query;
    out.engine_id = bang.engine_id;
    out.site_name = bang.site_name;
    out.site_template = bang.site_template;
    return out;
  }
  std::string low = SearchLow(t);
  // Dangerous schemes typed in the address bar never execute or open
  // local files: they are searched as plain text. (Internal demo /
  // start pages load file:// directly, never through here.)
  static const char* kDangerous[] = {"javascript:", "data:",
                                     "vbscript:", "file:", "blob:",
                                     "about:config", "chrome:",
                                     "view-source:"};
  for (auto* d : kDangerous)
    if (low.rfind(d, 0) == 0) {
      out.kind = InputKind::Search; out.query = t; return out;
    }
  if (low == "about:blank") {
    out.kind = InputKind::Navigate; out.url = "about:blank"; return out;
  }
  if ((low.rfind("https://", 0) == 0 || low.rfind("http://", 0) == 0) &&
      t.find_first_of(" \t\r\n") == std::string::npos) {
    // Scheme preserved; a host must follow it.
    std::string rest = t.substr(t.find("://") + 3);
    std::string host = rest.substr(0, rest.find_first_of("/?#"));
    size_t at = host.rfind('@');
    if (at != std::string::npos) host = host.substr(at + 1);
    size_t colon = host.rfind(':');
    if (colon != std::string::npos && host.back() != ']')
      host = host.substr(0, colon);
    bool local = false;
    if (!host.empty() &&
        (LooksLikeHost(host, &local) || SearchLow(host) == "localhost" ||
         host.find('.') != std::string::npos)) {
      out.kind = InputKind::Navigate; out.url = t; return out;
    }
    out.kind = InputKind::Search; out.query = t; return out;
  }
  if (t.find("://") != std::string::npos) {
    out.kind = InputKind::Search; out.query = t; return out;
  }
  bool has_space = t.find_first_of(" \t\r\n") != std::string::npos;
  if (!has_space) {
    std::string hostport = t.substr(0, t.find_first_of("/?#"));
    if (hostport.find('@') == std::string::npos) {
      std::string host = hostport;
      size_t colon = hostport.rfind(':');
      bool port_ok = true;
      if (colon != std::string::npos && hostport.back() != ']') {
        std::string port = hostport.substr(colon + 1);
        host = hostport.substr(0, colon);
        if (port.empty() || port.size() > 5) port_ok = false;
        for (char c : port)
          if (!std::isdigit((unsigned char)c)) port_ok = false;
      }
      bool local = false;
      if (port_ok && LooksLikeHost(host, &local)) {
        out.kind = InputKind::Navigate;
        out.url = std::string(local ? "http://" : "https://") + t;
        return out;
      }
    }
  }
  out.kind = InputKind::Search;
  out.query = t;
  return out;
}

// ---- building a search request ----
struct SearchRequest {
  bool is_local = false;      // My web: no network at all
  std::string engine_id, engine_name;
  std::string method = "GET"; // GET | POST
  std::string url;            // GET: full URL; POST: target
  std::string body;           // POST form body
  std::string content_type;   // POST only
  std::string referrer_policy = "no-referrer";
  std::string who_sees;
  std::string fallback_url;   // labelled GET fallback (POST engines)
  std::string warning;        // e.g. invalid custom -> fell back
};
inline SearchRequest BuildSearchRequest(const SearchSettings& settings,
                                        const ClassifiedInput& in,
                                        bool is_private) {
  SearchRequest r;
  if (!in.site_template.empty()) {
    r.engine_id = "site";
    r.engine_name = in.site_name;
    r.url = FillTemplate(in.site_template, in.query);
    r.who_sees = in.site_name +
                 " sees your query and IP address (site search).";
    return r;
  }
  std::string id = in.engine_id.empty() ? settings.EngineFor(is_private)
                                        : in.engine_id;
  SearchEngine e = settings.Resolve(id);
  if (e.id == "custom" &&
      !ValidateCustomTemplate(e.url_template, &r.warning)) {
    r.warning = "Custom search engine is not usable (" + r.warning +
                ") DuckDuckGo was used instead. Fix it in "
                "Settings > Search.";
    e = settings.Resolve("duckduckgo");
  }
  r.engine_id = e.id;
  r.engine_name = e.name;
  r.who_sees = e.who_sees;
  if (e.id == "myweb") {
    r.is_local = true;
    return r;
  }
  r.method = e.method;
  if (e.method == "POST") {
    r.url = e.url_template;
    r.body = e.post_field + "=" + SearchFormEncode(in.query);
    r.content_type = "application/x-www-form-urlencoded";
    if (!e.fallback_url.empty())
      r.fallback_url = FillTemplate(e.fallback_url, in.query);
  } else {
    r.url = FillTemplate(e.url_template, in.query);
  }
  return r;
}
// Plain URL for callers that can only load a URL (agent navigate,
// downloads): search inputs become the default engine's GET form,
// never a placeholder. The address bar uses BuildSearchRequest so
// POST engines really POST.
inline std::string SearchUrlForInput(const std::string& raw) {
  ClassifiedInput in = ClassifyInput(raw);
  if (in.kind == InputKind::Empty) return "about:blank";
  if (in.kind == InputKind::Navigate) return in.url;
  SearchSettings defaults;
  SearchRequest r = BuildSearchRequest(defaults, in, false);
  if (r.is_local) return "about:blank";
  return r.method == "POST" && !r.fallback_url.empty() ? r.fallback_url
                                                       : r.url;
}

// ---- suggestions (opt-in, never in private tabs) ----
inline bool ShouldFetchSuggestions(const SearchSettings& settings,
                                   const ClassifiedInput& in,
                                   bool is_private) {
  if (is_private) return false;             // hard rule, no override
  if (!settings.suggestions) return false;  // opt-in only
  if (in.kind != InputKind::Search || in.query.empty()) return false;
  if (!in.site_template.empty()) return false;
  std::string id = in.engine_id.empty() ? settings.engine : in.engine_id;
  SearchEngine e = settings.Resolve(id);
  return !e.suggest_url.empty();
}
inline std::string SuggestUrlFor(const SearchSettings& settings,
                                 const ClassifiedInput& in) {
  std::string id = in.engine_id.empty() ? settings.engine : in.engine_id;
  SearchEngine e = settings.Resolve(id);
  return e.suggest_url.empty() ? "" : FillTemplate(e.suggest_url, in.query);
}
// Parse suggestion JSON: ["query", ["one", "two"]] (type=list) or
// [{"phrase":"one"}, ...]. Anything else yields no suggestions.
inline std::vector<std::string> ParseSuggestions(const std::string& json,
                                                 size_t limit = 6) {
  std::vector<std::string> out;
  auto read_string = [&](size_t& i) -> std::string {
    std::string s;
    if (i >= json.size() || json[i] != '"') return s;
    i++;
    while (i < json.size() && json[i] != '"') {
      if (json[i] == '\\' && i + 1 < json.size()) {
        char e = json[++i];
        if (e == 'n') s += '\n';
        else if (e == 't') s += '\t';
        else if (e == 'r') s += '\r';
        else if (e == 'u' && i + 4 < json.size()) {
          unsigned cp = 0;
          for (int k = 1; k <= 4; k++) {
            char h = json[i + k];
            cp <<= 4;
            cp += std::isdigit((unsigned char)h) ? h - '0'
                  : (h >= 'a' && h <= 'f') ? h - 'a' + 10
                  : (h >= 'A' && h <= 'F') ? h - 'A' + 10 : 0;
          }
          i += 4;
          if (cp < 0x80) s += (char)cp;
          else if (cp < 0x800) {
            s += (char)(0xC0 | (cp >> 6));
            s += (char)(0x80 | (cp & 0x3F));
          } else {
            s += (char)(0xE0 | (cp >> 12));
            s += (char)(0x80 | ((cp >> 6) & 0x3F));
            s += (char)(0x80 | (cp & 0x3F));
          }
        } else s += e;
        i++;
      } else s += json[i++];
    }
    if (i < json.size()) i++;  // closing quote
    return s;
  };
  // Object form: collect every "phrase" value.
  if (json.find("\"phrase\"") != std::string::npos) {
    size_t i = 0;
    while (out.size() < limit &&
           (i = json.find("\"phrase\"", i)) != std::string::npos) {
      i += 8;
      while (i < json.size() && json[i] != '"') i++;
      std::string s = read_string(i);
      if (!s.empty()) out.push_back(s);
    }
    return out;
  }
  // List form: second element is the array of suggestions.
  size_t i = json.find('[');
  if (i == std::string::npos) return out;
  i = json.find('[', i + 1);
  if (i == std::string::npos) return out;
  i++;
  while (i < json.size() && out.size() < limit) {
    while (i < json.size() &&
           (std::isspace((unsigned char)json[i]) || json[i] == ','))
      i++;
    if (i >= json.size() || json[i] == ']') break;
    if (json[i] != '"') break;
    std::string s = read_string(i);
    if (!s.empty()) out.push_back(s);
  }
  return out;
}

}  // namespace mewpaw
