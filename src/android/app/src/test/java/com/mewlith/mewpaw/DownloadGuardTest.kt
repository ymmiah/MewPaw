package com.mewlith.mewpaw

import org.junit.Assert.*
import org.junit.Test
import java.io.File

class DownloadGuardTest {
    @Test fun stripsPathSeparatorsAndTraversal() {
        assertEquals("passwd", DownloadGuard.sanitizeFileName("../../etc/passwd"))
        assertEquals("evil.bin", DownloadGuard.sanitizeFileName("..\\..\\evil.bin"))
        assertEquals("download.bin", DownloadGuard.sanitizeFileName(".."))
        assertEquals("download.bin", DownloadGuard.sanitizeFileName(""))
        assertEquals("download.bin", DownloadGuard.sanitizeFileName(null))
        assertFalse(DownloadGuard.sanitizeFileName("a/b\\c").contains("/"))
        assertFalse(DownloadGuard.sanitizeFileName("a/b\\c").contains("\\"))
    }

    @Test fun stripsControlCharsAndReservedNames() {
        val cleaned = DownloadGuard.sanitizeFileName("in\u0000voice.pdf")
        assertFalse(cleaned.contains('\u0000'))
        assertTrue(DownloadGuard.sanitizeFileName("CON").startsWith("_"))
        assertEquals("ok.txt", DownloadGuard.sanitizeFileName("ok.txt"))
    }

    @Test fun canonicalPathStaysInsideQuarantine() {
        val dir = File(System.getProperty("java.io.tmpdir"), "mewpaw-q-" + System.nanoTime())
        dir.mkdirs()
        try {
            val escaped = DownloadGuard.containedFile(dir, "../outside.bin")
            assertTrue(escaped.canonicalFile.toPath().startsWith(dir.canonicalFile.toPath()))
            val nested = DownloadGuard.containedFile(dir, "folder/../../etc/passwd")
            assertTrue(nested.canonicalFile.toPath().startsWith(dir.canonicalFile.toPath()))
            val normal = DownloadGuard.containedFile(dir, "report.pdf")
            assertEquals("report.pdf", normal.name)
            assertTrue(normal.canonicalFile.toPath().startsWith(dir.canonicalFile.toPath()))
        } finally {
            dir.deleteRecursively()
        }
    }

    @Test fun blocksPrivateRedirectTargets() {
        assertTrue(DownloadGuard.downloadUrlBlocked("http://127.0.0.1/admin", resolveDns = false))
        assertTrue(DownloadGuard.downloadUrlBlocked("http://192.168.1.9/x", resolveDns = false))
        assertTrue(DownloadGuard.downloadUrlBlocked("http://169.254.169.254/latest", resolveDns = false))
        assertTrue(DownloadGuard.downloadUrlBlocked("http://[::1]/x", resolveDns = false))
        assertTrue(DownloadGuard.downloadUrlBlocked("http://[::ffff:127.0.0.1]/x", resolveDns = false))
        assertTrue(DownloadGuard.isPrivateHost("::ffff:c0a8:1"))
        assertFalse(DownloadGuard.downloadUrlBlocked("https://example.com/file.zip", resolveDns = false))
        assertTrue(DownloadGuard.isRedirectStatus(302))
        assertTrue(DownloadGuard.isRedirectStatus(307))
        val next = DownloadGuard.joinRedirect("https://cdn.example/a/b", "http://127.0.0.1/x")
        assertTrue(DownloadGuard.downloadUrlBlocked(next, resolveDns = false))
        assertTrue(DownloadGuard.resolvedHostIsPrivate("localhost"))
    }

    @Test fun cookiesOnlyForExactOrigin() {
        assertTrue(DownloadGuard.sameOrigin(
            "https://example.com/a.zip", "https://example.com:443/b.zip"))
        assertFalse(DownloadGuard.sameOrigin(
            "https://example.com/a.zip", "https://cdn.example.com/a.zip"))
        assertFalse(DownloadGuard.sameOrigin(
            "https://example.com/a.zip", "https://evil.example/a.zip"))
        assertFalse(DownloadGuard.sameOrigin(
            "https://example.com/a.zip", "http://example.com/a.zip"))
        assertFalse(DownloadGuard.sameOrigin(
            "https://example.com/a.zip", "https://example.com:8443/a.zip"))
        // Userinfo must not spoof the host.
        assertFalse(DownloadGuard.sameOrigin(
            "https://example.com/a.zip", "https://example.com@evil.example/a.zip"))
        assertTrue(DownloadGuard.sameOrigin(
            "https://example.com/a.zip", "https://user:pass@example.com/a.zip"))
        assertFalse(DownloadGuard.sameOrigin("not a url", "https://example.com/"))
    }

    @Test fun quarantineContainmentIsDirectChildOnly() {
        val root = File(System.getProperty("java.io.tmpdir"),
            "mewpaw-f-" + System.nanoTime())
        val quarantine = File(root, "quarantine").apply { mkdirs() }
        try {
            assertTrue(DownloadGuard.isDirectChildOf(
                quarantine, File(quarantine, "report.pdf")))
            assertFalse(DownloadGuard.isDirectChildOf(
                quarantine, File(quarantine, "sub/report.pdf")))
            assertFalse(DownloadGuard.isDirectChildOf(
                quarantine, File(quarantine, "../library.txt")))
            assertFalse(DownloadGuard.isDirectChildOf(
                quarantine, File(root, "quarantine-evil/report.pdf")))
        } finally {
            root.deleteRecursively()
        }
    }
}
