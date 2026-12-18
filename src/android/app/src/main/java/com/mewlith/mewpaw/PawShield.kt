package com.mewlith.mewpaw

import java.net.URI

/** PawShield mobile core: pure logic, unit-tested. Mirrors desktop rules. */
object PawShield {
    // Starter tracker/ad domains (same spirit as desktop starter list).
    val blockedDomains = setOf(
        "doubleclick.net", "googlesyndication.com", "googleadservices.com",
        "amazon-adsystem.com", "taboola.com", "outbrain.com",
        "ads.yahoo.com", "advertising.com", "scorecardresearch.com",
        "quantserve.com", "criteo.com", "moatads.com", "adsrvr.org",
        "facebook.net", "connect.facebook.net", "analytics.twitter.com",
        "bat.bing.com", "hotjar.com", "fullstory.com", "mixpanel.com",
        "segment.io", "amplitude.com", "branch.io", "appsflyer.com"
    )

    fun hostOf(url: String): String =
        try { URI(url).host?.lowercase()?.removePrefix("www.") ?: "" } catch (e: Exception) { "" }

    fun registrable(host: String): String {
        val p = host.split(".").filter { it.isNotEmpty() }
        if (p.size <= 2) return host
        val second = p[p.size - 2]; val last = p.last()
        return if (second.length <= 3 && last in setOf("uk", "au", "nz", "jp", "br", "in", "za"))
            p.takeLast(3).joinToString(".") else p.takeLast(2).joinToString(".")
    }

    /** Block third-party tracker requests; first-party never blocked. */
    fun shouldBlock(url: String, pageHost: String, trackingOn: Boolean): Boolean {
        if (!trackingOn) return false
        val host = hostOf(url); if (host.isEmpty()) return false
        if (registrable(host) == registrable(pageHost)) return false
        return blockedDomains.any { host == it || host.endsWith(".$it") }
    }

    // Protected brands: functional security data (real login targets).
    val protectedBrands = mapOf(
        "microsoft" to "microsoft.com", "google" to "google.com",
        "facebook" to "facebook.com", "instagram" to "instagram.com",
        "paypal" to "paypal.com", "amazon" to "amazon.com",
        "apple" to "apple.com", "netflix" to "netflix.com",
        "whatsapp" to "whatsapp.com", "binance" to "binance.com"
    )

    fun visualFold(s: String): String = s.lowercase()
        .replace("rn", "m").replace("vv", "w").replace("1", "l")
        .replace("0", "o").replace("|", "l").replace("5", "s").replace("3", "e")

    data class Phish(val verdict: String, val brand: String, val realSite: String, val message: String)

    fun checkPhishing(url: String): Phish {
        val uri = try { URI(url) } catch (e: Exception) { return Phish("ok", "", "", "") }
        val host = (uri.host ?: "").lowercase()
        if (host.isEmpty()) return Phish("ok", "", "", "")
        val reg = registrable(host.removePrefix("www."))
        val label = reg.substringBefore(".")
        // userinfo spoof: real-looking name before @, real host elsewhere
        val userInfo = uri.userInfo?.lowercase() ?: ""
        for ((brand, real) in protectedBrands) {
            if (reg == real || host.endsWith(".$real")) continue
            val folded = visualFold(label)
            val subdomainSpoof = host.contains("$real.") && !host.endsWith(".$real")
            val userinfoSpoof = userInfo.contains(real)
            val lookalike = folded == brand && label != brand
            val combosquat = label.contains(brand) && label != brand
            if (lookalike || combosquat || subdomainSpoof || userinfoSpoof) {
                return Phish(
                    "block", brand, real,
                    "This looks like $real but is $host. Do not sign in here."
                )
            }
        }
        if (host.startsWith("xn--")) return Phish("warn", "", "", "This address uses lookalike characters ($host). Check it carefully.")
        return Phish("ok", "", "", "")
    }

    /** Download quarantine verdict. */
    fun downloadVerdict(name: String, head: ByteArray): String {
        val lower = name.lowercase()
        val parts = lower.split(".")
        if (parts.size >= 3 && parts.last() in setOf("exe", "scr", "bat", "cmd", "js", "vbs", "hta", "lnk", "msi", "apk"))
            return "danger: program disguised with a double extension"
        val isExe = head.size >= 2 && head[0] == 'M'.code.toByte() && head[1] == 'Z'.code.toByte()
        val docExt = parts.last() in setOf("pdf", "doc", "docx", "jpg", "png", "txt")
        if (isExe && docExt) return "danger: program disguised as a document"
        if (lower.endsWith(".html") || lower.endsWith(".htm")) {
            val text = String(head, Charsets.UTF_8).lowercase()
            if ("atob(" in text || "ms-saveblob" in text || "createobjecturl" in text)
                return "danger: page that builds a file in secret (HTML smuggling pattern)"
        }
        if (parts.last() in setOf("iso", "img", "lnk", "hta")) return "caution: risky file type, check the source"
        if (head.isEmpty()) return "caution: empty file"
        return "clean"
    }
}
