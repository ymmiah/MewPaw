import XCTest
@testable import MewPaw

final class LibraryTests: XCTestCase {
    func testSerializeParseRoundTripWithEscapes() {
        var lib = Library()
        lib.bookmarks = [Bookmark(id: "a-1", url: "https://example.org/?x=1\t2",
                                  title: "Tab\tand\nnewline\\back",
                                  folder: "Work/Docs", created: 100,
                                  updated: 200, deleted: false)]
        lib.history = [HistoryEntry(url: "https://example.org/", title: "Example",
                                    visited: 150, updated: 150, count: 3,
                                    deleted: false)]
        lib.tabs = ["https://example.org/", "https://example.net/"]
        lib.activeTab = 1
        let text = lib.serialize()
        XCTAssertTrue(text.hasPrefix("MEWPAW-LIBRARY-1\n"))
        let parsed = Library.parse(text)
        XCTAssertEqual(parsed?.bookmarks, lib.bookmarks)
        XCTAssertEqual(parsed?.history, lib.history)
        XCTAssertEqual(parsed?.tabs, lib.tabs)
        XCTAssertEqual(parsed?.activeTab, 1)
        XCTAssertNil(Library.parse("not a library"))
    }

    func testMergeUnionLastWriterWinsTombstoneTies() {
        var mine = Library()
        mine.bookmarks = [
            Bookmark(id: "1", url: "https://a.example/", title: "Old",
                     folder: "Bookmarks", created: 1, updated: 10, deleted: false),
            Bookmark(id: "2", url: "https://b.example/", title: "Keep",
                     folder: "Bookmarks", created: 1, updated: 10, deleted: false)
        ]
        mine.history = [HistoryEntry(url: "https://a.example/", title: "A",
                                     visited: 10, updated: 10, count: 2,
                                     deleted: false)]
        var theirs = Library()
        theirs.bookmarks = [
            // Newer wins.
            Bookmark(id: "1", url: "https://a.example/", title: "New",
                     folder: "Bookmarks", created: 1, updated: 20, deleted: false),
            // Tombstone wins a tie.
            Bookmark(id: "2", url: "https://b.example/", title: "Keep",
                     folder: "Bookmarks", created: 1, updated: 10, deleted: true),
            // Union: only on their side.
            Bookmark(id: "3", url: "https://c.example/", title: "C",
                     folder: "Bookmarks", created: 1, updated: 5, deleted: false)
        ]
        theirs.history = [HistoryEntry(url: "https://a.example/", title: "A",
                                       visited: 9, updated: 10, count: 7,
                                       deleted: true)]
        mine.merge(theirs)
        XCTAssertEqual(mine.bookmarks.count, 3)
        XCTAssertEqual(mine.bookmarks.first(where: { $0.id == "1" })?.title, "New")
        XCTAssertEqual(mine.bookmarks.first(where: { $0.id == "2" })?.deleted, true)
        XCTAssertEqual(mine.liveBookmarks.map { $0.id }.sorted(), ["1", "3"])
        let history = mine.history.first
        XCTAssertEqual(history?.deleted, true) // tombstone wins tie
        XCTAssertEqual(history?.count, 7) // count is max
        XCTAssertEqual(history?.visited, 10)
    }

    func testStarToggleAndFolders() {
        var lib = Library()
        XCTAssertTrue(lib.toggleStar(url: "https://example.org/",
                                     title: "Example", now: 100))
        XCTAssertTrue(lib.isBookmarked(url: "https://example.org/"))
        XCTAssertFalse(lib.toggleStar(url: "https://example.org/",
                                      title: "Example", now: 200))
        XCTAssertFalse(lib.isBookmarked(url: "https://example.org/"))
        XCTAssertEqual(lib.bookmarks.first?.deleted, true) // tombstone kept
        XCTAssertTrue(lib.toggleStar(url: "https://example.org/",
                                     title: "Example", now: 300))
        XCTAssertEqual(lib.bookmarks.count, 1)
    }

    func testHistoryClearTombstones() {
        var lib = Library()
        lib.recordHistory(url: "https://old.example/", title: "Old", now: 100)
        lib.recordHistory(url: "https://new.example/", title: "New", now: 10_000)
        lib.recordHistory(url: "https://new.example/", title: "New", now: 10_100)
        XCTAssertEqual(lib.liveHistory.count, 2)
        XCTAssertEqual(lib.history.first(where: { $0.url.contains("new") })?.count, 2)
        lib.clearHistory(.lastHour, now: 10_100, startOfToday: 5_000)
        XCTAssertEqual(lib.liveHistory.map { $0.url }, ["https://old.example/"])
        lib.clearHistory(.all, now: 10_200, startOfToday: 5_000)
        XCTAssertTrue(lib.liveHistory.isEmpty)
        XCTAssertEqual(lib.history.count, 2) // tombstones retained for sync
        // Non-web addresses are never recorded.
        lib.recordHistory(url: "about:blank", title: "", now: 10_300)
        XCTAssertEqual(lib.history.count, 2)
    }

    func testSuggestionsBookmarksFirst() {
        var lib = Library()
        lib.toggleStar(url: "https://example.org/", title: "Example bookmark", now: 1)
        lib.recordHistory(url: "https://example.net/", title: "Example history", now: 2)
        lib.recordHistory(url: "https://example.org/", title: "Example", now: 3)
        let suggestions = lib.suggestions(for: "example")
        XCTAssertEqual(suggestions.first?.url, "https://example.org/")
        XCTAssertEqual(suggestions.first?.isBookmark, true)
        XCTAssertEqual(suggestions.count, 2) // de-duplicated by address
        XCTAssertTrue(lib.suggestions(for: "e").isEmpty)
    }

    func testNetscapeHTMLRoundTripAndSchemeFilter() {
        var lib = Library()
        lib.bookmarks = [
            Bookmark(id: "1", url: "https://example.org/", title: "Example & Co",
                     folder: "Work", created: 100, updated: 100, deleted: false),
            Bookmark(id: "2", url: "https://example.net/", title: "Net",
                     folder: "Bookmarks", created: 100, updated: 100, deleted: false)
        ]
        let html = lib.exportBookmarksHTML()
        XCTAssertTrue(html.contains("NETSCAPE-Bookmark-file-1"))
        let parsed = Library.parseBookmarksHTML(html, now: 500)
        XCTAssertEqual(parsed.count, 2)
        XCTAssertEqual(parsed.first(where: { $0.url.contains("example.org") })?.folder,
                       "Work")
        XCTAssertEqual(parsed.first(where: { $0.url.contains("example.org") })?.title,
                       "Example & Co")

        let hostile = """
        <DL><p><DT><A HREF="javascript:alert(1)">bad</A>
        <DT><A HREF="file:///etc/passwd">bad</A>
        <DT><A HREF="https://ok.example/">ok</A></DL>
        """
        let filtered = Library.parseBookmarksHTML(hostile, now: 1)
        XCTAssertEqual(filtered.map { $0.url }, ["https://ok.example/"])
    }

    func testImportUpdatesInsteadOfDuplicating() {
        var lib = Library()
        lib.toggleStar(url: "https://example.org/", title: "Old", now: 1)
        let incoming = Library.parseBookmarksHTML(
            "<DL><p><DT><H3>Work</H3><DL><p>" +
            "<DT><A HREF=\"https://example.org/\">New title</A></DL></DL>", now: 2)
        XCTAssertEqual(lib.importBookmarks(incoming, now: 3), 1)
        XCTAssertEqual(lib.bookmarks.count, 1)
        XCTAssertEqual(lib.bookmarks.first?.title, "New title")
        XCTAssertEqual(lib.bookmarks.first?.folder, "Work")
    }
}
