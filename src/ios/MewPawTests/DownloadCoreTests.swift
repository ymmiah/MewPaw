import XCTest
@testable import MewPaw

final class DownloadCoreTests: XCTestCase {
    // D25: private/local destinations refused before any task starts.
    // Literal hosts only, so no network/DNS is needed to run these.
    func testPrivateHostsBlocked() {
        for host in ["127.0.0.1", "10.0.0.5", "192.168.1.1", "172.16.0.9",
                     "169.254.169.254", "100.64.0.1", "0.0.0.0",
                     "2130706433",  // 127.0.0.1 as a single integer
                     "localhost", "printer.local", "nas.home",
                     "::1", "::", "fe80::1", "fd00::1", "ff02::1",
                     "::ffff:192.168.0.1", "::ffff:c0a8:1"] {
            XCTAssertTrue(DownloadCore.isPrivateHost(host), host)
        }
    }

    func testPublicHostsAllowed() {
        for host in ["93.184.216.34", "8.8.8.8", "172.32.0.1",
                     "2606:2800:220:1:248:1893:25c8:1946",
                     "cdn.example.com"] {
            XCTAssertFalse(DownloadCore.isPrivateHost(host), host)
        }
    }

    func testDownloadURLAllowed() {
        XCTAssertFalse(DownloadCore.downloadURLAllowed(
            URL(string: "https://127.0.0.1/admin")!))
        XCTAssertFalse(DownloadCore.downloadURLAllowed(
            URL(string: "http://user@192.168.1.1/x")!))
        XCTAssertFalse(DownloadCore.downloadURLAllowed(
            URL(string: "https://[::ffff:10.0.0.5]/x")!))
        XCTAssertFalse(DownloadCore.downloadURLAllowed(
            URL(string: "file:///etc/passwd")!))
        XCTAssertFalse(DownloadCore.downloadURLAllowed(
            URL(string: "https://localhost/x")!))
        XCTAssertTrue(DownloadCore.downloadURLAllowed(
            URL(string: "https://93.184.216.34/file.zip")!))
    }
}
