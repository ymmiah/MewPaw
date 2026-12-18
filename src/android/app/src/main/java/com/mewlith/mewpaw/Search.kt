package com.mewlith.mewpaw

/**
 * MewPaw private search picker: engines, bangs, address-bar classification
 * and search settings. Pure logic, no android.* imports, so JVM unit tests
 * can run it. Mirrors src/ios/MewPaw/Search.swift exactly: same engine ids,
 * same defaults, same classification rules.
 *
 * Privacy rules baked in here:
 * - DuckDuckGo is queried by POST (terms stay out of the address bar,
 *   history and server logs that only record URLs). Every other web engine
 *   is GET, and the settings list labels that.
 * - Suggestions are OFF by default, opt-in only, and never fetched in a
 *   private tab, whatever the toggle says.
 * - "My web" never leaves the device: it searches bookmarks/history only.
 * - Custom engines must be an https template containing %s.
 */
data class SearchSettings(
    val defaultEngineId: String = SearchEngines.DEFAULT_ID,
    val privateEngineId: String = SearchEngines.PRIVATE_DEFAULT_ID,
    val suggestionsOn: Boolean = false,
    val myWebFirst: Boolean = true,
    val customName: String = "",
    val customTemplate: String = ""
) {
    /** Unknown ids fall back to the defaults; text fields are trimmed. */
    fun sanitized(): SearchSettings = copy(
        defaultEngineId = if (SearchEngines.byId(defaultEngineId) != null)
            defaultEngineId else SearchEngines.DEFAULT_ID,
        privateEngineId = if (SearchEngines.byId(privateEngineId) != null)
            privateEngineId else SearchEngines.PRIVATE_DEFAULT_ID,
        customName = customName.trim().take(40),
        customTemplate = customTemplate.trim().take(2048)
    )

    fun engineIdFor(isPrivate: Boolean): String =
        if (isPrivate) privateEngineId else defaultEngineId

    companion object {
        // SharedPreferences keys (same names as iOS UserDefaults keys).
        const val KEY_DEFAULT = "search.defaultEngine"
        const val KEY_PRIVATE = "search.privateEngine"
        const val KEY_SUGGESTIONS = "search.suggestionsOn"
        const val KEY_MYWEB_FIRST = "search.myWebFirst"
        const val KEY_CUSTOM_NAME = "search.customName"
        const val KEY_CUSTOM_TEMPLATE = "search.customTemplate"
    }
}

object SearchEngines {

    const val DEFAULT_ID = "duckduckgo"
    const val PRIVATE_DEFAULT_ID = "mojeek"

    /**
     * One picker engine. [getTemplate] contains %s for the encoded query;
     * DuckDuckGo instead uses [postUrl] + [postField]. [suggestTemplate] is
     * null where the engine has no suggestion endpoint we can honestly use,
     * so nothing is sent while typing for those engines.
     */
    data class Engine(
        val id: String,
        val name: String,
        val whoSees: String,
        val indexNote: String,
        val homeUrl: String?,
        val getTemplate: String?,
        val postUrl: String? = null,
        val postField: String? = null,
        val suggestTemplate: String? = null
    ) {
        val methodNote: String
            get() = when {
                id == "myweb" -> "On this device only — nothing is sent anywhere"
                postUrl != null -> "POST — your terms stay out of the address bar and history"
                else -> "GET — your terms appear in the address bar and history"
            }
    }

    /** Picker order. Ids are shared with iOS and desktop; do not rename. */
    val all: List<Engine> = listOf(
        Engine(
            id = "duckduckgo", name = "DuckDuckGo",
            whoSees = "DuckDuckGo sees your search and IP address",
            indexNote = "Syndicated index — results come from other engines' indexes, not its own",
            homeUrl = "https://duckduckgo.com/",
            getTemplate = null,
            postUrl = "https://html.duckduckgo.com/html/",
            postField = "q",
            suggestTemplate = "https://duckduckgo.com/ac/?q=%s&type=list"
        ),
        Engine(
            id = "mojeek", name = "Mojeek",
            whoSees = "Mojeek sees your search and IP address",
            indexNote = "Own index — Mojeek crawls the web itself",
            homeUrl = "https://www.mojeek.com/",
            getTemplate = "https://www.mojeek.com/search?q=%s"
        ),
        Engine(
            id = "brave", name = "Brave Search",
            whoSees = "Brave sees your search and IP address",
            indexNote = "Own index — Brave crawls the web itself",
            homeUrl = "https://search.brave.com/",
            getTemplate = "https://search.brave.com/search?q=%s",
            suggestTemplate = "https://search.brave.com/api/suggest?q=%s"
        ),
        Engine(
            id = "startpage", name = "Startpage",
            whoSees = "Startpage sees your search and IP address",
            indexNote = "Proxied results — Startpage fetches another engine's results for you",
            homeUrl = "https://www.startpage.com/",
            getTemplate = "https://www.startpage.com/sp/search?query=%s"
        ),
        Engine(
            id = "qwant", name = "Qwant",
            whoSees = "Qwant sees your search and IP address",
            indexNote = "Mixed index — part its own, part syndicated from another engine",
            homeUrl = "https://www.qwant.com/",
            getTemplate = "https://www.qwant.com/?q=%s&t=web"
        ),
        Engine(
            id = "ecosia", name = "Ecosia",
            whoSees = "Ecosia sees your search and IP address",
            indexNote = "Syndicated index — results come from other engines' indexes",
            homeUrl = "https://www.ecosia.org/",
            getTemplate = "https://www.ecosia.org/search?q=%s"
        ),
        Engine(
            id = "marginalia", name = "Marginalia",
            whoSees = "Marginalia sees your search and IP address",
            indexNote = "Own small index — favours independent, text-heavy sites",
            homeUrl = "https://search.marginalia.nu/",
            getTemplate = "https://search.marginalia.nu/search?query=%s"
        ),
        Engine(
            id = "myweb", name = "My web",
            whoSees = "Nobody — searches only your bookmarks and history on this device",
            indexNote = "On-device only — no web index at all",
            homeUrl = null,
            getTemplate = null
        ),
        Engine(
            id = "custom", name = "Custom",
            whoSees = "Whoever runs your custom address sees your search and IP address",
            indexNote = "Your own https template with %s where the search goes",
            homeUrl = null,
            getTemplate = null
        )
    )

    /** Bang-only targets: routable with !w / !gh, not picker engines. */
    val bangOnly: List<Engine> = listOf(
        Engine(
            id = "wikipedia", name = "Wikipedia",
            whoSees = "Wikipedia sees your search and IP address",
            indexNote = "Encyclopaedia search, not a web index",
            homeUrl = "https://en.wikipedia.org/",
            getTemplate = "https://en.wikipedia.org/w/index.php?search=%s"
        ),
        Engine(
            id = "github", name = "GitHub",
            whoSees = "GitHub sees your search and IP address",
            indexNote = "Code and repository search, not a web index",
            homeUrl = "https://github.com/",
            getTemplate = "https://github.com/search?q=%s"
        )
    )

    /** Bang word (without !) to engine id. Unknown bangs stay in the query. */
    val bangs: Map<String, String> = mapOf(
        "ddg" to "duckduckgo",
        "mojeek" to "mojeek",
        "brave" to "brave",
        "sp" to "startpage",
        "qwant" to "qwant",
        "ecosia" to "ecosia",
        "marg" to "marginalia",
        "my" to "myweb",
        "w" to "wikipedia",
        "gh" to "github"
    )

    fun byId(id: String): Engine? =
        all.firstOrNull { it.id == id } ?: bangOnly.firstOrNull { it.id == id }

    /** Display name, honouring the user's custom engine name. */
    fun displayName(id: String, settings: SearchSettings): String {
        if (id == "custom" && settings.customName.isNotBlank()) return settings.customName
        return byId(id)?.name ?: byId(DEFAULT_ID)!!.name
    }
}

/** What the browser should do with one address-bar entry. */
sealed class SearchAction {
    object Empty : SearchAction()
    data class Navigate(val url: String) : SearchAction()
    data class Post(val url: String, val body: String) : SearchAction()
    data class MyWeb(val query: String) : SearchAction()
}

data class ResolvedSearch(
    val action: SearchAction,
    val engineId: String?,
    val query: String
)

object Search {

    sealed class Classified {
        object Empty : Classified()
        data class Url(val url: String) : Classified()
        data class Query(val text: String) : Classified()
        data class Bang(val engineId: String, val rest: String) : Classified()
    }

    private val bangRegex = Regex("""^!([A-Za-z]+)(?:\s+(.*))?$""", RegexOption.DOT_MATCHES_ALL)

    /**
     * Address-bar classification, identical on Android and iOS:
     * known bang first, then a real web address, otherwise a search.
     * Non-web schemes (javascript:, file:, data:, …) are searched, never
     * navigated to. A single word with no dot is a search, not a host.
     */
    fun classify(input: String): Classified {
        val text = input.trim()
        if (text.isEmpty()) return Classified.Empty

        bangRegex.matchEntire(text)?.let { match ->
            val engineId = SearchEngines.bangs[match.groupValues[1].lowercase()]
            if (engineId != null) {
                return Classified.Bang(engineId, (match.groupValues[2]).trim())
            }
            return Classified.Query(text) // unknown bang: search it as typed
        }

        if (text.any { it.isWhitespace() }) return Classified.Query(text)

        val schemeEnd = text.indexOf("://")
        if (schemeEnd > 0) {
            val scheme = text.substring(0, schemeEnd).lowercase()
            if (scheme != "http" && scheme != "https") return Classified.Query(text)
            val authority = text.substring(schemeEnd + 3)
                .takeWhile { it != '/' && it != '?' && it != '#' }
            return if (isValidAuthority(authority)) Classified.Url(text)
            else Classified.Query(text)
        }
        // "javascript:…" / "mailto:…" style schemes have no //; a colon that
        // is not a numeric port makes this a search via isValidAuthority.
        return if (isValidAuthority(authorityOf(text))) Classified.Url("https://$text")
        else Classified.Query(text)
    }

    private fun authorityOf(text: String): String =
        text.takeWhile { it != '/' && it != '?' && it != '#' }

    /** host[:port], [ipv6][:port], localhost, IPv4 or a dotted domain. */
    fun isValidAuthority(authority: String): Boolean {
        if (authority.isEmpty() || authority.contains('@')) return false
        if (authority.startsWith("[")) {
            val close = authority.indexOf(']')
            if (close < 0) return false
            val inside = authority.substring(1, close)
            if (!inside.contains(':') ||
                inside.any { !(it.isDigit() || it in 'a'..'f' || it in 'A'..'F' ||
                    it == ':' || it == '.') }) return false
            val rest = authority.substring(close + 1)
            return rest.isEmpty() || (rest.startsWith(":") && isValidPort(rest.drop(1)))
        }
        val colon = authority.lastIndexOf(':')
        val host: String
        if (colon >= 0) {
            if (authority.indexOf(':') != colon) return false
            if (!isValidPort(authority.substring(colon + 1))) return false
            host = authority.substring(0, colon)
        } else {
            host = authority
        }
        return isValidHost(host)
    }

    private fun isValidPort(port: String): Boolean {
        if (port.isEmpty() || port.length > 5 || port.any { !it.isDigit() }) return false
        val value = port.toInt()
        return value in 1..65535
    }

    fun isValidHost(host: String): Boolean {
        val h = host.lowercase().removeSuffix(".")
        if (h.isEmpty() || h.length > 253) return false
        if (h == "localhost") return true
        val labels = h.split(".")
        if (labels.size < 2) return false
        if (labels.all { it.isNotEmpty() && it.all { c -> c.isDigit() } }) {
            // All-numeric: only a real IPv4 address is a host ("3.14" is not).
            return labels.size == 4 && labels.all { it.length <= 3 && it.toInt() <= 255 }
        }
        for (label in labels) {
            if (label.isEmpty() || label.length > 63) return false
            if (label.first() == '-' || label.last() == '-') return false
            if (label.any { !(it.isLetterOrDigit() || it == '-') }) return false
        }
        val tld = labels.last()
        return tld.length >= 2 &&
            (tld.all { it.isLetter() } || tld.startsWith("xn--"))
    }

    /** Full resolution: bang beats picker, private tabs use their engine. */
    fun resolve(input: String, settings: SearchSettings, isPrivate: Boolean): ResolvedSearch {
        val clean = settings.sanitized()
        return when (val classified = classify(input)) {
            is Classified.Empty -> ResolvedSearch(SearchAction.Empty, null, "")
            is Classified.Url -> ResolvedSearch(SearchAction.Navigate(classified.url), null, "")
            is Classified.Bang -> ResolvedSearch(
                buildRequest(classified.engineId, classified.rest, clean),
                classified.engineId, classified.rest)
            is Classified.Query -> {
                val engineId = clean.engineIdFor(isPrivate)
                ResolvedSearch(buildRequest(engineId, classified.text, clean),
                    engineId, classified.text)
            }
        }
    }

    /**
     * Build the request for one engine. An empty query opens the engine's
     * home page (a bare bang). A custom engine with an invalid template
     * falls back to the default engine rather than navigating somewhere
     * unvalidated.
     */
    fun buildRequest(engineId: String, query: String, settings: SearchSettings): SearchAction {
        val clean = settings.sanitized()
        if (engineId == "myweb") return SearchAction.MyWeb(query)
        if (engineId == "custom") {
            if (validateCustomTemplate(clean.customTemplate) != null) {
                return buildRequest(SearchEngines.DEFAULT_ID, query, clean)
            }
            if (query.isEmpty()) {
                val authority = authorityOf(clean.customTemplate.removePrefix("https://"))
                return SearchAction.Navigate("https://$authority/")
            }
            return SearchAction.Navigate(
                clean.customTemplate.replace("%s", encodeComponent(query, form = false)))
        }
        val engine = SearchEngines.byId(engineId)
            ?: return buildRequest(SearchEngines.DEFAULT_ID, query, clean)
        if (query.isEmpty()) {
            return SearchAction.Navigate(engine.homeUrl ?: "https://duckduckgo.com/")
        }
        if (engine.postUrl != null && engine.postField != null) {
            return SearchAction.Post(
                engine.postUrl,
                engine.postField + "=" + encodeComponent(query, form = true))
        }
        val template = engine.getTemplate
            ?: return buildRequest(SearchEngines.DEFAULT_ID, query, clean)
        return SearchAction.Navigate(template.replace("%s", encodeComponent(query, form = false)))
    }

    /**
     * Custom template rules: https only, a real host, %s in the path or
     * query (never in the host), no spaces, no stray %. Returns an error
     * message for the settings UI, or null when valid.
     */
    fun validateCustomTemplate(template: String): String? {
        val t = template.trim()
        if (t.isEmpty()) return "Enter an https address with %s where the search goes"
        if (t.length > 2048) return "That address is too long"
        if (t.any { it.isWhitespace() }) return "The address cannot contain spaces"
        if (!t.startsWith("https://")) return "The address must start with https://"
        if (!t.contains("%s")) return "Put %s where the search words should go"
        val rest = t.removePrefix("https://")
        val authority = authorityOf(rest)
        if (!isValidAuthority(authority)) return "That does not look like a real site address"
        if (authority.contains("%s")) return "%s cannot be in the site name"
        var i = 0
        while (i < t.length) {
            if (t[i] == '%') {
                val ok = (i + 1 < t.length && t[i + 1] == 's') ||
                    (i + 2 < t.length && isHex(t[i + 1]) && isHex(t[i + 2]))
                if (!ok) return "Only %s (and normal %XX codes) can follow a % sign"
                i += 2
            }
            i++
        }
        return null
    }

    private fun isHex(c: Char): Boolean =
        c.isDigit() || c in 'a'..'f' || c in 'A'..'F'

    /**
     * Percent-encoding, identical on both platforms: unreserved characters
     * pass through, everything else is UTF-8 %XX. Form mode (POST body)
     * writes a space as +, URL mode as %20.
     */
    fun encodeComponent(text: String, form: Boolean): String {
        val out = StringBuilder()
        for (byte in text.toByteArray(Charsets.UTF_8)) {
            val c = byte.toInt() and 0xFF
            val ch = c.toChar()
            when {
                ch in 'A'..'Z' || ch in 'a'..'z' || ch in '0'..'9' ||
                    ch == '-' || ch == '.' || ch == '_' || ch == '~' -> out.append(ch)
                ch == ' ' && form -> out.append('+')
                else -> out.append('%').append("%02X".format(c))
            }
        }
        return out.toString()
    }

    // ---------------- Suggestions (opt-in, never private) ----------------

    /**
     * Suggestions send what you type to the engine, so they need the
     * opt-in toggle, a non-private tab, and an engine that offers them.
     */
    fun shouldFetchSuggestions(settings: SearchSettings, isPrivate: Boolean): Boolean {
        if (isPrivate || !settings.suggestionsOn) return false
        val engine = SearchEngines.byId(settings.sanitized().engineIdFor(false))
        return engine?.suggestTemplate != null
    }

    fun suggestionsUrl(settings: SearchSettings, query: String): String? {
        val engine = SearchEngines.byId(settings.sanitized().engineIdFor(false))
        val template = engine?.suggestTemplate ?: return null
        return template.replace("%s", encodeComponent(query, form = false))
    }

    /**
     * Parse the common suggestion reply shape: ["query", ["one", "two"]].
     * Anything else yields no suggestions rather than guessing.
     */
    fun parseSuggestions(json: String): List<String> {
        val scanner = JsonScanner(json)
        scanner.skipWhitespace()
        if (!scanner.consume('[')) return emptyList()
        scanner.skipWhitespace()
        scanner.readString() ?: return emptyList()
        scanner.skipWhitespace()
        if (!scanner.consume(',')) return emptyList()
        scanner.skipWhitespace()
        if (!scanner.consume('[')) return emptyList()
        val out = mutableListOf<String>()
        while (true) {
            scanner.skipWhitespace()
            if (scanner.consume(']')) break
            val item = scanner.readString() ?: return emptyList()
            if (item.isNotBlank()) out.add(item)
            scanner.skipWhitespace()
            if (scanner.consume(',')) continue
            if (scanner.consume(']')) break
            return emptyList()
        }
        return out.take(6)
    }

    private class JsonScanner(private val text: String) {
        private var pos = 0
        fun skipWhitespace() { while (pos < text.length && text[pos].isWhitespace()) pos++ }
        fun consume(c: Char): Boolean {
            if (pos < text.length && text[pos] == c) { pos++; return true }
            return false
        }
        fun readString(): String? {
            if (pos >= text.length || text[pos] != '"') return null
            pos++
            val out = StringBuilder()
            while (pos < text.length) {
                val c = text[pos++]
                when {
                    c == '"' -> return out.toString()
                    c == '\\' -> {
                        if (pos >= text.length) return null
                        when (val e = text[pos++]) {
                            '"' -> out.append('"')
                            '\\' -> out.append('\\')
                            '/' -> out.append('/')
                            'b' -> out.append('\b')
                            'f' -> out.append('\u000C')
                            'n' -> out.append('\n')
                            'r' -> out.append('\r')
                            't' -> out.append('\t')
                            'u' -> {
                                if (pos + 4 > text.length) return null
                                val hex = text.substring(pos, pos + 4)
                                val code = hex.toIntOrNull(16) ?: return null
                                out.append(code.toChar())
                                pos += 4
                            }
                            else -> return null
                        }
                    }
                    else -> out.append(c)
                }
            }
            return null
        }
    }

    // ---------------- My web (on-device results page) ----------------

    data class MyWebHit(val title: String, val url: String, val source: String)

    fun escapeHtml(text: String): String = text
        .replace("&", "&amp;").replace("<", "&lt;").replace(">", "&gt;")
        .replace("\"", "&quot;").replace("'", "&#39;")

    /**
     * Local results page for My web. Only http/https hits are linked, all
     * text is escaped, and the page itself loads nothing from the network.
     */
    fun myWebHtml(query: String, hits: List<MyWebHit>, dark: Boolean): String {
        val bg = if (dark) "#0D1117" else "#F3F4F6"
        val panel = if (dark) "#121826" else "#FFFFFF"
        val text = if (dark) "#F3F4F6" else "#0D1117"
        val muted = if (dark) "#9AA7BD" else "#5B6474"
        val accent = if (dark) "#A78BFA" else "#7C3AED"
        val safeHits = hits.filter {
            it.url.startsWith("https://") || it.url.startsWith("http://")
        }
        val rows = if (safeHits.isEmpty()) {
            "<p class=\"muted\">Nothing in your bookmarks or history matches. " +
                "My web only searches this device — pick another engine to search the web.</p>"
        } else {
            safeHits.joinToString("") { hit ->
                val mark = if (hit.source == "bookmark") "★" else "◷"
                "<a class=\"hit\" href=\"" + escapeHtml(hit.url) + "\">" +
                    "<span class=\"mark\">" + mark + "</span>" +
                    "<span><span class=\"title\">" + escapeHtml(hit.title) + "</span>" +
                    "<span class=\"url\">" + escapeHtml(hit.url) + "</span></span></a>"
            }
        }
        val heading = if (query.isBlank()) "My web" else "My web: " + escapeHtml(query)
        return "<!DOCTYPE html><html><head><meta charset=\"utf-8\">" +
            "<meta name=\"viewport\" content=\"width=device-width, initial-scale=1\">" +
            "<title>" + heading + "</title><style>" +
            "body{background:" + bg + ";color:" + text + ";" +
            "font-family:-apple-system,Roboto,sans-serif;margin:0;padding:20px}" +
            "h1{font-size:20px;margin:0 0 4px}.muted{color:" + muted + "}" +
            ".note{color:" + muted + ";font-size:13px;margin:0 0 16px}" +
            ".hit{display:flex;gap:10px;background:" + panel + ";" +
            "border-radius:14px;padding:12px 14px;margin:0 0 8px;" +
            "text-decoration:none;color:" + text + "}" +
            ".mark{color:" + accent + "}.title{display:block;font-size:15px}" +
            ".url{display:block;color:" + muted + ";font-size:12px;" +
            "overflow:hidden;text-overflow:ellipsis;white-space:nowrap}" +
            "</style></head><body><h1>" + heading + "</h1>" +
            "<p class=\"note\">Bookmarks and history on this device only. " +
            "Nothing was sent anywhere.</p>" + rows + "</body></html>"
    }
}
