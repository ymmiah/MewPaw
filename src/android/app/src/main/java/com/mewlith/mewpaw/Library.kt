package com.mewlith.mewpaw

/**
 * MewPaw library: bookmarks, history and session tabs. Pure logic, no
 * android.* imports, so JVM unit tests can run it.
 *
 * Serialised format (must match desktop exactly):
 *   MEWPAW-LIBRARY-1
 *   B<tab>id<tab>url<tab>title<tab>folder<tab>created<tab>updated<tab>deleted 0/1
 *   H<tab>url<tab>title<tab>visited<tab>updated<tab>count<tab>deleted 0/1
 *   T<tab>index<tab>url
 *   A<tab>activeIndex
 * Fields are escaped: backslash, tab, newline and carriage return become
 * backslash sequences. Merge is union by bookmark id / history url with
 * last-writer-wins on `updated`; a tombstone (deleted) wins ties, and the
 * history visit count keeps the maximum.
 */
class Library {

    data class Bookmark(
        val id: String, val url: String, val title: String, val folder: String,
        val created: Long, val updated: Long, val deleted: Boolean
    )

    data class HistoryEntry(
        val url: String, val title: String, val visited: Long,
        val updated: Long, val count: Int, val deleted: Boolean
    )

    data class Suggestion(val url: String, val title: String, val source: String)

    val bookmarks = linkedMapOf<String, Bookmark>()
    val history = linkedMapOf<String, HistoryEntry>()
    var sessionTabs: List<String> = emptyList()
    var sessionActive: Int = 0

    // ---------------- Bookmarks ----------------
    fun liveBookmarks(): List<Bookmark> =
        bookmarks.values.filter { !it.deleted }
            .sortedWith(compareBy<Bookmark> { it.folder.lowercase() }
                .thenBy { it.title.lowercase() })

    fun folders(): List<String> =
        liveBookmarks().map { it.folder.ifEmpty { "Bookmarks" } }.distinct().sorted()

    fun bookmarkForUrl(url: String): Bookmark? =
        bookmarks.values.firstOrNull { !it.deleted && it.url == url }

    fun isBookmarked(url: String): Boolean = bookmarkForUrl(url) != null

    /** Star toggle. Returns true if the page is now bookmarked. */
    fun toggleBookmark(url: String, title: String, now: Long, folder: String = "Bookmarks"): Boolean {
        if (!isWebUrl(url)) return false
        val existing = bookmarkForUrl(url)
        return if (existing != null) {
            bookmarks[existing.id] = existing.copy(updated = now, deleted = true)
            false
        } else {
            // Reuse a tombstone id for the same url so merges stay stable.
            val tomb = bookmarks.values.firstOrNull { it.deleted && it.url == url }
            val id = tomb?.id ?: newId(url, now)
            bookmarks[id] = Bookmark(
                id, url, title.ifEmpty { url }, folder,
                tomb?.created ?: now, now, false)
            true
        }
    }

    fun addBookmark(id: String, url: String, title: String, folder: String, now: Long): Boolean {
        if (!isWebUrl(url)) return false
        val existing = bookmarks[id]
        bookmarks[id] = Bookmark(
            id, url, title.ifEmpty { url }, folder.ifEmpty { "Bookmarks" },
            existing?.created ?: now, now, false)
        return true
    }

    fun deleteBookmark(id: String, now: Long) {
        val existing = bookmarks[id] ?: return
        bookmarks[id] = existing.copy(updated = now, deleted = true)
    }

    fun searchBookmarks(query: String): List<Bookmark> {
        val q = query.trim().lowercase()
        val all = liveBookmarks()
        if (q.isEmpty()) return all
        return all.filter {
            it.title.lowercase().contains(q) || it.url.lowercase().contains(q) ||
                it.folder.lowercase().contains(q)
        }
    }

    // ---------------- History ----------------
    fun liveHistory(): List<HistoryEntry> =
        history.values.filter { !it.deleted }.sortedByDescending { it.visited }

    /**
     * Record a visit. Private tabs are never recorded, and only web
     * (http/https) pages count. Returns true if recorded.
     */
    fun recordHistory(url: String, title: String, now: Long, isPrivate: Boolean): Boolean {
        if (isPrivate) return false
        if (!isWebUrl(url)) return false
        val existing = history[url]
        history[url] = HistoryEntry(
            url, title.ifEmpty { existing?.title ?: url }, now, now,
            (existing?.count ?: 0) + 1, false)
        return true
    }

    fun searchHistory(query: String): List<HistoryEntry> {
        val q = query.trim().lowercase()
        val all = liveHistory()
        if (q.isEmpty()) return all
        return all.filter {
            it.title.lowercase().contains(q) || it.url.lowercase().contains(q)
        }
    }

    /**
     * Clear history from [cutoff] onwards (0 = everything) by tombstoning, so
     * the clear also wins when merging with another device. Returns how many
     * entries were cleared.
     */
    fun clearHistory(cutoff: Long, now: Long): Int {
        var cleared = 0
        for ((url, entry) in history.toList()) {
            if (!entry.deleted && entry.visited >= cutoff) {
                history[url] = entry.copy(updated = now, deleted = true)
                cleared++
            }
        }
        return cleared
    }

    /** Tombstone every history entry whose host matches [host] or a subdomain. */
    fun clearHistoryForHost(host: String, now: Long): Int {
        val target = host.lowercase().removePrefix("www.")
        var cleared = 0
        for ((url, entry) in history.toList()) {
            if (entry.deleted) continue
            val entryHost = PawShield.hostOf(url)
            if (entryHost == target || entryHost.endsWith(".$target")) {
                history[url] = entry.copy(updated = now, deleted = true)
                cleared++
            }
        }
        return cleared
    }

    // ---------------- Session ----------------
    /** Only non-private web tabs are ever saved for restore. */
    fun setSession(urls: List<String>, active: Int) {
        sessionTabs = urls.filter { isWebUrl(it) }
        sessionActive = if (sessionTabs.isEmpty()) 0
            else active.coerceIn(0, sessionTabs.lastIndex)
    }

    // ---------------- Omnibox suggestions ----------------
    /**
     * Bookmarks first, then history, de-duplicated by url. Simple scoring:
     * title/url prefix beats a plain substring; history breaks ties by visits.
     */
    fun suggest(query: String, limit: Int = 6): List<Suggestion> {
        val q = query.trim().lowercase()
        if (q.isEmpty()) return emptyList()
        fun score(title: String, url: String): Int {
            val t = title.lowercase(); val u = url.lowercase()
            return when {
                t.startsWith(q) || u.startsWith(q) || u.removePrefix("https://").startsWith(q) -> 3
                t.contains(q) || u.contains(q) -> 2
                q.split(" ").all { it.isEmpty() || t.contains(it) || u.contains(it) } -> 1
                else -> 0
            }
        }
        val out = mutableListOf<Suggestion>()
        val seen = mutableSetOf<String>()
        val bookmarkHits = liveBookmarks()
            .map { it to score(it.title, it.url) }
            .filter { it.second > 0 }
            .sortedByDescending { it.second }
        for ((bookmark, _) in bookmarkHits) {
            if (seen.add(bookmark.url)) {
                out.add(Suggestion(bookmark.url, bookmark.title, "bookmark"))
            }
            if (out.size >= limit) return out
        }
        val historyHits = liveHistory()
            .map { it to score(it.title, it.url) }
            .filter { it.second > 0 }
            .sortedWith(compareByDescending<Pair<HistoryEntry, Int>> { it.second }
                .thenByDescending { it.first.count }
                .thenByDescending { it.first.visited })
        for ((entry, _) in historyHits) {
            if (seen.add(entry.url)) {
                out.add(Suggestion(entry.url, entry.title, "history"))
            }
            if (out.size >= limit) return out
        }
        return out
    }

    // ---------------- Merge ----------------
    /** Merge [other] into this library (desktop rules, see class doc). */
    fun merge(other: Library) {
        for ((id, incoming) in other.bookmarks) {
            val mine = bookmarks[id]
            if (mine == null || incoming.updated > mine.updated ||
                (incoming.updated == mine.updated && incoming.deleted && !mine.deleted)) {
                bookmarks[id] = incoming
            }
        }
        for ((url, incoming) in other.history) {
            val mine = history[url]
            if (mine == null) {
                history[url] = incoming
            } else {
                val winner = when {
                    incoming.updated > mine.updated -> incoming
                    incoming.updated == mine.updated && incoming.deleted && !mine.deleted -> incoming
                    else -> mine
                }
                history[url] = winner.copy(count = maxOf(mine.count, incoming.count))
            }
        }
        // Keep the local session; adopt the other only if we have none.
        if (sessionTabs.isEmpty() && other.sessionTabs.isNotEmpty()) {
            sessionTabs = other.sessionTabs
            sessionActive = other.sessionActive
        }
    }

    // ---------------- Serialise / parse ----------------
    fun serialize(): String {
        val sb = StringBuilder()
        sb.append("MEWPAW-LIBRARY-1\n")
        for (b in bookmarks.values) {
            sb.append("B\t").append(escape(b.id)).append('\t')
                .append(escape(b.url)).append('\t')
                .append(escape(b.title)).append('\t')
                .append(escape(b.folder)).append('\t')
                .append(b.created).append('\t')
                .append(b.updated).append('\t')
                .append(if (b.deleted) "1" else "0").append('\n')
        }
        for (h in history.values) {
            sb.append("H\t").append(escape(h.url)).append('\t')
                .append(escape(h.title)).append('\t')
                .append(h.visited).append('\t')
                .append(h.updated).append('\t')
                .append(h.count).append('\t')
                .append(if (h.deleted) "1" else "0").append('\n')
        }
        sessionTabs.forEachIndexed { index, url ->
            sb.append("T\t").append(index).append('\t').append(escape(url)).append('\n')
        }
        sb.append("A\t").append(sessionActive).append('\n')
        return sb.toString()
    }

    // ---------------- Netscape bookmark HTML ----------------
    fun exportBookmarksHtml(): String {
        val sb = StringBuilder()
        sb.append("<!DOCTYPE NETSCAPE-Bookmark-file-1>\n")
        sb.append("<META HTTP-EQUIV=\"Content-Type\" CONTENT=\"text/html; charset=UTF-8\">\n")
        sb.append("<TITLE>Bookmarks</TITLE>\n<H1>Bookmarks</H1>\n<DL><p>\n")
        var currentFolder: String? = null
        for (b in liveBookmarks()) {
            val folder = b.folder.ifEmpty { "Bookmarks" }
            if (folder != currentFolder) {
                if (currentFolder != null) sb.append("</DL><p>\n")
                sb.append("<DT><H3>").append(htmlEscape(folder)).append("</H3>\n<DL><p>\n")
                currentFolder = folder
            }
            sb.append("<DT><A HREF=\"").append(htmlEscape(b.url))
                .append("\" ADD_DATE=\"").append(b.created / 1000).append("\">")
                .append(htmlEscape(b.title)).append("</A>\n")
        }
        if (currentFolder != null) sb.append("</DL><p>\n")
        sb.append("</DL><p>\n")
        return sb.toString()
    }

    /**
     * Import Netscape bookmark HTML. Only http/https links are accepted;
     * anything else (script URLs, local files, data URLs) is refused.
     * Returns how many bookmarks were imported.
     */
    fun importBookmarksHtml(html: String, now: Long): Int {
        var folder = "Bookmarks"
        var imported = 0
        val token = Regex(
            "<H3[^>]*>(.*?)</H3>|<A\\s+[^>]*HREF\\s*=\\s*\"([^\"]*)\"[^>]*>(.*?)</A>",
            setOf(RegexOption.IGNORE_CASE, RegexOption.DOT_MATCHES_ALL))
        for (match in token.findAll(html)) {
            val folderName = match.groups[1]?.value
            if (folderName != null) {
                folder = htmlUnescape(stripTags(folderName)).trim()
                    .ifEmpty { "Bookmarks" }
                continue
            }
            val url = htmlUnescape(match.groups[2]?.value ?: "").trim()
            if (!isWebUrl(url)) continue
            val title = htmlUnescape(stripTags(match.groups[3]?.value ?: "")).trim()
            val existing = bookmarkForUrl(url)
            if (existing != null) {
                bookmarks[existing.id] = existing.copy(
                    title = title.ifEmpty { existing.title }, folder = folder,
                    updated = now, deleted = false)
            } else {
                val tomb = bookmarks.values.firstOrNull { it.deleted && it.url == url }
                val id = tomb?.id ?: newId(url, now + imported)
                bookmarks[id] = Bookmark(
                    id, url, title.ifEmpty { url }, folder,
                    tomb?.created ?: now, now, false)
            }
            imported++
        }
        return imported
    }

    companion object {
        fun isWebUrl(url: String): Boolean {
            val lower = url.trim().lowercase()
            return lower.startsWith("https://") || lower.startsWith("http://")
        }

        fun escape(field: String): String = field
            .replace("\\", "\\\\")
            .replace("\t", "\\t")
            .replace("\n", "\\n")
            .replace("\r", "\\r")

        fun unescape(field: String): String {
            val sb = StringBuilder()
            var i = 0
            while (i < field.length) {
                val c = field[i]
                if (c == '\\' && i + 1 < field.length) {
                    when (field[i + 1]) {
                        't' -> sb.append('\t')
                        'n' -> sb.append('\n')
                        'r' -> sb.append('\r')
                        '\\' -> sb.append('\\')
                        else -> { sb.append(c); sb.append(field[i + 1]) }
                    }
                    i += 2
                } else {
                    sb.append(c); i++
                }
            }
            return sb.toString()
        }

        fun parse(text: String): Library {
            val library = Library()
            val lines = text.lines()
            require(lines.isNotEmpty() && lines[0].trim() == "MEWPAW-LIBRARY-1") {
                "Not a MewPaw library file"
            }
            val tabs = sortedMapOf<Int, String>()
            for (line in lines.drop(1)) {
                if (line.isEmpty()) continue
                val parts = line.split("\t")
                when (parts[0]) {
                    "B" -> if (parts.size >= 8) {
                        val bookmark = Bookmark(
                            unescape(parts[1]), unescape(parts[2]),
                            unescape(parts[3]), unescape(parts[4]),
                            parts[5].toLongOrNull() ?: 0L,
                            parts[6].toLongOrNull() ?: 0L,
                            parts[7] == "1")
                        library.bookmarks[bookmark.id] = bookmark
                    }
                    "H" -> if (parts.size >= 7) {
                        val entry = HistoryEntry(
                            unescape(parts[1]), unescape(parts[2]),
                            parts[3].toLongOrNull() ?: 0L,
                            parts[4].toLongOrNull() ?: 0L,
                            parts[5].toIntOrNull() ?: 0,
                            parts[6] == "1")
                        library.history[entry.url] = entry
                    }
                    "T" -> if (parts.size >= 3) {
                        val index = parts[1].toIntOrNull() ?: tabs.size
                        tabs[index] = unescape(parts[2])
                    }
                    "A" -> if (parts.size >= 2) {
                        library.sessionActive = parts[1].toIntOrNull() ?: 0
                    }
                    // Unknown lines are ignored so newer files still open.
                }
            }
            library.sessionTabs = tabs.values.filter { isWebUrl(it) }
            if (library.sessionTabs.isNotEmpty()) {
                library.sessionActive =
                    library.sessionActive.coerceIn(0, library.sessionTabs.lastIndex)
            } else {
                library.sessionActive = 0
            }
            return library
        }

        private fun newId(url: String, seed: Long): String {
            var hash = seed
            for (c in url) hash = hash * 31 + c.code
            return "bm-" + (hash and Long.MAX_VALUE).toString(36) + "-" + seed.toString(36)
        }

        private fun stripTags(text: String): String = text.replace(Regex("<[^>]*>"), "")

        fun htmlEscape(text: String): String = text
            .replace("&", "&amp;").replace("<", "&lt;").replace(">", "&gt;")
            .replace("\"", "&quot;")

        fun htmlUnescape(text: String): String = text
            .replace("&lt;", "<").replace("&gt;", ">")
            .replace("&quot;", "\"").replace("&#39;", "'")
            .replace("&apos;", "'").replace("&amp;", "&")
    }
}
