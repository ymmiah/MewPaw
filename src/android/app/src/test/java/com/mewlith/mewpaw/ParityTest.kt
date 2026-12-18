package com.mewlith.mewpaw

import org.junit.Assert.*
import org.junit.Test

class ParityTest {

    @Test fun matchPatterns() {
        assertTrue(MatchPatterns.matches("*://*.example.com/*", "https://example.com/page"))
        assertTrue(MatchPatterns.matches("*://*.example.com/*", "https://mail.example.com/inbox"))
        assertFalse(MatchPatterns.matches("*://*.example.com/*", "https://example.org/"))
        assertFalse(MatchPatterns.matches("*://*.example.com/*", "https://notexample.com/"))
        assertTrue(MatchPatterns.matches("https://example.com/news/*", "https://example.com/news/story"))
        assertFalse(MatchPatterns.matches("https://example.com/news/*", "http://example.com/news/story"))
        assertFalse(MatchPatterns.matches("https://example.com/news/*", "https://example.com/sport/story"))
        assertTrue(MatchPatterns.matches("<all_urls>", "https://anything.example/"))
        assertFalse(MatchPatterns.matches("<all_urls>", "file:///etc/passwd"))
        assertFalse(MatchPatterns.matches("not a pattern", "https://example.com/"))
    }

    @Test fun redaction() {
        val text = "Failed at https://secret.example/account?token=abc123 " +
            "for user person@example.com password=hunter2 " +
            "Bearer abcdefghijklmnopqrstuvwxyz0123456789 " +
            "path /data/user/0/com.mewlith.mewpaw/files/x.txt"
        val redacted = Redact.redact(text, includeUrls = false)
        assertFalse(redacted.contains("secret.example"))
        assertFalse(redacted.contains("person@example.com"))
        assertFalse(redacted.contains("hunter2"))
        assertFalse(redacted.contains("abcdefghijklmnopqrstuvwxyz0123456789"))
        assertFalse(redacted.contains("/data/user"))
        assertTrue(redacted.contains("[site address removed]"))
        assertTrue(redacted.contains("[email removed]"))

        val withUrl = Redact.redact(text, includeUrls = true)
        assertTrue(withUrl.contains("secret.example"))
        assertFalse(withUrl.contains("abc123"))
        assertFalse(withUrl.contains("person@example.com"))
    }

    @Test fun containerAssignmentInheritsSubdomains() {
        val containers = Containers()
        containers.assign("example.com", "banking")
        assertEquals("banking", containers.containerForHost("example.com"))
        assertEquals("banking", containers.containerForHost("mail.example.com"))
        assertEquals("banking", containers.containerForHost("deep.mail.example.com"))
        assertEquals("personal", containers.containerForHost("other.example"))
        assertEquals("personal", containers.containerForHost("notexample.com"))
        // Assigning back to Personal removes the assignment.
        containers.assign("example.com", "personal")
        assertEquals("personal", containers.containerForHost("mail.example.com"))

        val custom = containers.addCustom("Study Group")
        assertNotNull(custom)
        containers.assign("uni.example", custom!!.id)
        val restored = Containers.decode(containers.encode())
        assertEquals(custom.id, restored.containerForHost("library.uni.example"))
        assertTrue(restored.defs.any { it.name == "Study Group" })
    }

    @Test fun fingerprintScriptMarkers() {
        val standard = Fingerprint.script(FingerprintLevel.STANDARD, "example.com")
        assertTrue(standard.contains("mewpaw-fp-standard"))
        assertFalse(standard.contains("mewpaw-fp-maximum"))

        val strong = Fingerprint.script(FingerprintLevel.STRONG, "example.com")
        assertTrue(strong.contains("mewpaw-fp-strong"))
        assertTrue(strong.contains("en-GB"))
        // Deterministic per site: same host, same seed; different host differs.
        assertEquals(strong, Fingerprint.script(FingerprintLevel.STRONG, "example.com"))
        assertNotEquals(strong, Fingerprint.script(FingerprintLevel.STRONG, "other.example"))

        val maximum = Fingerprint.script(FingerprintLevel.MAXIMUM, "example.com")
        assertTrue(maximum.contains("mewpaw-fp-strong"))
        assertTrue(maximum.contains("mewpaw-fp-maximum"))
        assertTrue(maximum.contains("RTCPeerConnection"))
        assertTrue(maximum.contains("UTC"))
        assertTrue(maximum.contains("devicePixelRatio"))
    }

    @Test fun extensionRunsOnRules() {
        val extension = ExtensionDef(
            id = "sample", name = "Sample", version = "1.0", description = "",
            permissions = listOf("storage"), hostPermissions = listOf("*://*.example.com/*"),
            contentScripts = listOf(
                ContentScriptDef(listOf("*://*.example.com/*"), listOf("a.js"), emptyList())),
            popupFile = "", optionsFile = "")
        assertTrue(extension.runsOn("https://mail.example.com/", isPrivate = false))
        assertFalse(extension.runsOn("https://mail.example.com/", isPrivate = true))
        extension.allowPrivate = true
        assertTrue(extension.runsOn("https://mail.example.com/", isPrivate = true))
        extension.disabledSites.add("mail.example.com")
        assertFalse(extension.runsOn("https://mail.example.com/", isPrivate = false))
        extension.disabledSites.clear()
        extension.enabled = false
        assertFalse(extension.runsOn("https://mail.example.com/", isPrivate = false))
    }

    @Test fun permissionWordingFlagsSensitive() {
        assertTrue(ExtensionPermissions.describe("history").second)
        assertTrue(ExtensionPermissions.describe("cookies").second)
        assertFalse(ExtensionPermissions.describe("storage").second)
        assertTrue(ExtensionPermissions.describeHost("<all_urls>").second)
        assertFalse(ExtensionPermissions.describeHost("*://*.example.com/*").second)
    }

    @Test fun pinValidationAndErrorLogCap() {
        assertTrue(ParityHelpers.isValidPin("1234"))
        assertTrue(ParityHelpers.isValidPin("1234567890123456"))
        assertFalse(ParityHelpers.isValidPin("123"))
        assertFalse(ParityHelpers.isValidPin("12345678901234567"))
        assertFalse(ParityHelpers.isValidPin("12a4"))

        val log = ErrorLog(cap = 3)
        for (i in 1..5) log.append(i.toLong(), "error $i")
        val lines = log.text().lines()
        assertEquals(3, lines.size)
        assertTrue(lines[0].contains("error 3"))
        assertEquals(log.text(), ErrorLog.fromText(log.text(), cap = 3).text())
    }
}
