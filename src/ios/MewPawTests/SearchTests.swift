import XCTest
@testable import MewPaw

/// Mirrors the Android SearchTest.kt case for case.
final class SearchTests: XCTestCase {

    func testEngineCatalogueAndDefaults() {
        XCTAssertEqual(
            ["duckduckgo", "mojeek", "brave", "startpage", "qwant",
             "ecosia", "marginalia", "myweb", "custom"],
            SearchEngines.all.map { $0.id })
        let defaults = SearchSettings()
        XCTAssertEqual("duckduckgo", defaults.defaultEngineID)
        XCTAssertEqual("mojeek", defaults.privateEngineID)
        XCTAssertFalse(defaults.suggestionsOn)
        XCTAssertTrue(defaults.myWebFirst)
        for engine in SearchEngines.all {
            XCTAssertFalse(engine.whoSees.isEmpty)
            XCTAssertFalse(engine.indexNote.isEmpty)
            XCTAssertFalse(engine.methodNote.isEmpty)
        }
        XCTAssertTrue(SearchEngines.byID("duckduckgo")!.indexNote.contains("Syndicated"))
        XCTAssertTrue(SearchEngines.byID("mojeek")!.indexNote.contains("Own index"))
        XCTAssertTrue(SearchEngines.byID("brave")!.indexNote.contains("Own index"))
        XCTAssertTrue(SearchEngines.byID("startpage")!.indexNote.contains("Proxied"))
        XCTAssertTrue(SearchEngines.byID("marginalia")!.indexNote.contains("small"))
    }

    func testDuckDuckGoPostsAndOthersGet() {
        let settings = SearchSettings()
        XCTAssertEqual(
            .post(url: "https://html.duckduckgo.com/html/", body: "q=cats+%26+dogs"),
            Search.buildRequest(engineID: "duckduckgo", query: "cats & dogs",
                                settings: settings))
        XCTAssertEqual(
            .navigate("https://www.mojeek.com/search?q=cats%20%26%20dogs"),
            Search.buildRequest(engineID: "mojeek", query: "cats & dogs",
                                settings: settings))
        XCTAssertEqual(
            .navigate("https://search.brave.com/search?q=cats"),
            Search.buildRequest(engineID: "brave", query: "cats", settings: settings))
        XCTAssertEqual(
            .navigate("https://www.startpage.com/sp/search?query=cats"),
            Search.buildRequest(engineID: "startpage", query: "cats", settings: settings))
        XCTAssertEqual(
            .navigate("https://www.qwant.com/?q=cats&t=web"),
            Search.buildRequest(engineID: "qwant", query: "cats", settings: settings))
        XCTAssertEqual(
            .navigate("https://www.ecosia.org/search?q=cats"),
            Search.buildRequest(engineID: "ecosia", query: "cats", settings: settings))
        XCTAssertEqual(
            .navigate("https://search.marginalia.nu/search?query=cats"),
            Search.buildRequest(engineID: "marginalia", query: "cats", settings: settings))
        XCTAssertEqual(.myWeb("cats"),
                       Search.buildRequest(engineID: "myweb", query: "cats",
                                           settings: settings))
    }

    func testPrivateTabsUsePrivateEngine() {
        let settings = SearchSettings()
        let normal = Search.resolve("cats", settings: settings, isPrivate: false)
        XCTAssertEqual("duckduckgo", normal.engineID)
        if case .post = normal.action {} else { XCTFail("expected POST") }
        let privateTab = Search.resolve("cats", settings: settings, isPrivate: true)
        XCTAssertEqual("mojeek", privateTab.engineID)
        XCTAssertEqual(.navigate("https://www.mojeek.com/search?q=cats"),
                       privateTab.action)
    }

    func testBangsStripAndRoute() {
        let settings = SearchSettings()
        let cases: [(String, String)] = [
            ("!ddg cats", "duckduckgo"),
            ("!mojeek cats", "mojeek"),
            ("!brave cats", "brave"),
            ("!sp cats", "startpage"),
            ("!qwant cats", "qwant"),
            ("!ecosia cats", "ecosia"),
            ("!marg cats", "marginalia"),
            ("!my cats", "myweb"),
            ("!w cats", "wikipedia"),
            ("!gh cats", "github")
        ]
        for (input, engineID) in cases {
            let resolved = Search.resolve(input, settings: settings, isPrivate: false)
            XCTAssertEqual(engineID, resolved.engineID, input)
            XCTAssertEqual("cats", resolved.query, input)
        }
        XCTAssertEqual("brave", Search.resolve("!BRAVE cats", settings: settings,
                                               isPrivate: true).engineID)
        XCTAssertEqual(
            .navigate("https://en.wikipedia.org/w/index.php?search=cats"),
            Search.resolve("!w cats", settings: settings, isPrivate: false).action)
        XCTAssertEqual(
            .navigate("https://github.com/search?q=cats"),
            Search.resolve("!gh cats", settings: settings, isPrivate: false).action)
        XCTAssertEqual(.myWeb("cats"),
                       Search.resolve("!my cats", settings: settings,
                                      isPrivate: true).action)
        XCTAssertEqual(
            .navigate("https://www.mojeek.com/"),
            Search.resolve("!mojeek", settings: settings, isPrivate: false).action)
    }

    func testUnknownBangIsSearchedAsTyped() {
        let resolved = Search.resolve("!nope cats", settings: SearchSettings(),
                                      isPrivate: false)
        XCTAssertEqual("duckduckgo", resolved.engineID)
        XCTAssertEqual("!nope cats", resolved.query)
        XCTAssertEqual(
            .post(url: "https://html.duckduckgo.com/html/", body: "q=%21nope+cats"),
            resolved.action)
    }

    func testClassifyURLVersusSearch() {
        func url(_ input: String) -> String? {
            if case .url(let value) = Search.classify(input) { return value }
            return nil
        }
        func query(_ input: String) -> String? {
            if case .query(let value) = Search.classify(input) { return value }
            return nil
        }
        XCTAssertEqual("https://example.com/page?x=1", url("https://example.com/page?x=1"))
        XCTAssertEqual("http://example.com", url("http://example.com"))
        XCTAssertEqual("https://example.com", url("example.com"))
        XCTAssertEqual("https://sub.example.co.uk/a", url("sub.example.co.uk/a"))
        XCTAssertEqual("https://example.com:8443/a", url("example.com:8443/a"))
        XCTAssertEqual("https://localhost:3000/dev", url("localhost:3000/dev"))
        XCTAssertEqual("https://192.168.1.1:8080/admin", url("192.168.1.1:8080/admin"))
        XCTAssertEqual("https://[::1]:8080/", url("[::1]:8080/"))
        XCTAssertEqual("https://example.com.", url("example.com."))

        XCTAssertEqual("cats and dogs", query("cats and dogs"))
        XCTAssertEqual("wikipedia", query("wikipedia"))
        XCTAssertEqual("3.14", query("3.14"))
        XCTAssertEqual("example.c", query("example.c"))
        XCTAssertEqual("example.com:99999", query("example.com:99999"))
        XCTAssertEqual("person@example.com", query("person@example.com"))
        XCTAssertEqual("javascript:alert(1)", query("javascript:alert(1)"))
        XCTAssertEqual("file:///etc/passwd", query("file:///etc/passwd"))
        XCTAssertEqual("data:text/html,hi", query("data:text/html,hi"))
        XCTAssertEqual("ftp://example.com/file", query("ftp://example.com/file"))
        XCTAssertEqual("https://", query("https://"))
        XCTAssertEqual(.empty, Search.classify("   "))
        XCTAssertEqual(.navigate("https://example.com"),
                       Search.resolve("example.com", settings: SearchSettings(),
                                      isPrivate: true).action)
    }

    func testCustomTemplateValidation() {
        XCTAssertNil(Search.validateCustomTemplate("https://example.com/search?q=%s"))
        XCTAssertNil(Search.validateCustomTemplate("https://example.com/%s/results"))
        XCTAssertNil(Search.validateCustomTemplate(
            "https://search.example.co.uk/?q=%s&lang=en%20GB"))
        XCTAssertNotNil(Search.validateCustomTemplate(""))
        XCTAssertNotNil(Search.validateCustomTemplate("http://example.com/?q=%s"))
        XCTAssertNotNil(Search.validateCustomTemplate("https://example.com/search"))
        XCTAssertNotNil(Search.validateCustomTemplate("https://%s.example.com/"))
        XCTAssertNotNil(Search.validateCustomTemplate("https://example.com/?q=%x"))
        XCTAssertNotNil(Search.validateCustomTemplate("https://example.com/?q=%s cats"))
        XCTAssertNotNil(Search.validateCustomTemplate("javascript:alert(%s)"))
        XCTAssertNotNil(Search.validateCustomTemplate("https://nodot/?q=%s"))
    }

    func testCustomEngineBuildAndFallback() {
        var good = SearchSettings()
        good.defaultEngineID = "custom"
        good.customName = "Mine"
        good.customTemplate = "https://example.com/find?q=%s"
        XCTAssertEqual("Mine", SearchEngines.displayName(id: "custom", settings: good))
        XCTAssertEqual(.navigate("https://example.com/find?q=cats%20dogs"),
                       Search.resolve("cats dogs", settings: good,
                                      isPrivate: false).action)
        var bad = SearchSettings()
        bad.defaultEngineID = "custom"
        bad.customTemplate = "http://example.com/?q=%s"
        XCTAssertEqual(
            .post(url: "https://html.duckduckgo.com/html/", body: "q=cats"),
            Search.resolve("cats", settings: bad, isPrivate: false).action)
    }

    func testSettingsSanitisingAndPersistence() {
        var settings = SearchSettings()
        settings.defaultEngineID = "nope"
        settings.privateEngineID = "alsono"
        settings.customName = "  Mine  "
        let cleaned = settings.sanitized
        XCTAssertEqual("duckduckgo", cleaned.defaultEngineID)
        XCTAssertEqual("mojeek", cleaned.privateEngineID)
        XCTAssertEqual("Mine", cleaned.customName)

        let suite = "mewpaw-search-tests"
        let defaults = UserDefaults(suiteName: suite)!
        defaults.removePersistentDomain(forName: suite)
        var saved = SearchSettings()
        saved.defaultEngineID = "brave"
        saved.privateEngineID = "myweb"
        saved.suggestionsOn = true
        saved.myWebFirst = false
        saved.customName = "Mine"
        saved.customTemplate = "https://example.com/?q=%s"
        saved.save(to: defaults)
        XCTAssertEqual(saved, SearchSettings.load(from: defaults))
        defaults.removePersistentDomain(forName: suite)
    }

    func testSuggestionsOptInAndNeverPrivate() {
        let off = SearchSettings()
        XCTAssertFalse(Search.shouldFetchSuggestions(settings: off, isPrivate: false))
        var on = SearchSettings()
        on.suggestionsOn = true
        XCTAssertTrue(Search.shouldFetchSuggestions(settings: on, isPrivate: false))
        XCTAssertFalse(Search.shouldFetchSuggestions(settings: on, isPrivate: true))
        var mojeek = SearchSettings()
        mojeek.suggestionsOn = true
        mojeek.defaultEngineID = "mojeek"
        XCTAssertFalse(Search.shouldFetchSuggestions(settings: mojeek, isPrivate: false))
        XCTAssertNil(Search.suggestionsURL(settings: mojeek, query: "cats"))
        XCTAssertEqual("https://duckduckgo.com/ac/?q=cats%20dogs&type=list",
                       Search.suggestionsURL(settings: on, query: "cats dogs"))
    }

    func testParseSuggestions() {
        XCTAssertEqual(["cats", "cats dogs"],
                       Search.parseSuggestions(#"["cats",["cats","cats dogs"]]"#))
        XCTAssertEqual(["a \"quoted\" one"],
                       Search.parseSuggestions(#"["a",["a \"quoted\" one"]]"#))
        XCTAssertEqual([], Search.parseSuggestions("not json"))
        XCTAssertEqual([], Search.parseSuggestions(#"{"a":1}"#))
        XCTAssertEqual([], Search.parseSuggestions(#"["cats",[]]"#))
    }

    func testEncoding() {
        XCTAssertEqual("cats%20%26%20dogs",
                       Search.encodeComponent("cats & dogs", form: false))
        XCTAssertEqual("cats+%26+dogs",
                       Search.encodeComponent("cats & dogs", form: true))
        XCTAssertEqual("caf%C3%A9", Search.encodeComponent("café", form: false))
        XCTAssertEqual("a-b.c_d~e", Search.encodeComponent("a-b.c_d~e", form: false))
    }

    func testMyWebHTMLEscapesAndFilters() {
        let html = Search.myWebHTML(
            query: "<cats>",
            hits: [
                Search.MyWebHit(title: "<b>Title</b>",
                                url: "https://example.com/?a=1&b=2", isBookmark: true),
                Search.MyWebHit(title: "Evil", url: "javascript:alert(1)",
                                isBookmark: false)
            ],
            dark: true)
        XCTAssertTrue(html.contains("&lt;cats&gt;"))
        XCTAssertTrue(html.contains("&lt;b&gt;Title&lt;/b&gt;"))
        XCTAssertTrue(html.contains("https://example.com/?a=1&amp;b=2"))
        XCTAssertFalse(html.contains("javascript:"))
        XCTAssertTrue(html.contains("Nothing was sent anywhere"))
        let empty = Search.myWebHTML(query: "zzz", hits: [], dark: false)
        XCTAssertTrue(empty.contains("Nothing in your bookmarks or history matches"))
    }
}
