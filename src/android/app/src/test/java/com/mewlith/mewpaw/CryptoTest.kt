package com.mewlith.mewpaw

import org.junit.Assert.*
import org.junit.Test

class CryptoTest {

    private fun hex(bytes: ByteArray): String =
        bytes.joinToString("") { "%02x".format(it) }

    @Test fun argon2idVectorOps1() {
        val key = Crypto.argon2id(
            "password".toByteArray(), "somesaltsomesalt".toByteArray(), 1, 256, 32)
        assertEquals(
            "867efe4b384b1563792f6bf0e6da1d8834fcd2b0059d5998c25236e8f49fee93",
            hex(key))
    }

    @Test fun argon2idVectorOps2() {
        val key = Crypto.argon2id(
            "password".toByteArray(), "somesaltsomesalt".toByteArray(), 2, 256, 32)
        assertEquals(
            "cab746b4621993fdc91ec50787980b414a90a692f0bc68dfe19f9c25b3cba9ec",
            hex(key))
    }

    @Test fun desktopSyncBlobOpens() {
        val blob = listOf(
            "MEWPAW-SYNC-1",
            "AAECAwQFBgcICQoLDA0ODw==",
            "1",
            "8388608",
            "AAECAwQFBgcICQoLDA0ODxAREhMUFRYX",
            "SArwG3g/LPq0z87c9NRY3kEd8L1IP7THTdbPuU4NuwI4iyeCOS/RWBGrSlhxL0URSIjrs07DzVVbGc91447skihiZPACJPI+Slew9zvwK8Jfed0emjJ+Xh/X0IqxRo/aBy5hpixqwpbN0i9oQUEODY8LNWEg8M4ULA4Dme1OwMvSLTkjCTXZLR6bCmT0UfNl+7t++MXO5WmsWGhyWFMSWwNi/bcb/g=="
        ).joinToString("\n")
        val libraryText = SyncBlob.open("correct horse battery", blob)
        val library = Library.parse(libraryText)
        val bookmark = library.bookmarks["desktop-1"]
        assertNotNull(bookmark)
        assertEquals("https://example.org/", bookmark!!.url)
    }

    @Test fun wrongPassphraseFails() {
        val blob = SyncBlob.seal(
            "correct horse battery", "MEWPAW-LIBRARY-1\nA\t0\n",
            ops = 1, memBytes = 1024 * 1024)
        try {
            SyncBlob.open("wrong horse battery!", blob)
            fail("Wrong passphrase must not open the blob")
        } catch (expected: SyncBlob.SyncException) {
            // Expected.
        }
    }

    @Test fun sealOpenRoundtripSmallParams() {
        val library = Library()
        library.addBookmark("b1", "https://example.org/", "Example", "Bookmarks", 100)
        val blob = SyncBlob.seal(
            "correct horse battery", library.serialize(),
            ops = 1, memBytes = 1024 * 1024)
        assertTrue(blob.startsWith("MEWPAW-SYNC-1\n"))
        val opened = Library.parse(SyncBlob.open("correct horse battery", blob))
        assertEquals("https://example.org/", opened.liveBookmarks()[0].url)
    }

    @Test fun hostileParamsRefused() {
        val hostile = listOf(
            "MEWPAW-SYNC-1",
            "AAECAwQFBgcICQoLDA0ODw==",
            "99",
            "8388608",
            "AAECAwQFBgcICQoLDA0ODxAREhMUFRYX",
            "AAAA"
        ).joinToString("\n")
        try {
            SyncBlob.open("correct horse battery", hostile)
            fail("Hostile ops must be refused")
        } catch (expected: SyncBlob.SyncException) {
            // Expected.
        }
        val hostileMem = hostile.replace("\n99\n", "\n1\n")
            .replace("8388608", "999999999999")
        try {
            SyncBlob.open("correct horse battery", hostileMem)
            fail("Hostile memory must be refused")
        } catch (expected: SyncBlob.SyncException) {
            // Expected.
        }
    }

    @Test fun shortPassphraseRefused() {
        try {
            SyncBlob.seal("short", "MEWPAW-LIBRARY-1\n", ops = 1, memBytes = 1024 * 1024)
            fail("Short passphrase must be refused")
        } catch (expected: SyncBlob.SyncException) {
            // Expected.
        }
    }
}
