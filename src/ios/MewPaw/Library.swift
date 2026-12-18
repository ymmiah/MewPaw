import Foundation

/// Bookmarks, history and session in the exact desktop library format.
/// Pure Foundation so unit tests need no WebKit.
///
/// Format: `MEWPAW-LIBRARY-1` then tab-separated escaped lines
/// (\\ \t \n \r):
///   B id url title folder created updated deleted(0/1)
///   H url title visited updated count deleted
///   T index url        A active
/// Timestamps are epoch seconds.
struct Bookmark: Identifiable, Equatable, Sendable {
    var id: String
    var url: String
    var title: String
    var folder: String
    var created: Int64
    var updated: Int64
    var deleted: Bool
}

struct HistoryEntry: Identifiable, Equatable, Sendable {
    var id: String { url }
    var url: String
    var title: String
    var visited: Int64
    var updated: Int64
    var count: Int
    var deleted: Bool
}

struct Library: Equatable, Sendable {
    var bookmarks: [Bookmark] = []
    var history: [HistoryEntry] = []
    var tabs: [String] = []
    var activeTab: Int = 0

    static func now() -> Int64 { Int64(Date().timeIntervalSince1970) }

    // MARK: - Serialise / parse (desktop format, exact)

    static func escape(_ s: String) -> String {
        var out = ""
        for ch in s {
            switch ch {
            case "\\": out += "\\\\"
            case "\t": out += "\\t"
            case "\n": out += "\\n"
            case "\r": out += "\\r"
            default: out.append(ch)
            }
        }
        return out
    }

    static func unescape(_ s: String) -> String {
        var out = ""
        var iterator = s.makeIterator()
        while let ch = iterator.next() {
            if ch == "\\", let next = iterator.next() {
                switch next {
                case "t": out += "\t"
                case "n": out += "\n"
                case "r": out += "\r"
                case "\\": out += "\\"
                default: out.append(next)
                }
            } else {
                out.append(ch)
            }
        }
        return out
    }

    func serialize() -> String {
        var lines = ["MEWPAW-LIBRARY-1"]
        for b in bookmarks.sorted(by: { $0.id < $1.id }) {
            lines.append(["B", b.id, b.url, b.title, b.folder,
                          String(b.created), String(b.updated),
                          b.deleted ? "1" : "0"].map(Library.escape).joined(separator: "\t"))
        }
        for h in history.sorted(by: { $0.url < $1.url }) {
            lines.append(["H", h.url, h.title, String(h.visited), String(h.updated),
                          String(h.count), h.deleted ? "1" : "0"]
                .map(Library.escape).joined(separator: "\t"))
        }
        for (index, url) in tabs.enumerated() {
            lines.append(["T", String(index), url].map(Library.escape).joined(separator: "\t"))
        }
        lines.append("A\t\(activeTab)")
        return lines.joined(separator: "\n") + "\n"
    }

    static func parse(_ text: String) -> Library? {
        var lines = text.components(separatedBy: "\n")
        guard let first = lines.first, first == "MEWPAW-LIBRARY-1" else { return nil }
        lines.removeFirst()
        var lib = Library()
        var tabPairs: [(Int, String)] = []
        for line in lines where !line.isEmpty {
            let fields = line.components(separatedBy: "\t").map(unescape)
            guard let kind = fields.first else { continue }
            switch kind {
            case "B" where fields.count >= 8:
                lib.bookmarks.append(Bookmark(
                    id: fields[1], url: fields[2], title: fields[3], folder: fields[4],
                    created: Int64(fields[5]) ?? 0, updated: Int64(fields[6]) ?? 0,
                    deleted: fields[7] == "1"))
            case "H" where fields.count >= 7:
                lib.history.append(HistoryEntry(
                    url: fields[1], title: fields[2],
                    visited: Int64(fields[3]) ?? 0, updated: Int64(fields[4]) ?? 0,
                    count: Int(fields[5]) ?? 0, deleted: fields[6] == "1"))
            case "T" where fields.count >= 3:
                tabPairs.append((Int(fields[1]) ?? tabPairs.count, fields[2]))
            case "A" where fields.count >= 2:
                lib.activeTab = Int(fields[1]) ?? 0
            default:
                continue
            }
        }
        lib.tabs = tabPairs.sorted(by: { $0.0 < $1.0 }).map { $0.1 }
        if lib.tabs.isEmpty { lib.activeTab = 0 }
        else { lib.activeTab = min(max(0, lib.activeTab), lib.tabs.count - 1) }
        return lib
    }

    // MARK: - Merge (union, last-writer-wins, tombstone wins ties)

    mutating func merge(_ other: Library) {
        var byID: [String: Bookmark] = [:]
        for b in bookmarks { byID[b.id] = b }
        for b in other.bookmarks {
            if let existing = byID[b.id] {
                if b.updated > existing.updated
                    || (b.updated == existing.updated && b.deleted && !existing.deleted) {
                    byID[b.id] = b
                }
            } else {
                byID[b.id] = b
            }
        }
        bookmarks = Array(byID.values)

        var byURL: [String: HistoryEntry] = [:]
        for h in history { byURL[h.url] = h }
        for h in other.history {
            if let existing = byURL[h.url] {
                var winner = existing
                if h.updated > existing.updated
                    || (h.updated == existing.updated && h.deleted && !existing.deleted) {
                    winner = h
                }
                winner.count = max(existing.count, h.count)
                winner.visited = max(existing.visited, h.visited)
                byURL[h.url] = winner
            } else {
                byURL[h.url] = h
            }
        }
        history = Array(byURL.values)
        // Session is device-local: merging never replaces this device's tabs.
    }

    // MARK: - Bookmarks

    var liveBookmarks: [Bookmark] {
        bookmarks.filter { !$0.deleted }
            .sorted { $0.title.lowercased() < $1.title.lowercased() }
    }

    var folders: [String] {
        Array(Set(liveBookmarks.map { $0.folder })).sorted()
    }

    func isBookmarked(url: String) -> Bool {
        bookmarks.contains { $0.url == url && !$0.deleted }
    }

    /// Star toggle. Returns true when the page is now bookmarked.
    @discardableResult
    mutating func toggleStar(url: String, title: String, now: Int64 = Library.now()) -> Bool {
        if let index = bookmarks.firstIndex(where: { $0.url == url && !$0.deleted }) {
            bookmarks[index].deleted = true
            bookmarks[index].updated = now
            return false
        }
        if let index = bookmarks.firstIndex(where: { $0.url == url }) {
            bookmarks[index].deleted = false
            bookmarks[index].title = title.isEmpty ? url : title
            bookmarks[index].updated = now
            return true
        }
        bookmarks.append(Bookmark(id: UUID().uuidString.lowercased(), url: url,
                                  title: title.isEmpty ? url : title,
                                  folder: "Bookmarks", created: now,
                                  updated: now, deleted: false))
        return true
    }

    mutating func deleteBookmark(id: String, now: Int64 = Library.now()) {
        if let index = bookmarks.firstIndex(where: { $0.id == id }) {
            bookmarks[index].deleted = true
            bookmarks[index].updated = now
        }
    }

    func searchBookmarks(_ query: String, folder: String? = nil) -> [Bookmark] {
        let q = query.lowercased()
        return liveBookmarks.filter { b in
            (folder == nil || b.folder == folder)
                && (q.isEmpty || b.title.lowercased().contains(q)
                    || b.url.lowercased().contains(q))
        }
    }

    // MARK: - History

    var liveHistory: [HistoryEntry] {
        history.filter { !$0.deleted }.sorted { $0.visited > $1.visited }
    }

    mutating func recordHistory(url: String, title: String, now: Int64 = Library.now()) {
        guard url.hasPrefix("https://") || url.hasPrefix("http://") else { return }
        if let index = history.firstIndex(where: { $0.url == url }) {
            history[index].title = title.isEmpty ? history[index].title : title
            history[index].visited = now
            history[index].updated = now
            history[index].count += 1
            history[index].deleted = false
        } else {
            history.append(HistoryEntry(url: url, title: title.isEmpty ? url : title,
                                        visited: now, updated: now, count: 1,
                                        deleted: false))
        }
    }

    func searchHistory(_ query: String) -> [HistoryEntry] {
        let q = query.lowercased()
        if q.isEmpty { return liveHistory }
        return liveHistory.filter {
            $0.title.lowercased().contains(q) || $0.url.lowercased().contains(q)
        }
    }

    enum ClearRange { case lastHour, today, all }

    /// Clearing writes tombstones so a later sync does not resurrect entries.
    mutating func clearHistory(_ range: ClearRange, now: Int64 = Library.now(),
                               startOfToday: Int64) {
        let cutoff: Int64
        switch range {
        case .lastHour: cutoff = now - 3600
        case .today: cutoff = startOfToday
        case .all: cutoff = Int64.min
        }
        for index in history.indices where !history[index].deleted
            && history[index].visited >= cutoff {
            history[index].deleted = true
            history[index].updated = now
        }
    }

    mutating func tombstoneHistory(hosts: Set<String>, now: Int64 = Library.now()) {
        for index in history.indices where !history[index].deleted {
            if let host = URL(string: history[index].url)?.host?.lowercased(),
               hosts.contains(host) {
                history[index].deleted = true
                history[index].updated = now
            }
        }
    }

    // MARK: - Suggestions (bookmarks first)

    struct Suggestion: Identifiable, Equatable {
        var id: String { (isBookmark ? "b:" : "h:") + url }
        let url: String
        let title: String
        let isBookmark: Bool
    }

    func suggestions(for query: String, limit: Int = 6) -> [Suggestion] {
        let q = query.trimmingCharacters(in: .whitespaces).lowercased()
        guard q.count >= 2 else { return [] }
        var out: [Suggestion] = []
        var seen = Set<String>()
        for b in searchBookmarks(q) where !seen.contains(b.url) {
            seen.insert(b.url)
            out.append(Suggestion(url: b.url, title: b.title, isBookmark: true))
        }
        for h in searchHistory(q) where !seen.contains(h.url) {
            seen.insert(h.url)
            out.append(Suggestion(url: h.url, title: h.title, isBookmark: false))
        }
        return Array(out.prefix(limit))
    }

    // MARK: - Netscape HTML import / export (http/https only)

    static func htmlEscape(_ s: String) -> String {
        s.replacingOccurrences(of: "&", with: "&amp;")
            .replacingOccurrences(of: "<", with: "&lt;")
            .replacingOccurrences(of: ">", with: "&gt;")
            .replacingOccurrences(of: "\"", with: "&quot;")
    }

    static func htmlUnescape(_ s: String) -> String {
        s.replacingOccurrences(of: "&quot;", with: "\"")
            .replacingOccurrences(of: "&#39;", with: "'")
            .replacingOccurrences(of: "&apos;", with: "'")
            .replacingOccurrences(of: "&lt;", with: "<")
            .replacingOccurrences(of: "&gt;", with: ">")
            .replacingOccurrences(of: "&amp;", with: "&")
    }

    func exportBookmarksHTML() -> String {
        var out = """
        <!DOCTYPE NETSCAPE-Bookmark-file-1>
        <META HTTP-EQUIV="Content-Type" CONTENT="text/html; charset=UTF-8">
        <TITLE>Bookmarks</TITLE>
        <H1>Bookmarks</H1>
        <DL><p>

        """
        let grouped = Dictionary(grouping: liveBookmarks, by: { $0.folder })
        for folder in grouped.keys.sorted() {
            let items = (grouped[folder] ?? [])
                .filter { $0.url.hasPrefix("https://") || $0.url.hasPrefix("http://") }
            if items.isEmpty { continue }
            out += "    <DT><H3>\(Library.htmlEscape(folder))</H3>\n    <DL><p>\n"
            for b in items {
                out += "        <DT><A HREF=\"\(Library.htmlEscape(b.url))\" ADD_DATE=\"\(b.created)\">\(Library.htmlEscape(b.title))</A>\n"
            }
            out += "    </DL><p>\n"
        }
        out += "</DL><p>\n"
        return out
    }

    /// Parses Netscape bookmark HTML. Non-http(s) links are skipped.
    static func parseBookmarksHTML(_ html: String, now: Int64 = Library.now()) -> [Bookmark] {
        var result: [Bookmark] = []
        var folderStack: [String] = []
        var pendingFolder: String?
        let pattern = "(?i)<H3[^>]*>([^<]*)</H3>|<DL|<\\/DL>|<A\\s+[^>]*HREF\\s*=\\s*\"([^\"]*)\"[^>]*>([^<]*)</A>"
        guard let regex = try? NSRegularExpression(pattern: pattern) else { return [] }
        let ns = html as NSString
        for match in regex.matches(in: html, range: NSRange(location: 0, length: ns.length)) {
            let whole = ns.substring(with: match.range)
            let upper = whole.uppercased()
            if match.range(at: 1).location != NSNotFound {
                pendingFolder = htmlUnescape(ns.substring(with: match.range(at: 1)))
                    .trimmingCharacters(in: .whitespaces)
            } else if upper.hasPrefix("</DL") {
                if !folderStack.isEmpty { folderStack.removeLast() }
            } else if upper.hasPrefix("<DL") {
                folderStack.append(pendingFolder ?? "")
                pendingFolder = nil
            } else if match.range(at: 2).location != NSNotFound {
                let url = htmlUnescape(ns.substring(with: match.range(at: 2)))
                guard url.hasPrefix("https://") || url.hasPrefix("http://") else { continue }
                let title = htmlUnescape(ns.substring(with: match.range(at: 3)))
                    .trimmingCharacters(in: .whitespaces)
                let folder = folderStack.filter { !$0.isEmpty }.joined(separator: "/")
                result.append(Bookmark(
                    id: UUID().uuidString.lowercased(), url: url,
                    title: title.isEmpty ? url : title,
                    folder: folder.isEmpty ? "Bookmarks" : folder,
                    created: now, updated: now, deleted: false))
            }
        }
        return result
    }

    /// Import: an existing live bookmark for the same address is updated,
    /// not duplicated. Returns how many were added or updated.
    @discardableResult
    mutating func importBookmarks(_ incoming: [Bookmark],
                                  now: Int64 = Library.now()) -> Int {
        var changed = 0
        for item in incoming {
            if let index = bookmarks.firstIndex(where: { $0.url == item.url }) {
                bookmarks[index].title = item.title
                bookmarks[index].folder = item.folder
                bookmarks[index].deleted = false
                bookmarks[index].updated = now
            } else {
                var copy = item
                copy.updated = now
                bookmarks.append(copy)
            }
            changed += 1
        }
        return changed
    }
}
