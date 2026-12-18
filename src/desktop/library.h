// MewPaw library: bookmarks, history, omnibox suggestions, session
// restore and local-first sync merge. Original code.
//
// Research comparison (2026-12-18): account/server sync (data leaves
// the machine, hosting cost, breach target - rejected as the default),
// full CRDT library (heavy dependency for record-shaped data -
// rejected), chosen: local-first records with tombstones +
// last-writer-wins merge, end-to-end encrypted blobs, MAP pairing for
// device-to-device. No account, no server required. The vault is
// NEVER in a sync payload (separate encrypted backup only).
#pragma once
#include <algorithm>
#include <cctype>
#include <cstdint>
#include <string>
#include <vector>

namespace mewpaw {

inline std::string LibLow(std::string s) {
  for (auto& c : s) c = (char)std::tolower((unsigned char)c);
  return s;
}
inline std::string LibEsc(const std::string& s) {
  std::string o;
  for (char c : s) {
    if (c == '\\') o += "\\\\";
    else if (c == '\t') o += "\\t";
    else if (c == '\n') o += "\\n";
    else if (c == '\r') o += "\\r";
    else o += c;
  }
  return o;
}
inline std::string LibUnesc(const std::string& s) {
  std::string o;
  for (size_t i = 0; i < s.size(); i++) {
    if (s[i] == '\\' && i + 1 < s.size()) {
      i++;
      o += s[i] == 't' ? '\t' : s[i] == 'n' ? '\n' : s[i] == 'r' ? '\r' : s[i];
    } else o += s[i];
  }
  return o;
}
inline std::vector<std::string> LibSplit(const std::string& line) {
  std::vector<std::string> f; size_t p = 0;
  while (true) {
    size_t t = line.find('\t', p);
    f.push_back(LibUnesc(line.substr(
        p, t == std::string::npos ? std::string::npos : t - p)));
    if (t == std::string::npos) break;
    p = t + 1;
  }
  return f;
}
inline bool LibIsWeb(const std::string& url) {
  return url.rfind("https://", 0) == 0 || url.rfind("http://", 0) == 0;
}
inline std::string LibHost(const std::string& url) {
  size_t p = url.find("://");
  std::string rest = p == std::string::npos ? url : url.substr(p + 3);
  size_t at = rest.rfind('@');
  size_t slash = rest.find('/');
  if (at != std::string::npos &&
      (slash == std::string::npos || at < slash))
    rest = rest.substr(at + 1);
  size_t end = rest.find_first_of("/?#:");
  return LibLow(rest.substr(0, end));
}

struct Bookmark {
  std::string id, url, title, folder = "Bookmarks";
  int64_t created = 0, updated = 0;
  bool deleted = false;  // tombstone: sync must not resurrect it
};
struct HistoryEntry {
  std::string url, title;
  int64_t visited = 0, updated = 0;
  int count = 0;
  bool deleted = false;
};
struct Suggestion {
  std::string url, title, kind;  // bookmark | history
  int score = 0;
};

class Library {
 public:
  std::vector<Bookmark> bookmarks;
  std::vector<HistoryEntry> history;
  std::vector<std::string> session_tabs;  // restorable tab URLs
  int session_active = 0;
  std::string device_id = "this-device";

  // ---- Bookmarks ----
  Bookmark* AddBookmark(const std::string& url, const std::string& title,
                        const std::string& folder, int64_t now) {
    if (!LibIsWeb(url)) return nullptr;
    std::string fold = folder.empty() ? "Bookmarks" : folder;
    for (auto& b : bookmarks)
      if (!b.deleted && b.url == url && b.folder == fold) {
        if (!title.empty()) b.title = title;
        b.updated = now;
        return &b;
      }
    Bookmark b;
    b.id = device_id + "-" + std::to_string(now) + "-" +
           std::to_string(bookmarks.size());
    b.url = url;
    b.title = title.empty() ? LibHost(url) : title;
    b.folder = fold;
    b.created = b.updated = now;
    bookmarks.push_back(b);
    return &bookmarks.back();
  }
  bool RemoveBookmark(const std::string& id, int64_t now) {
    for (auto& b : bookmarks)
      if (b.id == id && !b.deleted) {
        b.deleted = true; b.updated = now; return true;
      }
    return false;
  }
  bool MoveBookmark(const std::string& id, const std::string& folder,
                    int64_t now) {
    for (auto& b : bookmarks)
      if (b.id == id && !b.deleted) {
        b.folder = folder.empty() ? "Bookmarks" : folder;
        b.updated = now; return true;
      }
    return false;
  }
  std::vector<std::string> Folders() const {
    std::vector<std::string> out;
    for (auto& b : bookmarks)
      if (!b.deleted &&
          std::find(out.begin(), out.end(), b.folder) == out.end())
        out.push_back(b.folder);
    std::sort(out.begin(), out.end());
    return out;
  }
  std::vector<const Bookmark*> SearchBookmarks(
      const std::string& query, const std::string& folder = "") const {
    std::string q = LibLow(query);
    std::vector<const Bookmark*> out;
    for (auto& b : bookmarks) {
      if (b.deleted) continue;
      if (!folder.empty() && b.folder != folder) continue;
      if (q.empty() || LibLow(b.title).find(q) != std::string::npos ||
          LibLow(b.url).find(q) != std::string::npos ||
          LibLow(b.folder).find(q) != std::string::npos)
        out.push_back(&b);
    }
    std::sort(out.begin(), out.end(), [](const Bookmark* a,
                                         const Bookmark* b) {
      return a->updated > b->updated;
    });
    return out;
  }
  bool IsBookmarked(const std::string& url) const {
    for (auto& b : bookmarks)
      if (!b.deleted && b.url == url) return true;
    return false;
  }
  // Netscape bookmark HTML (the import/export format every browser
  // understands). Export escapes; import only accepts http/https.
  std::string ExportBookmarksHtml() const {
    auto esc = [](std::string s) {
      std::string o;
      for (char c : s) {
        if (c == '&') o += "&amp;";
        else if (c == '<') o += "&lt;";
        else if (c == '>') o += "&gt;";
        else if (c == '"') o += "&quot;";
        else o += c;
      }
      return o;
    };
    std::string out =
        "<!DOCTYPE NETSCAPE-Bookmark-file-1>\n"
        "<META HTTP-EQUIV=\"Content-Type\" CONTENT=\"text/html; "
        "charset=UTF-8\">\n<TITLE>Bookmarks</TITLE>\n<H1>Bookmarks</H1>\n"
        "<DL><p>\n";
    for (auto& folder : Folders()) {
      out += " <DT><H3>" + esc(folder) + "</H3>\n <DL><p>\n";
      for (auto& b : bookmarks)
        if (!b.deleted && b.folder == folder)
          out += "  <DT><A HREF=\"" + esc(b.url) + "\" ADD_DATE=\"" +
                 std::to_string(b.created) + "\">" + esc(b.title) +
                 "</A>\n";
      out += " </DL><p>\n";
    }
    out += "</DL><p>\n";
    return out;
  }
  int ImportBookmarksHtml(const std::string& html, int64_t now) {
    auto unesc = [](std::string s) {
      auto rep = [&](const std::string& a, const std::string& b) {
        size_t p = 0;
        while ((p = s.find(a, p)) != std::string::npos) {
          s.replace(p, a.size(), b); p += b.size();
        }
      };
      rep("&quot;", "\""); rep("&lt;", "<"); rep("&gt;", ">");
      rep("&#39;", "'"); rep("&amp;", "&");
      return s;
    };
    int added = 0;
    std::string folder = "Imported";
    size_t pos = 0;
    while (pos < html.size()) {
      size_t h3 = html.find("<H3", pos);
      size_t a = html.find("<A ", pos);
      if (a == std::string::npos) break;
      if (h3 != std::string::npos && h3 < a) {
        size_t gt = html.find('>', h3), lt = html.find('<', gt);
        if (gt != std::string::npos && lt != std::string::npos)
          folder = unesc(html.substr(gt + 1, lt - gt - 1));
        pos = lt == std::string::npos ? html.size() : lt;
        continue;
      }
      size_t href = html.find("HREF=\"", a);
      if (href == std::string::npos) break;
      size_t url_start = href + 6;
      size_t url_end = html.find('"', url_start);
      size_t gt = html.find('>', a);
      size_t lt = gt == std::string::npos ? gt : html.find('<', gt);
      if (url_end == std::string::npos || gt == std::string::npos ||
          lt == std::string::npos) break;
      std::string url = unesc(html.substr(url_start, url_end - url_start));
      std::string title = unesc(html.substr(gt + 1, lt - gt - 1));
      size_t before = bookmarks.size();
      if (AddBookmark(url, title, folder, now) &&
          bookmarks.size() > before)
        added++;
      pos = lt;
    }
    return added;
  }

  // ---- History (private/agent tabs must never call this) ----
  void RecordHistory(const std::string& url, const std::string& title,
                     int64_t now, bool is_private) {
    if (is_private || !LibIsWeb(url)) return;  // never recorded
    for (auto& h : history)
      if (h.url == url) {
        h.deleted = false;
        h.visited = h.updated = now;
        h.count++;
        if (!title.empty()) h.title = title;
        return;
      }
    HistoryEntry h;
    h.url = url; h.title = title.empty() ? LibHost(url) : title;
    h.visited = h.updated = now; h.count = 1;
    history.push_back(h);
    if (history.size() > 5000) {  // bounded, oldest tombstone-free drop
      std::sort(history.begin(), history.end(),
                [](const HistoryEntry& a, const HistoryEntry& b) {
                  return a.visited > b.visited;
                });
      history.resize(5000);
    }
  }
  std::vector<const HistoryEntry*> SearchHistory(
      const std::string& query) const {
    std::string q = LibLow(query);
    std::vector<const HistoryEntry*> out;
    for (auto& h : history) {
      if (h.deleted) continue;
      if (q.empty() || LibLow(h.title).find(q) != std::string::npos ||
          LibLow(h.url).find(q) != std::string::npos)
        out.push_back(&h);
    }
    std::sort(out.begin(), out.end(),
              [](const HistoryEntry* a, const HistoryEntry* b) {
                return a->visited > b->visited;
              });
    return out;
  }
  // Clear history newer than `since` (0 = everything). Tombstones so
  // a sync peer cannot resurrect cleared entries.
  int ClearHistory(int64_t since, int64_t now) {
    int n = 0;
    for (auto& h : history)
      if (!h.deleted && h.visited >= since) {
        h.deleted = true; h.updated = now; n++;
      }
    return n;
  }

  // Shred one site: tombstone its history (host + subdomains) so a
  // sync peer cannot resurrect it. Other sites untouched.
  int ClearHistoryForHost(const std::string& site, int64_t now) {
    std::string s = LibLow(site);
    int n = 0;
    for (auto& h : history) {
      if (h.deleted) continue;
      std::string host = LibHost(h.url);
      if (host == s ||
          (host.size() > s.size() &&
           host.compare(host.size() - s.size(), s.size(), s) == 0 &&
           host[host.size() - s.size() - 1] == '.')) {
        h.deleted = true; h.updated = now; n++;
      }
    }
    return n;
  }

  // ---- Omnibox suggestions: bookmarks first, then history ----
  std::vector<Suggestion> Suggest(const std::string& query,
                                  size_t limit = 8) const {
    std::string q = LibLow(query);
    std::vector<Suggestion> out;
    if (q.empty()) return out;
    auto score = [&](const std::string& title, const std::string& url,
                     int base) {
      std::string t = LibLow(title), u = LibLow(url), host = LibHost(url);
      int s = base;
      if (host.rfind(q, 0) == 0) s += 50;
      else if (host.find(q) != std::string::npos) s += 30;
      if (t.rfind(q, 0) == 0) s += 25;
      else if (t.find(q) != std::string::npos) s += 15;
      if (u.find(q) != std::string::npos) s += 5;
      return s;
    };
    for (auto& b : bookmarks)
      if (!b.deleted) {
        int s = score(b.title, b.url, 100);
        if (s > 100) out.push_back({b.url, b.title, "bookmark", s});
      }
    for (auto& h : history)
      if (!h.deleted) {
        int s = score(h.title, h.url, 0) + std::min(h.count, 20);
        if (s > 20) out.push_back({h.url, h.title, "history", s});
      }
    std::sort(out.begin(), out.end(),
              [](const Suggestion& a, const Suggestion& b) {
                return a.score > b.score;
              });
    // Dedupe by URL, keep the best.
    std::vector<Suggestion> dedup;
    for (auto& s : out) {
      bool seen = false;
      for (auto& d : dedup) if (d.url == s.url) seen = true;
      if (!seen) dedup.push_back(s);
      if (dedup.size() >= limit) break;
    }
    return dedup;
  }

  // ---- Session restore (private/agent tabs excluded by caller) ----
  void SaveSession(const std::vector<std::string>& urls, int active) {
    session_tabs.clear();
    for (auto& u : urls)
      if (LibIsWeb(u)) session_tabs.push_back(u);
    session_active = session_tabs.empty()
        ? 0
        : std::max(0, std::min(active, (int)session_tabs.size() - 1));
  }

  // ---- Serialise / merge (sync payload; vault never included) ----
  std::string Serialize() const {
    std::string out = "MEWPAW-LIBRARY-1\n";
    for (auto& b : bookmarks)
      out += "B\t" + LibEsc(b.id) + "\t" + LibEsc(b.url) + "\t" +
             LibEsc(b.title) + "\t" + LibEsc(b.folder) + "\t" +
             std::to_string(b.created) + "\t" +
             std::to_string(b.updated) + "\t" + (b.deleted ? "1" : "0") +
             "\n";
    for (auto& h : history)
      out += "H\t" + LibEsc(h.url) + "\t" + LibEsc(h.title) + "\t" +
             std::to_string(h.visited) + "\t" +
             std::to_string(h.updated) + "\t" + std::to_string(h.count) +
             "\t" + (h.deleted ? "1" : "0") + "\n";
    for (size_t i = 0; i < session_tabs.size(); i++)
      out += "T\t" + std::to_string(i) + "\t" + LibEsc(session_tabs[i]) +
             "\n";
    out += "A\t" + std::to_string(session_active) + "\n";
    return out;
  }
  bool Parse(const std::string& text) {
    if (text.rfind("MEWPAW-LIBRARY-1\n", 0) != 0) return false;
    bookmarks.clear(); history.clear(); session_tabs.clear();
    size_t pos = 17;
    while (pos < text.size()) {
      size_t nl = text.find('\n', pos);
      std::string line = text.substr(
          pos, nl == std::string::npos ? std::string::npos : nl - pos);
      pos = nl == std::string::npos ? text.size() : nl + 1;
      if (line.empty()) continue;
      auto f = LibSplit(line);
      if (f[0] == "B" && f.size() >= 8 && LibIsWeb(f[2])) {
        Bookmark b; b.id = f[1]; b.url = f[2]; b.title = f[3];
        b.folder = f[4]; b.created = atoll(f[5].c_str());
        b.updated = atoll(f[6].c_str()); b.deleted = f[7] == "1";
        bookmarks.push_back(b);
      } else if (f[0] == "H" && f.size() >= 7 && LibIsWeb(f[1])) {
        HistoryEntry h; h.url = f[1]; h.title = f[2];
        h.visited = atoll(f[3].c_str()); h.updated = atoll(f[4].c_str());
        h.count = atoi(f[5].c_str()); h.deleted = f[6] == "1";
        history.push_back(h);
      } else if (f[0] == "T" && f.size() >= 3 && LibIsWeb(f[2])) {
        session_tabs.push_back(f[2]);
      } else if (f[0] == "A" && f.size() >= 2) {
        session_active = atoi(f[1].c_str());
      }
    }
    return true;
  }
  // Conflict merge: union by id/url, last writer wins, tombstones
  // win ties. Returns number of records changed locally.
  int MergeFrom(const Library& other) {
    int changed = 0;
    for (auto& ob : other.bookmarks) {
      Bookmark* mine = nullptr;
      for (auto& b : bookmarks) if (b.id == ob.id) mine = &b;
      if (!mine) { bookmarks.push_back(ob); changed++; }
      else if (ob.updated > mine->updated ||
               (ob.updated == mine->updated && ob.deleted &&
                !mine->deleted)) {
        *mine = ob; changed++;
      }
    }
    for (auto& oh : other.history) {
      HistoryEntry* mine = nullptr;
      for (auto& h : history) if (h.url == oh.url) mine = &h;
      if (!mine) { history.push_back(oh); changed++; }
      else if (oh.updated > mine->updated ||
               (oh.updated == mine->updated && oh.deleted &&
                !mine->deleted)) {
        int count = std::max(mine->count, oh.count);
        *mine = oh; mine->count = count; changed++;
      }
    }
    return changed;
  }
};

}  // namespace mewpaw
