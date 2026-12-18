import XCTest
@testable import MewPaw

final class ParityTests: XCTestCase {
    func testMatchPatterns() {
        let url = URL(string: "https://login.example.com/account")!
        XCTAssertTrue(MatchPattern.matches(pattern: "*://*.example.com/*", url: url))
        XCTAssertTrue(MatchPattern.matches(pattern: "https://login.example.com/*", url: url))
        XCTAssertTrue(MatchPattern.matches(pattern: "<all_urls>", url: url))
        XCTAssertTrue(MatchPattern.matches(pattern: "*://*/*", url: url))
        XCTAssertFalse(MatchPattern.matches(pattern: "http://*.example.com/*", url: url))
        XCTAssertFalse(MatchPattern.matches(pattern: "*://*.other.example/*", url: url))
        XCTAssertFalse(MatchPattern.matches(pattern: "*://example.com/*", url: url))
        XCTAssertTrue(MatchPattern.matches(
            pattern: "*://*.example.com/*",
            url: URL(string: "https://example.com/")!))
        XCTAssertTrue(MatchPattern.isValid(pattern: "*://*.example.com/*"))
        XCTAssertFalse(MatchPattern.isValid(pattern: "example.com"))
        XCTAssertFalse(MatchPattern.isValid(pattern: "ftp://example.com/*"))
    }

    func testRedaction() {
        let raw = "failed https://secret.example/login?x=1 for user@example.com " +
            "Bearer abcdef123456 token=hunter2 at /Users/someone/file.txt " +
            "hash 0123456789abcdef0123456789abcdef"
        let redacted = Redactor.redact(raw, includeURLs: false)
        XCTAssertFalse(redacted.contains("secret.example"))
        XCTAssertFalse(redacted.contains("user@example.com"))
        XCTAssertFalse(redacted.contains("abcdef123456"))
        XCTAssertFalse(redacted.contains("hunter2"))
        XCTAssertFalse(redacted.contains("/Users/someone"))
        XCTAssertFalse(redacted.contains("0123456789abcdef0123456789abcdef"))
        let withURL = Redactor.redact(raw, includeURLs: true)
        XCTAssertTrue(withURL.contains("https://secret.example/login?x=1"))
        XCTAssertFalse(withURL.contains("user@example.com"))
    }

    func testContainerInheritance() {
        let assignments = ["example.com": "banking",
                           "login.example.com": "work"]
        XCTAssertEqual(ContainerLogic.containerID(
            forHost: "example.com", assignments: assignments), "banking")
        XCTAssertEqual(ContainerLogic.containerID(
            forHost: "www.example.com", assignments: assignments), "banking")
        // Longest assigned suffix wins.
        XCTAssertEqual(ContainerLogic.containerID(
            forHost: "login.example.com", assignments: assignments), "work")
        XCTAssertEqual(ContainerLogic.containerID(
            forHost: "deep.login.example.com", assignments: assignments), "work")
        XCTAssertEqual(ContainerLogic.containerID(
            forHost: "unassigned.example", assignments: assignments), "personal")
        XCTAssertEqual(ContainerLogic.containerID(
            forHost: nil, assignments: assignments), "personal")
        XCTAssertEqual(ContainerLogic.hostsAssigned(
            to: "banking", assignments: assignments), ["example.com"])
    }

    func testFingerprintScriptLevels() {
        let standard = FingerprintScript.make(global: .standard, perSite: [:])
        XCTAssertTrue(standard.contains("\"Standard\""))
        let strong = FingerprintScript.make(
            global: .strong, perSite: ["example.com": .maximum])
        XCTAssertTrue(strong.contains("\"example.com\":\"Maximum\""))
        XCTAssertTrue(strong.contains("devicePixelRatio"))
        XCTAssertTrue(strong.contains("RTCPeerConnection"))
    }

    func testErrorLogRingBuffer() {
        var log = ErrorLog()
        for index in 0..<250 { log.append("error \(index)") }
        XCTAssertEqual(log.lines.count, ErrorLog.maxLines)
        XCTAssertTrue(log.lines.last?.contains("error 249") ?? false)
        let parsed = ErrorLog.parse(log.text())
        XCTAssertEqual(parsed.lines.count, ErrorLog.maxLines)
    }

    func testBuiltInContainers() {
        XCTAssertEqual(BrowserContainer.builtIns.map { $0.name },
                       ["Personal", "Work", "Banking", "Shopping"])
        XCTAssertEqual(Set(BrowserContainer.builtIns.map { $0.storeUUID }).count, 4)
    }
}
