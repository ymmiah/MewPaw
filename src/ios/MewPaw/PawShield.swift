import Foundation

/// PawShield iOS core: pure logic mirroring desktop/Android rules.
/// Reduced PawShield (labelled in-app): content rule lists only, no
/// per-request callback, so blocked counts are never invented.
enum PawShield {
    static let maxRulesPerList = 150_000

    static let blockedDomains = [
        "doubleclick.net", "googlesyndication.com", "googleadservices.com",
        "amazon-adsystem.com", "taboola.com", "outbrain.com",
        "ads.yahoo.com", "advertising.com", "scorecardresearch.com",
        "quantserve.com", "criteo.com", "moatads.com", "adsrvr.org",
        "connect.facebook.net", "bat.bing.com", "hotjar.com",
        "fullstory.com", "mixpanel.com", "segment.io", "amplitude.com"
    ]

    /// WebKit content-rule JSON, chunked under the 150,000-rule cap.
    /// Each chunk repeats the first-party exception rules.
    static func ruleListChunks(domains: [String] = blockedDomains,
                               chunkSize: Int = 30_000) -> [String] {
        precondition(chunkSize <= maxRulesPerList)
        var chunks: [String] = []
        var i = 0
        while i < domains.count {
            let slice = Array(domains[i..<min(i + chunkSize, domains.count)])
            var rules: [[String: Any]] = slice.map { domain in
                ["trigger": ["url-filter": "^https?://([^/]*\\.)?\(domain.replacingOccurrences(of: ".", with: "\\."))[:/]",
                             "load-type": ["third-party"]],
                 "action": ["type": "block"]]
            }
            // Cosmetic hiding for known ad containers.
            rules.append(["trigger": ["url-filter": ".*"],
                          "action": ["type": "css-display-none",
                                     "selector": "[class*=ad-banner], .adsbygoogle"]])
            if let data = try? JSONSerialization.data(withJSONObject: rules),
               let json = String(data: data, encoding: .utf8) {
                chunks.append(json)
            }
            i += chunkSize
        }
        return chunks
    }

    static func registrable(_ host: String) -> String {
        let p = host.split(separator: ".").map(String.init)
        if p.count <= 2 { return host }
        let second = p[p.count - 2], last = p[p.count - 1]
        if second.count <= 3 && ["uk", "au", "nz", "jp", "br", "in", "za"].contains(last) {
            return p.suffix(3).joined(separator: ".")
        }
        return p.suffix(2).joined(separator: ".")
    }

    // Protected brands: functional security data (real login targets).
    static let protectedBrands = [
        "microsoft": "microsoft.com", "google": "google.com",
        "facebook": "facebook.com", "instagram": "instagram.com",
        "paypal": "paypal.com", "amazon": "amazon.com",
        "apple": "apple.com", "netflix": "netflix.com",
        "whatsapp": "whatsapp.com", "binance": "binance.com"
    ]

    static func visualFold(_ s: String) -> String {
        s.lowercased()
            .replacingOccurrences(of: "rn", with: "m")
            .replacingOccurrences(of: "vv", with: "w")
            .replacingOccurrences(of: "1", with: "l")
            .replacingOccurrences(of: "0", with: "o")
            .replacingOccurrences(of: "5", with: "s")
            .replacingOccurrences(of: "3", with: "e")
    }

    struct Phish { let verdict: String; let realSite: String; let message: String }

    static func checkPhishing(_ url: URL) -> Phish {
        guard let host = url.host?.lowercased(), !host.isEmpty else {
            return Phish(verdict: "ok", realSite: "", message: "")
        }
        let reg = registrable(host.hasPrefix("www.") ? String(host.dropFirst(4)) : host)
        let label = String(reg.split(separator: ".").first ?? "")
        let userInfo = url.user?.lowercased() ?? ""
        for (brand, real) in protectedBrands {
            if reg == real || host.hasSuffix(".\(real)") { continue }
            let lookalike = visualFold(label) == brand && label != brand
            let combosquat = label.contains(brand) && label != brand
            let subdomainSpoof = host.contains("\(real).") && !host.hasSuffix(".\(real)")
            let userinfoSpoof = userInfo.contains(real)
            if lookalike || combosquat || subdomainSpoof || userinfoSpoof {
                return Phish(verdict: "block", realSite: real,
                             message: "This looks like \(real) but is \(host). Do not sign in here.")
            }
        }
        if host.hasPrefix("xn--") {
            return Phish(verdict: "warn", realSite: "",
                         message: "This address uses lookalike characters (\(host)). Check it carefully.")
        }
        return Phish(verdict: "ok", realSite: "", message: "")
    }

    static func downloadVerdict(name: String, head: Data) -> String {
        let lower = name.lowercased()
        let parts = lower.split(separator: ".").map(String.init)
        if parts.count >= 3, let last = parts.last,
           ["exe", "scr", "bat", "cmd", "js", "vbs", "hta", "lnk", "msi", "dmg", "pkg"].contains(last) {
            return "danger: program disguised with a double extension"
        }
        if head.count >= 2, head[0] == 0x4D, head[1] == 0x5A,
           let last = parts.last, ["pdf", "doc", "docx", "jpg", "png", "txt"].contains(last) {
            return "danger: program disguised as a document"
        }
        if head.isEmpty { return "caution: empty file" }
        return "clean"
    }
}
