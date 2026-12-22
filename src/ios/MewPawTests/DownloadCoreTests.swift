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
}
