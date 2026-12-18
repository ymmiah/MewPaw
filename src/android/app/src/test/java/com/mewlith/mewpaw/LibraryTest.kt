package com.mewlith.mewpaw

import org.junit.Assert.*
import org.junit.Test

class LibraryTest {

    @Test fun serializeRoundtrip() {
        val library = Library()
        library.addBookmark("b1", "https://example.org/", "Ex\tample\nOne", "Reading", 100)
        library.recordHistory("https://example.org/", "Example", 200, isPrivate = false)
        library.setSession(listOf("https://example.org/", "https://example.net/"), 1)
        val text = library.serialize()
        assertTrue(text.startsWith("MEWPAW-LIBRARY-1\n"))
        val parsed = Library.parse(text)
        assertEquals(1, parsed.liveBookmarks().size)
        assertEquals("Ex\tample\nOne", parsed.liveBookmarks()[0].title)
        assertEquals("Reading", parsed.liveBookmarks()[0].folder)
        assertEquals(1, parsed.liveHistory().size)
        assertEquals(listOf("https://example.org/", "https://example.net/"), parsed.sessionTabs)
        assertEquals(1, parsed.sessionActive)
        assertEquals(text, parsed.serialize())
    }

    @Test fun mergeTombstoneWinsTiesAndLastWriterWins() {
        val mine = Library()
        mine.addBookmark("b1", "https://example.org/", "Mine", "Bookmarks", 100)
        mine.recordHistory("https://example.org/", "Mine", 100, isPrivate = false)

        val other = Library()
        other.bookmarks["b1"] = Library.Bookmark(
            "b1", "https://example.org/", "Mine", "Bookmarks", 100, 100, deleted = true)
        other.bookmarks["b2"] = Library.Bookmark(
            "b2", "https://example.net/", "Other", "Bookmarks", 100, 100, deleted = false)
        // Same updated, tombstone wins; count keeps the maximum.
        other.history["https://example.org/"] = Library.HistoryEntry(
            "https://example.org/", "Mine", 100, 100, 7, deleted = true)

        mine.merge(other)
        assertEquals(listOf("b2"), mine.liveBookmarks().map { it.id })
        assertTrue(mine.liveHistory().isEmpty())
        assertEquals(7, mine.history["https://example.org/"]!!.count)

        // A later write revives it.
        val later = Library()
        later.bookmarks["b1"] = Library.Bookmark(
            "b1", "https://example.org/", "Back", "Bookmarks", 100, 200, deleted = false)
        mine.merge(later)
        assertTrue(mine.liveBookmarks().any { it.id == "b1" && it.title == "Back" })
    }

    @Test fun htmlImportRefusesScriptUrls() {
        val html = """
            <!DOCTYPE NETSCAPE-Bookmark-file-1>
            <DL><p>
            <DT><H3>Reading</H3>
            <DL><p>
            <DT><A HREF="https://example.org/">Example</A>
            <DT><A HREF="javascript:alert(1)">Bad</A>
            <DT><A HREF="data:text/html;base64,SGVsbG8=">Data</A>
            <DT><A HREF="file:///etc/passwd">File</A>
            </DL><p>
            </DL><p>
        """.trimIndent()
        val library = Library()
        val imported = library.importBookmarksHtml(html, 1000)
        assertEquals(1, imported)
        assertEquals("https://example.org/", library.liveBookmarks()[0].url)
        assertEquals("Reading", library.liveBookmarks()[0].folder)
        val exported = library.exportBookmarksHtml()
        assertTrue(exported.contains("https://example.org/"))
        assertFalse(exported.contains("javascript:"))
    }

    @Test fun suggestionsBookmarksFirstDeduped() {
        val library = Library()
        library.addBookmark("b1", "https://example.org/", "Example", "Bookmarks", 100)
        library.recordHistory("https://example.org/", "Example", 200, isPrivate = false)
        library.recordHistory("https://example.net/news", "Example News", 300, isPrivate = false)
        val suggestions = library.suggest("exam")
        assertEquals(2, suggestions.size)
        assertEquals("bookmark", suggestions[0].source)
        assertEquals("https://example.org/", suggestions[0].url)
        assertEquals("history", suggestions[1].source)
        assertTrue(library.suggest("").isEmpty())
        assertTrue(library.suggest("no-match-here").isEmpty())
    }

    @Test fun privateHistoryNotRecorded() {
        val library = Library()
        assertFalse(library.recordHistory("https://example.org/", "Example", 100, isPrivate = true))
        assertTrue(library.liveHistory().isEmpty())
        assertTrue(library.recordHistory("https://example.org/", "Example", 100, isPrivate = false))
        assertFalse(library.recordHistory("about:blank", "Blank", 100, isPrivate = false))
        assertEquals(1, library.liveHistory().size)
    }

    @Test fun starToggleAndClearHistory() {
        val library = Library()
        assertTrue(library.toggleBookmark("https://example.org/", "Example", 100))
        assertTrue(library.isBookmarked("https://example.org/"))
        assertFalse(library.toggleBookmark("https://example.org/", "Example", 200))
        assertFalse(library.isBookmarked("https://example.org/"))
        // Tombstone is kept for merges.
        assertEquals(1, library.bookmarks.size)

        library.recordHistory("https://old.example/", "Old", 100, isPrivate = false)
        library.recordHistory("https://new.example/", "New", 10_000, isPrivate = false)
        assertEquals(1, library.clearHistory(cutoff = 5_000, now = 11_000))
        assertEquals(listOf("https://old.example/"), library.liveHistory().map { it.url })
        assertEquals(1, library.clearHistory(cutoff = 0, now = 12_000))
        assertTrue(library.liveHistory().isEmpty())
    }

    @Test fun searchAndFolders() {
        val library = Library()
        library.addBookmark("b1", "https://example.org/", "Example", "Reading", 100)
        library.addBookmark("b2", "https://example.net/", "Other", "Work", 100)
        assertEquals(listOf("Reading", "Work"), library.folders())
        assertEquals(1, library.searchBookmarks("reading").size)
        assertEquals(2, library.searchBookmarks("example").size)
    }
}
