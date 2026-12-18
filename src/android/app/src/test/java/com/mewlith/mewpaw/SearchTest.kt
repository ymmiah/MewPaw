package com.mewlith.mewpaw

import org.junit.Assert.*
import org.junit.Test

/** Mirrors src/ios/MewPawTests/SearchTests.swift case for case. */
class SearchTest {

    @Test fun engineCatalogueAndDefaults() {
        assertEquals(
            listOf("duckduckgo", "mojeek", "brave", "startpage", "qwant",
                "ecosia", "marginalia", "myweb", "custom"),
            SearchEngines.all.map { it.id })
        val defaults = SearchSettings()
        assertEquals("duckduckgo", defaults.defaultEngineId)
        assertEquals("mojeek", defaults.privateEngineId)
        assertFalse(defaults.suggestionsOn)
        assertTrue(defaults.myWebFirst)
        // Every engine is honestly labelled.
        for (engine in SearchEngines.all) {
            assertTrue(engine.whoSees.isNotBlank())
            assertTrue(engine.indexNote.isNotBlank())
            assertTrue(engine.methodNote.isNotBlank())
        }
        assertTrue(SearchEngines.byId("duckduckgo")!!.indexNote.contains("Syndicated"))
        assertTrue(SearchEngines.byId("mojeek")!!.indexNote.contains("Own index"))
        assertTrue(SearchEngines.byId("brave")!!.indexNote.contains("Own index"))
        assertTrue(SearchEngines.byId("startpage")!!.indexNote.contains("Proxied"))
        assertTrue(SearchEngines.byId("marginalia")!!.indexNote.contains("small"))
    }

    @Test fun duckDuckGoPostsAndOthersGet() {
        val settings = SearchSettings()
        assertEquals(
            SearchAction.Post("https://html.duckduckgo.com/html/", "q=cats+%26+dogs"),
            Search.buildRequest("duckduckgo", "cats & dogs", settings))
        assertEquals(
            SearchAction.Navigate("https://www.mojeek.com/search?q=cats%20%26%20dogs"),
            Search.buildRequest("mojeek", "cats & dogs", settings))
        assertEquals(
            SearchAction.Navigate("https://search.brave.com/search?q=cats"),
            Search.buildRequest("brave", "cats", settings))
        assertEquals(
            SearchAction.Navigate("https://www.startpage.com/sp/search?query=cats"),
            Search.buildRequest("startpage", "cats", settings))
        assertEquals(
            SearchAction.Navigate("https://www.qwant.com/?q=cats&t=web"),
            Search.buildRequest("qwant", "cats", settings))
        assertEquals(
            SearchAction.Navigate("https://www.ecosia.org/search?q=cats"),
            Search.buildRequest("ecosia", "cats", settings))
        assertEquals(
            SearchAction.Navigate("https://search.marginalia.nu/search?query=cats"),
            Search.buildRequest("marginalia", "cats", settings))
        assertEquals(SearchAction.MyWeb("cats"),
            Search.buildRequest("myweb", "cats", settings))
    }

    @Test fun privateTabsUsePrivateEngine() {
        val settings = SearchSettings()
        val normal = Search.resolve("cats", settings, isPrivate = false)
        assertEquals("duckduckgo", normal.engineId)
        assertTrue(normal.action is SearchAction.Post)
        val private = Search.resolve("cats", settings, isPrivate = true)
        assertEquals("mojeek", private.engineId)
        assertEquals(
            SearchAction.Navigate("https://www.mojeek.com/search?q=cats"),
            private.action)
    }

    @Test fun bangsStripAndRoute() {
        val settings = SearchSettings()
        val cases = mapOf(
            "!ddg cats" to "duckduckgo",
            "!mojeek cats" to "mojeek",
            "!brave cats" to "brave",
            "!sp cats" to "startpage",
            "!qwant cats" to "qwant",
            "!ecosia cats" to "ecosia",
            "!marg cats" to "marginalia",
            "!my cats" to "myweb",
            "!w cats" to "wikipedia",
            "!gh cats" to "github"
        )
        for ((input, engineId) in cases) {
            val resolved = Search.resolve(input, settings, isPrivate = false)
            assertEquals(input, engineId, resolved.engineId)
            assertEquals(input, "cats", resolved.query)
        }
        // Bangs are case-insensitive and beat the private-tab engine.
        assertEquals("brave",
            Search.resolve("!BRAVE cats", settings, isPrivate = true).engineId)
        assertEquals(
            SearchAction.Navigate("https://en.wikipedia.org/w/index.php?search=cats"),
            Search.resolve("!w cats", settings, isPrivate = false).action)
        assertEquals(
            SearchAction.Navigate("https://github.com/search?q=cats"),
            Search.resolve("!gh cats", settings, isPrivate = false).action)
        assertEquals(SearchAction.MyWeb("cats"),
            Search.resolve("!my cats", settings, isPrivate = true).action)
        // A bare bang opens the engine home page.
        assertEquals(
            SearchAction.Navigate("https://www.mojeek.com/"),
            Search.resolve("!mojeek", settings, isPrivate = false).action)
    }

    @Test fun unknownBangIsSearchedAsTyped() {
        val resolved = Search.resolve("!nope cats", SearchSettings(), isPrivate = false)
        assertEquals("duckduckgo", resolved.engineId)
        assertEquals("!nope cats", resolved.query)
        assertEquals(
            SearchAction.Post("https://html.duckduckgo.com/html/", "q=%21nope+cats"),
            resolved.action)
    }

    @Test fun classifyUrlVersusSearch() {
        fun url(input: String) = (Search.classify(input) as Search.Classified.Url).url
        fun query(input: String) = (Search.classify(input) as Search.Classified.Query).text
        assertEquals("https://example.com/page?x=1", url("https://example.com/page?x=1"))
        assertEquals("http://example.com", url("http://example.com"))
        assertEquals("https://example.com", url("example.com"))
        assertEquals("https://sub.example.co.uk/a", url("sub.example.co.uk/a"))
        assertEquals("https://example.com:8443/a", url("example.com:8443/a"))
        assertEquals("https://localhost:3000/dev", url("localhost:3000/dev"))
        assertEquals("https://192.168.1.1:8080/admin", url("192.168.1.1:8080/admin"))
        assertEquals("https://[::1]:8080/", url("[::1]:8080/"))
        assertEquals("https://example.com.", url("example.com."))

        assertEquals("cats and dogs", query("cats and dogs"))
        assertEquals("wikipedia", query("wikipedia"))
        assertEquals("3.14", query("3.14"))
        assertEquals("example.c", query("example.c"))
        assertEquals("example.com:99999", query("example.com:99999"))
        assertEquals("person@example.com", query("person@example.com"))
        assertEquals("javascript:alert(1)", query("javascript:alert(1)"))
        assertEquals("file:///etc/passwd", query("file:///etc/passwd"))
        assertEquals("data:text/html,hi", query("data:text/html,hi"))
        assertEquals("ftp://example.com/file", query("ftp://example.com/file"))
        assertEquals("https://", query("https://"))
        assertTrue(Search.classify("   ") is Search.Classified.Empty)
        // A typed address navigates even in a private tab.
        assertEquals(SearchAction.Navigate("https://example.com"),
            Search.resolve("example.com", SearchSettings(), isPrivate = true).action)
    }

    @Test fun customTemplateValidation() {
        assertNull(Search.validateCustomTemplate("https://example.com/search?q=%s"))
        assertNull(Search.validateCustomTemplate("https://example.com/%s/results"))
        assertNull(Search.validateCustomTemplate("https://search.example.co.uk/?q=%s&lang=en%20GB"))
        assertNotNull(Search.validateCustomTemplate(""))
        assertNotNull(Search.validateCustomTemplate("http://example.com/?q=%s"))
        assertNotNull(Search.validateCustomTemplate("https://example.com/search"))
        assertNotNull(Search.validateCustomTemplate("https://%s.example.com/"))
        assertNotNull(Search.validateCustomTemplate("https://example.com/?q=%x"))
        assertNotNull(Search.validateCustomTemplate("https://example.com/?q=%s cats"))
        assertNotNull(Search.validateCustomTemplate("javascript:alert(%s)"))
        assertNotNull(Search.validateCustomTemplate("https://nodot/?q=%s"))
    }

    @Test fun customEngineBuildAndFallback() {
        val good = SearchSettings(
            defaultEngineId = "custom", customName = "Mine",
            customTemplate = "https://example.com/find?q=%s")
        assertEquals("Mine", SearchEngines.displayName("custom", good))
        assertEquals(
            SearchAction.Navigate("https://example.com/find?q=cats%20dogs"),
            Search.resolve("cats dogs", good, isPrivate = false).action)
        // Invalid template: fall back to DuckDuckGo, never navigate raw.
        val bad = SearchSettings(
            defaultEngineId = "custom",
            customTemplate = "http://example.com/?q=%s")
        assertEquals(
            SearchAction.Post("https://html.duckduckgo.com/html/", "q=cats"),
            Search.resolve("cats", bad, isPrivate = false).action)
    }

    @Test fun settingsSanitising() {
        val cleaned = SearchSettings(
            defaultEngineId = "nope", privateEngineId = "alsono",
            customName = "  Mine  ").sanitized()
        assertEquals("duckduckgo", cleaned.defaultEngineId)
        assertEquals("mojeek", cleaned.privateEngineId)
        assertEquals("Mine", cleaned.customName)
    }

    @Test fun suggestionsOptInAndNeverPrivate() {
        val off = SearchSettings()
        assertFalse(Search.shouldFetchSuggestions(off, isPrivate = false))
        val on = SearchSettings(suggestionsOn = true)
        assertTrue(Search.shouldFetchSuggestions(on, isPrivate = false))
        assertFalse(Search.shouldFetchSuggestions(on, isPrivate = true))
        // Engines without a suggestion endpoint send nothing.
        val mojeek = SearchSettings(suggestionsOn = true, defaultEngineId = "mojeek")
        assertFalse(Search.shouldFetchSuggestions(mojeek, isPrivate = false))
        assertNull(Search.suggestionsUrl(mojeek, "cats"))
        assertEquals("https://duckduckgo.com/ac/?q=cats%20dogs&type=list",
            Search.suggestionsUrl(on, "cats dogs"))
    }

    @Test fun parseSuggestions() {
        assertEquals(listOf("cats", "cats dogs"),
            Search.parseSuggestions("""["cats",["cats","cats dogs"]]"""))
        assertEquals(listOf("a \"quoted\" one"),
            Search.parseSuggestions("""["a",["a \"quoted\" one"]]"""))
        assertEquals(emptyList<String>(), Search.parseSuggestions("not json"))
        assertEquals(emptyList<String>(), Search.parseSuggestions("""{"a":1}"""))
        assertEquals(emptyList<String>(), Search.parseSuggestions("""["cats",[]]"""))
    }

    @Test fun encoding() {
        assertEquals("cats%20%26%20dogs", Search.encodeComponent("cats & dogs", form = false))
        assertEquals("cats+%26+dogs", Search.encodeComponent("cats & dogs", form = true))
        assertEquals("caf%C3%A9", Search.encodeComponent("café", form = false))
        assertEquals("a-b.c_d~e", Search.encodeComponent("a-b.c_d~e", form = false))
    }

    @Test fun myWebHtmlEscapesAndFilters() {
        val html = Search.myWebHtml(
            "<cats>",
            listOf(
                Search.MyWebHit("<b>Title</b>", "https://example.com/?a=1&b=2", "bookmark"),
                Search.MyWebHit("Evil", "javascript:alert(1)", "history")
            ),
            dark = true)
        assertTrue(html.contains("&lt;cats&gt;"))
        assertTrue(html.contains("&lt;b&gt;Title&lt;/b&gt;"))
        assertTrue(html.contains("https://example.com/?a=1&amp;b=2"))
        assertFalse(html.contains("javascript:"))
        assertTrue(html.contains("Nothing was sent anywhere"))
        val empty = Search.myWebHtml("zzz", emptyList(), dark = false)
        assertTrue(empty.contains("Nothing in your bookmarks or history matches"))
    }
}
