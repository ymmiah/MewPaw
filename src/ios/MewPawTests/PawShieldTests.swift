import XCTest
@testable import MewPaw

final class PawShieldTests: XCTestCase {
    func testRuleChunksUnderCap() {
        let chunks = PawShield.ruleListChunks(
            domains: (0..<200_000).map { "tracker\($0).example" }, chunkSize: 30_000)
        XCTAssertEqual(chunks.count, 7)
        for chunk in chunks {
            let rules = try! JSONSerialization.jsonObject(with: Data(chunk.utf8)) as! [Any]
            XCTAssertLessThanOrEqual(rules.count, PawShield.maxRulesPerList)
        }
    }
    func testLookalikeBlocked() {
        XCTAssertEqual(PawShield.checkPhishing(URL(string: "https://rnicrosoft.com/login")!).verdict, "block")
    }
    func testSubdomainSpoofBlocked() {
        XCTAssertEqual(PawShield.checkPhishing(URL(string: "https://microsoft.com.evil.example/")!).verdict, "block")
    }
    func testRealSiteOk() {
        XCTAssertEqual(PawShield.checkPhishing(URL(string: "https://login.microsoft.com/")!).verdict, "ok")
    }
    func testDoubleExtensionDanger() {
        XCTAssertTrue(PawShield.downloadVerdict(name: "invoice.pdf.exe", head: Data([1, 2])).hasPrefix("danger"))
    }
}
