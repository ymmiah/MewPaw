import XCTest
@testable import MewPaw

final class CryptoTests: XCTestCase {
    func testArgon2idVectors() {
        let one = MewCrypto.argon2id(password: Array("password".utf8),
                                     salt: Array("somesaltsomesalt".utf8),
                                     ops: 1, memoryKiB: 256)
        XCTAssertEqual(MewCrypto.hex(one),
                       "867efe4b384b1563792f6bf0e6da1d8834fcd2b0059d5998c25236e8f49fee93")
        let two = MewCrypto.argon2id(password: Array("password".utf8),
                                     salt: Array("somesaltsomesalt".utf8),
                                     ops: 2, memoryKiB: 256)
        XCTAssertEqual(MewCrypto.hex(two),
                       "cab746b4621993fdc91ec50787980b414a90a692f0bc68dfe19f9c25b3cba9ec")
    }

    func testPoly1305Vector() {
        let key: [UInt8] = [
            0x85, 0xd6, 0xbe, 0x78, 0x57, 0x55, 0x6d, 0x33,
            0x7f, 0x44, 0x52, 0xfe, 0x42, 0xd5, 0x06, 0xa8,
            0x01, 0x03, 0x80, 0x8a, 0xfb, 0x0d, 0xb2, 0xfd,
            0x4a, 0xbf, 0xf6, 0xaf, 0x41, 0x49, 0xf5, 0x1b
        ]
        let tag = MewCrypto.poly1305(
            message: Array("Cryptographic Forum Research Group".utf8), key: key)
        XCTAssertEqual(MewCrypto.hex(tag), "a8061dc1305136c6c22b8baf0c0127a9")
    }

    func testDesktopSyncBlobOpens() throws {
        let blob = """
        MEWPAW-SYNC-1
        AAECAwQFBgcICQoLDA0ODw==
        1
        8388608
        AAECAwQFBgcICQoLDA0ODxAREhMUFRYX
        SArwG3g/LPq0z87c9NRY3kEd8L1IP7THTdbPuU4NuwI4iyeCOS/RWBGrSlhxL0URSIjrs07DzVVbGc91447skihiZPACJPI+Slew9zvwK8Jfed0emjJ+Xh/X0IqxRo/aBy5hpixqwpbN0i9oQUEODY8LNWEg8M4ULA4Dme1OwMvSLTkjCTXZLR6bCmT0UfNl+7t++MXO5WmsWGhyWFMSWwNi/bcb/g==
        """
        let library = try SyncCrypto.open(blob, passphrase: "correct horse battery")
        XCTAssertEqual(library.bookmarks.count, 1)
        XCTAssertEqual(library.bookmarks.first?.id, "desktop-1")
        XCTAssertEqual(library.bookmarks.first?.url, "https://example.org/")
        XCTAssertEqual(library.history.count, 1)
        XCTAssertEqual(library.tabs, ["https://example.org/"])
        XCTAssertEqual(library.activeTab, 0)
    }

    func testWrongPassphraseFails() {
        let blob = """
        MEWPAW-SYNC-1
        AAECAwQFBgcICQoLDA0ODw==
        1
        8388608
        AAECAwQFBgcICQoLDA0ODxAREhMUFRYX
        SArwG3g/LPq0z87c9NRY3kEd8L1IP7THTdbPuU4NuwI4iyeCOS/RWBGrSlhxL0URSIjrs07DzVVbGc91447skihiZPACJPI+Slew9zvwK8Jfed0emjJ+Xh/X0IqxRo/aBy5hpixqwpbN0i9oQUEODY8LNWEg8M4ULA4Dme1OwMvSLTkjCTXZLR6bCmT0UfNl+7t++MXO5WmsWGhyWFMSWwNi/bcb/g==
        """
        XCTAssertThrowsError(try SyncCrypto.open(blob, passphrase: "wrong passphrase")) {
            XCTAssertEqual($0 as? SyncCrypto.SyncError, .wrongPassphraseOrCorrupt)
        }
    }

    func testSealOpenRoundTripSmallParameters() throws {
        var library = Library()
        library.toggleStar(url: "https://example.org/", title: "Example", now: 100)
        let sealed = try SyncCrypto.seal(library: library,
                                         passphrase: "correct horse battery",
                                         ops: 1, memoryBytes: 8 * 1024 * 1024)
        XCTAssertTrue(sealed.hasPrefix("MEWPAW-SYNC-1\n"))
        XCTAssertFalse(sealed.contains("example.org")) // ciphertext only
        let opened = try SyncCrypto.open(sealed, passphrase: "correct horse battery")
        XCTAssertEqual(opened.liveBookmarks.map { $0.url }, ["https://example.org/"])
    }

    func testSyncRefusals() {
        XCTAssertThrowsError(try SyncCrypto.seal(library: Library(),
                                                 passphrase: "short")) {
            XCTAssertEqual($0 as? SyncCrypto.SyncError, .passphraseTooShort)
        }
        XCTAssertThrowsError(try SyncCrypto.open("nonsense",
                                                 passphrase: "long enough")) {
            XCTAssertEqual($0 as? SyncCrypto.SyncError, .malformed)
        }
        let heavy = """
        MEWPAW-SYNC-1
        AAECAwQFBgcICQoLDA0ODw==
        1
        1073741824
        AAECAwQFBgcICQoLDA0ODxAREhMUFRYX
        SArwG3g/LPq0z87c9NRY3kEd8L1IP7THTdbPuU4NuwI4iyeCOS/RWBGrSlhxL0URSIjrs07DzVVbGc91447skihiZPACJPI+Slew9zvwK8Jfed0emjJ+Xh/X0IqxRo/aBy5hpixqwpbN0i9oQUEODY8LNWEg8M4ULA4Dme1OwMvSLTkjCTXZLR6bCmT0UfNl+7t++MXO5WmsWGhyWFMSWwNi/bcb/g==
        """
        XCTAssertThrowsError(try SyncCrypto.open(heavy, passphrase: "long enough")) {
            if case .tooHeavy(_) = ($0 as? SyncCrypto.SyncError) ?? .malformed {
                // expected: refused labelled, before allocating
            } else {
                XCTFail("expected tooHeavy, got \($0)")
            }
        }
    }

    func testPINHashVerify() {
        XCTAssertTrue(PINCrypto.isValidPIN("1234"))
        XCTAssertFalse(PINCrypto.isValidPIN("123"))
        XCTAssertFalse(PINCrypto.isValidPIN("12ab"))
        let stored = PINCrypto.hash(pin: "2468")
        XCTAssertFalse(stored.contains("2468"))
        XCTAssertTrue(PINCrypto.verify(pin: "2468", stored: stored))
        XCTAssertFalse(PINCrypto.verify(pin: "1357", stored: stored))
    }
}
