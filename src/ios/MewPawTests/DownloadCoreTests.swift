import XCTest
@testable import MewPaw

final class DownloadCoreTests: XCTestCase {
    func testSameNameRecordsHaveDistinctIds() {
        let a = DownloadRecordStore.makeRecord(
            name: "file.bin", url: URL(string: "https://a.example/file.bin")!)
        let b = DownloadRecordStore.makeRecord(
            name: "file.bin", url: URL(string: "https://b.example/file.bin")!)
        XCTAssertNotEqual(a.id, b.id)
        XCTAssertEqual(a.name, b.name)
    }

    func testResumeLookupByIdReturnsOriginalURL() {
        var first = DownloadRecordStore.makeRecord(
            name: "file.bin", url: URL(string: "https://a.example/file.bin")!)
        first.done = 1234
        first.etag = "\"v1\""
        let second = DownloadRecordStore.makeRecord(
            name: "file.bin", url: URL(string: "https://b.example/file.bin")!)
        let records = [first.id: first, second.id: second]
        let decoded = DownloadRecordStore.decode(
            DownloadRecordStore.encode(records))
        XCTAssertEqual(decoded[first.id]?.url, "https://a.example/file.bin")
        XCTAssertEqual(decoded[first.id]?.done, 1234)
        XCTAssertEqual(decoded[second.id]?.url, "https://b.example/file.bin")
    }

    func testUnknownIdHasNoRecord() {
        let rec = DownloadRecordStore.makeRecord(
            name: "file.bin", url: URL(string: "https://a.example/file.bin")!)
        let decoded = DownloadRecordStore.decode(
            DownloadRecordStore.encode([rec.id: rec]))
        XCTAssertNil(decoded["not-a-real-id"])
        XCTAssertTrue(DownloadRecordStore.decode(nil).isEmpty)
        XCTAssertTrue(DownloadRecordStore.decode(Data("junk".utf8)).isEmpty)
    }

    // private/local destinations refused before any task starts.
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
