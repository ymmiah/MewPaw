package com.mewlith.mewpaw

import org.junit.Assert.*
import org.junit.Test

class PawShieldTest {
    @Test fun blocksThirdPartyTracker() =
        assertTrue(PawShield.shouldBlock("https://www.doubleclick.net/ad.js", "news.example", true))
    @Test fun neverBlocksFirstParty() =
        assertFalse(PawShield.shouldBlock("https://doubleclick.net/x", "doubleclick.net", true))
    @Test fun trackingOffAllows() =
        assertFalse(PawShield.shouldBlock("https://taboola.com/x", "news.example", false))
    @Test fun lookalikeBlocked() =
        assertEquals("block", PawShield.checkPhishing("https://rnicrosoft.com/login").verdict)
    @Test fun combosquatBlocked() =
        assertEquals("block", PawShield.checkPhishing("https://paypal-secure.example/").verdict)
    @Test fun subdomainSpoofBlocked() =
        assertEquals("block", PawShield.checkPhishing("https://microsoft.com.evil.example/").verdict)
    @Test fun realSiteOk() =
        assertEquals("ok", PawShield.checkPhishing("https://login.microsoft.com/").verdict)
    @Test fun doubleExtensionDanger() =
        assertTrue(PawShield.downloadVerdict("invoice.pdf.exe", byteArrayOf(1, 2)).startsWith("danger"))
    @Test fun disguisedProgramDanger() =
        assertTrue(PawShield.downloadVerdict("report.pdf", byteArrayOf('M'.code.toByte(), 'Z'.code.toByte())).startsWith("danger"))
    @Test fun cleanFile() =
        assertEquals("clean", PawShield.downloadVerdict("notes.txt", "hello".toByteArray()))
}
