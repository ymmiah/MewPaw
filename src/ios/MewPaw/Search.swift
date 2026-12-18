import Foundation
import SwiftUI

/// MewPaw private search picker: engines, bangs, address-bar
/// classification and search settings. Mirrors the Android Search.kt
/// exactly: same engine ids, same defaults, same classification rules.
///
/// Privacy rules baked in here:
/// - DuckDuckGo is queried by POST (terms stay out of the address bar,
///   history and server logs that only record URLs). Every other web
///   engine is GET, and the settings list labels that.
/// - Suggestions are OFF by default, opt-in only, and never fetched in a
///   private tab, whatever the toggle says.
/// - "My web" never leaves the device: it searches bookmarks/history only.
/// - Custom engines must be an https template containing %s.
struct SearchSettings: Equatable {
    var defaultEngineID: String = SearchEngines.defaultID
    var privateEngineID: String = SearchEngines.privateDefaultID
    var suggestionsOn: Bool = false
    var myWebFirst: Bool = true
    var customName: String = ""
    var customTemplate: String = ""

    /// Unknown ids fall back to the defaults; text fields are trimmed.
    var sanitized: SearchSettings {
        var copy = self
        if SearchEngines.byID(copy.defaultEngineID) == nil {
            copy.defaultEngineID = SearchEngines.defaultID
        }
        if SearchEngines.byID(copy.privateEngineID) == nil {
            copy.privateEngineID = SearchEngines.privateDefaultID
        }
        copy.customName = String(copy.customName
            .trimmingCharacters(in: .whitespacesAndNewlines).prefix(40))
        copy.customTemplate = String(copy.customTemplate
            .trimmingCharacters(in: .whitespacesAndNewlines).prefix(2048))
        return copy
    }

    func engineID(isPrivate: Bool) -> String {
        isPrivate ? privateEngineID : defaultEngineID
    }

    // UserDefaults keys (same names as Android SharedPreferences keys).
    private enum Keys {
        static let defaultEngine = "search.defaultEngine"
        static let privateEngine = "search.privateEngine"
        static let suggestions = "search.suggestionsOn"
        static let myWebFirst = "search.myWebFirst"
        static let customName = "search.customName"
        static let customTemplate = "search.customTemplate"
    }

    static func load(from defaults: UserDefaults = .standard) -> SearchSettings {
        var settings = SearchSettings()
        if let value = defaults.string(forKey: Keys.defaultEngine) {
            settings.defaultEngineID = value
        }
        if let value = defaults.string(forKey: Keys.privateEngine) {
            settings.privateEngineID = value
        }
        if defaults.object(forKey: Keys.suggestions) != nil {
            settings.suggestionsOn = defaults.bool(forKey: Keys.suggestions)
        }
        if defaults.object(forKey: Keys.myWebFirst) != nil {
            settings.myWebFirst = defaults.bool(forKey: Keys.myWebFirst)
        }
        settings.customName = defaults.string(forKey: Keys.customName) ?? ""
        settings.customTemplate = defaults.string(forKey: Keys.customTemplate) ?? ""
        return settings.sanitized
    }

    func save(to defaults: UserDefaults = .standard) {
        let clean = sanitized
        defaults.set(clean.defaultEngineID, forKey: Keys.defaultEngine)
        defaults.set(clean.privateEngineID, forKey: Keys.privateEngine)
        defaults.set(clean.suggestionsOn, forKey: Keys.suggestions)
        defaults.set(clean.myWebFirst, forKey: Keys.myWebFirst)
        defaults.set(clean.customName, forKey: Keys.customName)
        defaults.set(clean.customTemplate, forKey: Keys.customTemplate)
    }
}

enum SearchEngines {

    static let defaultID = "duckduckgo"
    static let privateDefaultID = "mojeek"

    /// One picker engine. `getTemplate` contains %s for the encoded query;
    /// DuckDuckGo instead uses `postURL` + `postField`. `suggestTemplate`
    /// is nil where the engine has no suggestion endpoint we can honestly
    /// use, so nothing is sent while typing for those engines.
    struct Engine: Identifiable, Equatable {
        let id: String
        let name: String
        let whoSees: String
        let indexNote: String
        let homeURL: String?
        let getTemplate: String?
        var postURL: String? = nil
        var postField: String? = nil
        var suggestTemplate: String? = nil

        var methodNote: String {
            if id == "myweb" {
                return "On this device only — nothing is sent anywhere"
            }
            if postURL != nil {
                return "POST — your terms stay out of the address bar and history"
            }
            return "GET — your terms appear in the address bar and history"
        }
    }

    /// Picker order. Ids are shared with Android and desktop; do not rename.
    static let all: [Engine] = [
        Engine(
            id: "duckduckgo", name: "DuckDuckGo",
            whoSees: "DuckDuckGo sees your search and IP address",
            indexNote: "Syndicated index — results come from other engines' indexes, not its own",
            homeURL: "https://duckduckgo.com/",
            getTemplate: nil,
            postURL: "https://html.duckduckgo.com/html/",
            postField: "q",
            suggestTemplate: "https://duckduckgo.com/ac/?q=%s&type=list"),
        Engine(
            id: "mojeek", name: "Mojeek",
            whoSees: "Mojeek sees your search and IP address",
            indexNote: "Own index — Mojeek crawls the web itself",
            homeURL: "https://www.mojeek.com/",
            getTemplate: "https://www.mojeek.com/search?q=%s"),
        Engine(
            id: "brave", name: "Brave Search",
            whoSees: "Brave sees your search and IP address",
            indexNote: "Own index — Brave crawls the web itself",
            homeURL: "https://search.brave.com/",
            getTemplate: "https://search.brave.com/search?q=%s",
            suggestTemplate: "https://search.brave.com/api/suggest?q=%s"),
        Engine(
            id: "startpage", name: "Startpage",
            whoSees: "Startpage sees your search and IP address",
            indexNote: "Proxied results — Startpage fetches another engine's results for you",
            homeURL: "https://www.startpage.com/",
            getTemplate: "https://www.startpage.com/sp/search?query=%s"),
        Engine(
            id: "qwant", name: "Qwant",
            whoSees: "Qwant sees your search and IP address",
            indexNote: "Mixed index — part its own, part syndicated from another engine",
            homeURL: "https://www.qwant.com/",
            getTemplate: "https://www.qwant.com/?q=%s&t=web"),
        Engine(
            id: "ecosia", name: "Ecosia",
            whoSees: "Ecosia sees your search and IP address",
            indexNote: "Syndicated index — results come from other engines' indexes",
            homeURL: "https://www.ecosia.org/",
            getTemplate: "https://www.ecosia.org/search?q=%s"),
        Engine(
            id: "marginalia", name: "Marginalia",
            whoSees: "Marginalia sees your search and IP address",
            indexNote: "Own small index — favours independent, text-heavy sites",
            homeURL: "https://search.marginalia.nu/",
            getTemplate: "https://search.marginalia.nu/search?query=%s"),
        Engine(
            id: "myweb", name: "My web",
            whoSees: "Nobody — searches only your bookmarks and history on this device",
            indexNote: "On-device only — no web index at all",
            homeURL: nil,
            getTemplate: nil),
        Engine(
            id: "custom", name: "Custom",
            whoSees: "Whoever runs your custom address sees your search and IP address",
            indexNote: "Your own https template with %s where the search goes",
            homeURL: nil,
            getTemplate: nil)
    ]

    /// Bang-only targets: routable with !w / !gh, not picker engines.
    static let bangOnly: [Engine] = [
        Engine(
            id: "wikipedia", name: "Wikipedia",
            whoSees: "Wikipedia sees your search and IP address",
            indexNote: "Encyclopaedia search, not a web index",
            homeURL: "https://en.wikipedia.org/",
            getTemplate: "https://en.wikipedia.org/w/index.php?search=%s"),
        Engine(
            id: "github", name: "GitHub",
            whoSees: "GitHub sees your search and IP address",
            indexNote: "Code and repository search, not a web index",
            homeURL: "https://github.com/",
            getTemplate: "https://github.com/search?q=%s")
    ]

    /// Bang word (without !) to engine id. Unknown bangs stay in the query.
    static let bangs: [String: String] = [
        "ddg": "duckduckgo",
        "mojeek": "mojeek",
        "brave": "brave",
        "sp": "startpage",
        "qwant": "qwant",
        "ecosia": "ecosia",
        "marg": "marginalia",
        "my": "myweb",
        "w": "wikipedia",
        "gh": "github"
    ]

    static func byID(_ id: String) -> Engine? {
        all.first(where: { $0.id == id }) ?? bangOnly.first(where: { $0.id == id })
    }

    /// Display name, honouring the user's custom engine name.
    static func displayName(id: String, settings: SearchSettings) -> String {
        if id == "custom", !settings.customName.isEmpty {
            return settings.customName
        }
        return byID(id)?.name ?? byID(defaultID)?.name ?? "DuckDuckGo"
    }
}

/// What the browser should do with one address-bar entry.
enum SearchAction: Equatable {
    case empty
    case navigate(String)
    case post(url: String, body: String)
    case myWeb(String)
}

struct ResolvedSearch: Equatable {
    let action: SearchAction
    let engineID: String?
    let query: String
}

enum Search {

    enum Classified: Equatable {
        case empty
        case url(String)
        case query(String)
        case bang(engineID: String, rest: String)
    }

    /// Address-bar classification, identical on Android and iOS:
    /// known bang first, then a real web address, otherwise a search.
    /// Non-web schemes (javascript:, file:, data:, …) are searched, never
    /// navigated to. A single word with no dot is a search, not a host.
    static func classify(_ input: String) -> Classified {
        let text = input.trimmingCharacters(in: .whitespacesAndNewlines)
        if text.isEmpty { return .empty }

        if text.hasPrefix("!") {
            let afterBang = text.dropFirst()
            let word = afterBang.prefix(while: { $0.isLetter && $0.isASCII })
            if !word.isEmpty {
                let rest = afterBang.dropFirst(word.count)
                if rest.isEmpty || rest.first?.isWhitespace == true {
                    if let engineID = SearchEngines.bangs[word.lowercased()] {
                        return .bang(engineID: engineID,
                                     rest: rest.trimmingCharacters(
                                        in: .whitespacesAndNewlines))
                    }
                    return .query(text) // unknown bang: search it as typed
                }
            }
            return .query(text)
        }

        if text.contains(where: { $0.isWhitespace }) { return .query(text) }

        if let schemeRange = text.range(of: "://") {
            let scheme = text[..<schemeRange.lowerBound].lowercased()
            guard scheme == "http" || scheme == "https" else { return .query(text) }
            let authority = authorityOf(String(text[schemeRange.upperBound...]))
            return isValidAuthority(authority) ? .url(text) : .query(text)
        }
        // "javascript:…" / "mailto:…" style schemes have no //; a colon that
        // is not a numeric port makes this a search via isValidAuthority.
        return isValidAuthority(authorityOf(text)) ? .url("https://" + text) : .query(text)
    }

    static func authorityOf(_ text: String) -> String {
        String(text.prefix(while: { $0 != "/" && $0 != "?" && $0 != "#" }))
    }

    /// host[:port], [ipv6][:port], localhost, IPv4 or a dotted domain.
    static func isValidAuthority(_ authority: String) -> Bool {
        if authority.isEmpty || authority.contains("@") { return false }
        if authority.hasPrefix("[") {
            guard let close = authority.firstIndex(of: "]") else { return false }
            let inside = authority[authority.index(after: authority.startIndex)..<close]
            let allowed = inside.allSatisfy {
                $0.isNumber || ("a"..."f").contains($0) || ("A"..."F").contains($0)
                    || $0 == ":" || $0 == "."
            }
            if !inside.contains(":") || !allowed { return false }
            let rest = authority[authority.index(after: close)...]
            if rest.isEmpty { return true }
            guard rest.hasPrefix(":") else { return false }
            return isValidPort(String(rest.dropFirst()))
        }
        let host: String
        if let colon = authority.lastIndex(of: ":") {
            if authority.firstIndex(of: ":") != colon { return false }
            if !isValidPort(String(authority[authority.index(after: colon)...])) {
                return false
            }
            host = String(authority[..<colon])
        } else {
            host = authority
        }
        return isValidHost(host)
    }

    private static func isValidPort(_ port: String) -> Bool {
        guard !port.isEmpty, port.count <= 5,
              port.allSatisfy({ $0.isNumber && $0.isASCII }),
              let value = Int(port) else { return false }
        return (1...65535).contains(value)
    }

    static func isValidHost(_ host: String) -> Bool {
        var h = host.lowercased()
        if h.hasSuffix(".") { h.removeLast() }
        if h.isEmpty || h.count > 253 { return false }
        if h == "localhost" { return true }
        let labels = h.split(separator: ".", omittingEmptySubsequences: false)
            .map(String.init)
        if labels.count < 2 { return false }
        if labels.allSatisfy({ !$0.isEmpty && $0.allSatisfy({ $0.isNumber && $0.isASCII }) }) {
            // All-numeric: only a real IPv4 address is a host ("3.14" is not).
            return labels.count == 4 && labels.allSatisfy {
                $0.count <= 3 && (Int($0) ?? 999) <= 255
            }
        }
        for label in labels {
            if label.isEmpty || label.count > 63 { return false }
            if label.first == "-" || label.last == "-" { return false }
            if label.contains(where: { !($0.isLetter || $0.isNumber || $0 == "-") }) {
                return false
            }
        }
        let tld = labels[labels.count - 1]
        return tld.count >= 2
            && (tld.allSatisfy({ $0.isLetter }) || tld.hasPrefix("xn--"))
    }

    /// Full resolution: bang beats picker, private tabs use their engine.
    static func resolve(_ input: String, settings: SearchSettings,
                        isPrivate: Bool) -> ResolvedSearch {
        let clean = settings.sanitized
        switch classify(input) {
        case .empty:
            return ResolvedSearch(action: .empty, engineID: nil, query: "")
        case .url(let url):
            return ResolvedSearch(action: .navigate(url), engineID: nil, query: "")
        case .bang(let engineID, let rest):
            return ResolvedSearch(
                action: buildRequest(engineID: engineID, query: rest, settings: clean),
                engineID: engineID, query: rest)
        case .query(let text):
            let engineID = clean.engineID(isPrivate: isPrivate)
            return ResolvedSearch(
                action: buildRequest(engineID: engineID, query: text, settings: clean),
                engineID: engineID, query: text)
        }
    }

    /// Build the request for one engine. An empty query opens the engine's
    /// home page (a bare bang). A custom engine with an invalid template
    /// falls back to the default engine rather than navigating somewhere
    /// unvalidated.
    static func buildRequest(engineID: String, query: String,
                             settings: SearchSettings) -> SearchAction {
        let clean = settings.sanitized
        if engineID == "myweb" { return .myWeb(query) }
        if engineID == "custom" {
            if validateCustomTemplate(clean.customTemplate) != nil {
                return buildRequest(engineID: SearchEngines.defaultID,
                                    query: query, settings: clean)
            }
            if query.isEmpty {
                let authority = authorityOf(
                    String(clean.customTemplate.dropFirst("https://".count)))
                return .navigate("https://" + authority + "/")
            }
            return .navigate(clean.customTemplate.replacingOccurrences(
                of: "%s", with: encodeComponent(query, form: false)))
        }
        guard let engine = SearchEngines.byID(engineID) else {
            return buildRequest(engineID: SearchEngines.defaultID,
                                query: query, settings: clean)
        }
        if query.isEmpty {
            return .navigate(engine.homeURL ?? "https://duckduckgo.com/")
        }
        if let postURL = engine.postURL, let postField = engine.postField {
            return .post(url: postURL,
                         body: postField + "=" + encodeComponent(query, form: true))
        }
        guard let template = engine.getTemplate else {
            return buildRequest(engineID: SearchEngines.defaultID,
                                query: query, settings: clean)
        }
        return .navigate(template.replacingOccurrences(
            of: "%s", with: encodeComponent(query, form: false)))
    }

    /// Custom template rules: https only, a real host, %s in the path or
    /// query (never in the host), no spaces, no stray %. Returns an error
    /// message for the settings UI, or nil when valid.
    static func validateCustomTemplate(_ template: String) -> String? {
        let t = template.trimmingCharacters(in: .whitespacesAndNewlines)
        if t.isEmpty { return "Enter an https address with %s where the search goes" }
        if t.count > 2048 { return "That address is too long" }
        if t.contains(where: { $0.isWhitespace }) {
            return "The address cannot contain spaces"
        }
        if !t.hasPrefix("https://") { return "The address must start with https://" }
        if !t.contains("%s") { return "Put %s where the search words should go" }
        let rest = String(t.dropFirst("https://".count))
        let authority = authorityOf(rest)
        if !isValidAuthority(authority) {
            return "That does not look like a real site address"
        }
        if authority.contains("%s") { return "%s cannot be in the site name" }
        let chars = Array(t)
        var i = 0
        while i < chars.count {
            if chars[i] == "%" {
                let ok = (i + 1 < chars.count && chars[i + 1] == "s")
                    || (i + 2 < chars.count && isHex(chars[i + 1]) && isHex(chars[i + 2]))
                if !ok { return "Only %s (and normal %XX codes) can follow a % sign" }
                i += 2
            }
            i += 1
        }
        return nil
    }

    private static func isHex(_ c: Character) -> Bool {
        c.isHexDigit && c.isASCII
    }

    /// Percent-encoding, identical on both platforms: unreserved characters
    /// pass through, everything else is UTF-8 %XX. Form mode (POST body)
    /// writes a space as +, URL mode as %20.
    static func encodeComponent(_ text: String, form: Bool) -> String {
        var out = ""
        for byte in text.utf8 {
            let ch = Character(UnicodeScalar(byte))
            switch byte {
            case 65...90, 97...122, 48...57, 45, 46, 95, 126: // A-Z a-z 0-9 - . _ ~
                out.append(ch)
            case 32 where form:
                out.append("+")
            default:
                out += String(format: "%%%02X", byte)
            }
        }
        return out
    }

    // MARK: - Suggestions (opt-in, never private)

    /// Suggestions send what you type to the engine, so they need the
    /// opt-in toggle, a non-private tab, and an engine that offers them.
    static func shouldFetchSuggestions(settings: SearchSettings,
                                       isPrivate: Bool) -> Bool {
        if isPrivate || !settings.suggestionsOn { return false }
        let engine = SearchEngines.byID(settings.sanitized.engineID(isPrivate: false))
        return engine?.suggestTemplate != nil
    }

    static func suggestionsURL(settings: SearchSettings, query: String) -> String? {
        let engine = SearchEngines.byID(settings.sanitized.engineID(isPrivate: false))
        guard let template = engine?.suggestTemplate else { return nil }
        return template.replacingOccurrences(
            of: "%s", with: encodeComponent(query, form: false))
    }

    /// Parse the common suggestion reply shape: ["query", ["one", "two"]].
    /// Anything else yields no suggestions rather than guessing.
    static func parseSuggestions(_ json: String) -> [String] {
        let scanner = JSONScanner(json)
        scanner.skipWhitespace()
        guard scanner.consume("[") else { return [] }
        scanner.skipWhitespace()
        guard scanner.readString() != nil else { return [] }
        scanner.skipWhitespace()
        guard scanner.consume(",") else { return [] }
        scanner.skipWhitespace()
        guard scanner.consume("[") else { return [] }
        var out: [String] = []
        while true {
            scanner.skipWhitespace()
            if scanner.consume("]") { break }
            guard let item = scanner.readString() else { return [] }
            if !item.trimmingCharacters(in: .whitespaces).isEmpty {
                out.append(item)
            }
            scanner.skipWhitespace()
            if scanner.consume(",") { continue }
            if scanner.consume("]") { break }
            return []
        }
        return Array(out.prefix(6))
    }

    private final class JSONScanner {
        private let chars: [Character]
        private var pos = 0

        init(_ text: String) { chars = Array(text) }

        func skipWhitespace() {
            while pos < chars.count && chars[pos].isWhitespace { pos += 1 }
        }

        func consume(_ c: Character) -> Bool {
            if pos < chars.count && chars[pos] == c {
                pos += 1
                return true
            }
            return false
        }

        func readString() -> String? {
            guard pos < chars.count, chars[pos] == "\"" else { return nil }
            pos += 1
            var out = ""
            while pos < chars.count {
                let c = chars[pos]
                pos += 1
                if c == "\"" { return out }
                if c == "\\" {
                    guard pos < chars.count else { return nil }
                    let e = chars[pos]
                    pos += 1
                    switch e {
                    case "\"": out.append("\"")
                    case "\\": out.append("\\")
                    case "/": out.append("/")
                    case "b": out.append("\u{08}")
                    case "f": out.append("\u{0C}")
                    case "n": out.append("\n")
                    case "r": out.append("\r")
                    case "t": out.append("\t")
                    case "u":
                        guard pos + 4 <= chars.count,
                              let code = UInt32(String(chars[pos..<(pos + 4)]),
                                                radix: 16),
                              let scalar = UnicodeScalar(code) else { return nil }
                        out.append(Character(scalar))
                        pos += 4
                    default:
                        return nil
                    }
                } else {
                    out.append(c)
                }
            }
            return nil
        }
    }

    // MARK: - My web (on-device results page)

    struct MyWebHit: Equatable {
        let title: String
        let url: String
        let isBookmark: Bool
    }

    static func escapeHTML(_ text: String) -> String {
        text.replacingOccurrences(of: "&", with: "&amp;")
            .replacingOccurrences(of: "<", with: "&lt;")
            .replacingOccurrences(of: ">", with: "&gt;")
            .replacingOccurrences(of: "\"", with: "&quot;")
            .replacingOccurrences(of: "'", with: "&#39;")
    }

    /// Local results page for My web. Only http/https hits are linked, all
    /// text is escaped, and the page itself loads nothing from the network.
    static func myWebHTML(query: String, hits: [MyWebHit], dark: Bool) -> String {
        let bg = dark ? "#0D1117" : "#F3F4F6"
        let panel = dark ? "#121826" : "#FFFFFF"
        let text = dark ? "#F3F4F6" : "#0D1117"
        let muted = dark ? "#9AA7BD" : "#5B6474"
        let accent = dark ? "#A78BFA" : "#7C3AED"
        let safeHits = hits.filter {
            $0.url.hasPrefix("https://") || $0.url.hasPrefix("http://")
        }
        let rows: String
        if safeHits.isEmpty {
            rows = "<p class=\"muted\">Nothing in your bookmarks or history matches. "
                + "My web only searches this device — pick another engine to search the web.</p>"
        } else {
            rows = safeHits.map { hit in
                let mark = hit.isBookmark ? "★" : "◷"
                return "<a class=\"hit\" href=\"" + escapeHTML(hit.url) + "\">"
                    + "<span class=\"mark\">" + mark + "</span>"
                    + "<span><span class=\"title\">" + escapeHTML(hit.title) + "</span>"
                    + "<span class=\"url\">" + escapeHTML(hit.url) + "</span></span></a>"
            }.joined()
        }
        let heading = query.isEmpty ? "My web" : "My web: " + escapeHTML(query)
        return "<!DOCTYPE html><html><head><meta charset=\"utf-8\">"
            + "<meta name=\"viewport\" content=\"width=device-width, initial-scale=1\">"
            + "<title>" + heading + "</title><style>"
            + "body{background:" + bg + ";color:" + text + ";"
            + "font-family:-apple-system,Roboto,sans-serif;margin:0;padding:20px}"
            + "h1{font-size:20px;margin:0 0 4px}.muted{color:" + muted + "}"
            + ".note{color:" + muted + ";font-size:13px;margin:0 0 16px}"
            + ".hit{display:flex;gap:10px;background:" + panel + ";"
            + "border-radius:14px;padding:12px 14px;margin:0 0 8px;"
            + "text-decoration:none;color:" + text + "}"
            + ".mark{color:" + accent + "}.title{display:block;font-size:15px}"
            + ".url{display:block;color:" + muted + ";font-size:12px;"
            + "overflow:hidden;text-overflow:ellipsis;white-space:nowrap}"
            + "</style></head><body><h1>" + heading + "</h1>"
            + "<p class=\"note\">Bookmarks and history on this device only. "
            + "Nothing was sent anywhere.</p>" + rows + "</body></html>"
    }
}

// MARK: - Settings UI

/// Search settings sheet: default engine, private-tab engine, suggestion
/// and My-web-first toggles, custom engine, bang list. Same themes/icons
/// as the rest of MewPaw; every engine row says who sees the search, what
/// index answers it, and whether terms travel by GET or POST.
struct SearchSettingsView: View {
    @Binding var settings: SearchSettings
    let theme: MPTheme
    let onChange: () -> Void

    var body: some View {
        NavigationStack {
            List {
                Section {
                    NoteText(
                        text: "Your search goes straight to the engine you pick — "
                            + "MewPaw adds no account and no tracking. Each engine "
                            + "below says who sees your search and whose index answers it.",
                        theme: theme)
                        .listRowBackground(theme.panel)
                }

                engineSection(title: "Default search engine",
                              selectedID: settings.defaultEngineID) { id in
                    settings.defaultEngineID = id
                    onChange()
                }
                engineSection(title: "Private tab search engine",
                              selectedID: settings.privateEngineID) { id in
                    settings.privateEngineID = id
                    onChange()
                }

                Section("Options") {
                    Toggle(isOn: boolBinding(\.suggestionsOn)) {
                        VStack(alignment: .leading, spacing: 2) {
                            Text("Search suggestions")
                            Text("Off by default. When on, what you type is sent to "
                                 + "your default engine for suggestions (DuckDuckGo "
                                 + "and Brave only — other engines send nothing). "
                                 + "Private tabs never send suggestions.")
                                .font(.caption).foregroundColor(theme.muted)
                        }
                    }
                    .listRowBackground(theme.panel)
                    Toggle(isOn: boolBinding(\.myWebFirst)) {
                        VStack(alignment: .leading, spacing: 2) {
                            Text("My web first")
                            Text("Show matching bookmarks and history above the web "
                                 + "search entry while you type. Local matches never "
                                 + "leave this device.")
                                .font(.caption).foregroundColor(theme.muted)
                        }
                    }
                    .listRowBackground(theme.panel)
                }

                Section("Custom engine") {
                    TextField("Name (e.g. My search)", text: stringBinding(\.customName))
                        .autocapitalization(.none).disableAutocorrection(true)
                        .listRowBackground(theme.panel)
                    TextField("https://example.com/search?q=%s",
                              text: stringBinding(\.customTemplate))
                        .autocapitalization(.none).disableAutocorrection(true)
                        .keyboardType(.URL)
                        .listRowBackground(theme.panel)
                    if let error = Search.validateCustomTemplate(settings.customTemplate),
                       !settings.customTemplate.isEmpty {
                        Text(error).font(.caption).foregroundColor(.red)
                            .listRowBackground(theme.panel)
                    } else {
                        Text("Https only, with %s where the search words go. "
                             + "Until a valid template is set, choosing Custom "
                             + "falls back to DuckDuckGo.")
                            .font(.caption).foregroundColor(theme.muted)
                            .listRowBackground(theme.panel)
                    }
                }

                Section("Bangs") {
                    ForEach(bangRows) { row in
                        HStack(spacing: 10) {
                            Image(systemName: "magnifyingglass")
                                .foregroundColor(theme.accent2)
                            Text("!\(row.bang)")
                                .font(.system(.body, design: .monospaced))
                            Text(row.name).foregroundColor(theme.muted)
                            Spacer()
                        }
                        .listRowBackground(theme.panel)
                    }
                    NoteText(
                        text: "Type a bang first, then your search — for example "
                            + "\"!mojeek cats\". A bang on its own opens that engine. "
                            + "Unknown bangs are searched as typed.",
                        theme: theme)
                        .listRowBackground(theme.panel)
                }
            }
            .scrollContentBackground(.hidden)
            .background(theme.bg)
            .foregroundColor(theme.text)
            .navigationTitle("Search")
        }
    }

    private struct BangRow: Identifiable {
        let bang: String
        let name: String
        var id: String { bang }
    }

    private var bangRows: [BangRow] {
        SearchEngines.bangs
            .map { BangRow(bang: $0.key,
                           name: SearchEngines.displayName(id: $0.value,
                                                           settings: settings)) }
            .sorted { $0.bang < $1.bang }
    }

    private func boolBinding(_ keyPath: WritableKeyPath<SearchSettings, Bool>)
        -> Binding<Bool> {
        Binding(get: { settings[keyPath: keyPath] },
                set: { settings[keyPath: keyPath] = $0; onChange() })
    }

    private func stringBinding(_ keyPath: WritableKeyPath<SearchSettings, String>)
        -> Binding<String> {
        Binding(get: { settings[keyPath: keyPath] },
                set: { settings[keyPath: keyPath] = $0; onChange() })
    }

    @ViewBuilder
    private func engineSection(title: String, selectedID: String,
                               pick: @escaping (String) -> Void) -> some View {
        Section(title) {
            ForEach(SearchEngines.all) { engine in
                Button { pick(engine.id) } label: {
                    HStack(alignment: .top, spacing: 10) {
                        Image(systemName: engine.id == selectedID
                              ? "checkmark.circle.fill" : "circle")
                            .foregroundColor(theme.accent2)
                        VStack(alignment: .leading, spacing: 2) {
                            Text(SearchEngines.displayName(id: engine.id,
                                                           settings: settings))
                                .font(.headline).foregroundColor(theme.text)
                            Text(engine.whoSees)
                                .font(.caption).foregroundColor(theme.muted)
                            Text(engine.indexNote)
                                .font(.caption).foregroundColor(theme.muted)
                            Text(engine.methodNote)
                                .font(.caption).foregroundColor(theme.muted)
                        }
                        Spacer()
                    }
                }
                .listRowBackground(theme.panel)
            }
        }
    }
}
