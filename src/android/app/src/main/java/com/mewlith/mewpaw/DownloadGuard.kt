package com.mewlith.mewpaw

import java.io.File
import java.net.InetAddress
import java.net.URI
import java.net.URL

/**
 * PAW-13 S3/S4: download SSRF checks and quarantine filename containment.
 * Pure logic so unit tests can cover traversal names and private hops
 * without starting the foreground service.
 */
object DownloadGuard {
    private val reserved = setOf(
        "CON", "PRN", "AUX", "NUL",
        "COM1", "COM2", "COM3", "COM4", "COM5", "COM6", "COM7", "COM8", "COM9",
        "LPT1", "LPT2", "LPT3", "LPT4", "LPT5", "LPT6", "LPT7", "LPT8", "LPT9"
    )

    fun sanitizeFileName(raw: String?): String {
        var name = (raw ?: "").trim()
        name = name.substringAfterLast('/').substringAfterLast('\\')
        val cleaned = StringBuilder()
        for (ch in name) {
            val c = ch.code
            if (c < 0x20 || c == 0x7f) continue
            if (ch == '/' || ch == '\\' || ch == ':' || ch == '*' || ch == '?' ||
                ch == '"' || ch == '<' || ch == '>' || ch == '|') {
                cleaned.append('_')
            } else {
                cleaned.append(ch)
            }
        }
        name = cleaned.toString().trim().trim('.')
        while (name.contains("..")) name = name.replace("..", "_")
        if (name.isEmpty() || name == "." || name == "..") return "download.bin"
        val stem = name.substringBefore('.').uppercase()
        if (stem in reserved) name = "_$name"
        if (name.length > 180) {
            val dot = name.lastIndexOf('.')
            name = if (dot > 0 && name.length - dot <= 16)
                name.substring(0, 180 - (name.length - dot)) + name.substring(dot)
            else name.substring(0, 180)
        }
        return name.ifEmpty { "download.bin" }
    }

    fun containedFile(quarantine: File, destName: String): File {
        val safe = sanitizeFileName(destName)
        val dest = File(quarantine, safe)
        val root = quarantine.canonicalFile.toPath()
        val canon = dest.canonicalFile.toPath()
        if (!canon.startsWith(root)) {
            return File(quarantine, "download.bin")
        }
        return dest.canonicalFile
    }

    fun isPrivateHost(rawHost: String?): Boolean {
        var h = (rawHost ?: "").lowercase().trim().trimEnd('.')
        if (h.isEmpty()) return true
        if (h.startsWith("[") && h.endsWith("]")) h = h.substring(1, h.length - 1)
        if (h == "localhost" || h.endsWith(".localhost") || h.endsWith(".local") ||
            h.endsWith(".internal") || h.endsWith(".intranet") || h.endsWith(".home") ||
            h.endsWith(".lan") || h.endsWith(".corp")) return true
        if (h == "::1" || h == "::") return true
        if (h.contains(':')) {
            if (h.startsWith("fe8") || h.startsWith("fe9") || h.startsWith("fea") ||
                h.startsWith("feb") || h.startsWith("fc") || h.startsWith("fd") ||
                h.startsWith("ff")) return true
            if (h.startsWith("::ffff:")) {
                val tail = h.removePrefix("::ffff:")
                if (isPrivateHost(tail)) return true
                val parts = tail.split(':')
                if (parts.size == 2) {
                    val hi = parts[0].toIntOrNull(16) ?: return false
                    val lo = parts[1].toIntOrNull(16) ?: return false
                    val dotted = "${hi shr 8}.${hi and 255}.${lo shr 8}.${lo and 255}"
                    return isPrivateHost(dotted)
                }
                return false
            }
            return false
        }
        val parts = h.split('.')
        val nums = parts.map { it.toIntOrNull() }
        if (nums.any { it == null } || nums.size != 4) return false
        val a = nums[0]!!; val b = nums[1]!!
        if (a == 0 || a == 10 || a == 127) return true
        if (a == 172 && b in 16..31) return true
        if (a == 192 && b == 168) return true
        if (a == 169 && b == 254) return true
        if (a == 100 && b in 64..127) return true
        if (a >= 224) return true
        return false
    }

    fun hostOf(url: String): String {
        return try {
            val uri = URI(url)
            var host = uri.host ?: ""
            if (host.startsWith("[") && host.endsWith("]"))
                host = host.substring(1, host.length - 1)
            host.lowercase()
        } catch (_: Exception) {
            ""
        }
    }

    fun resolvedHostIsPrivate(host: String): Boolean {
        if (isPrivateHost(host)) return true
        return try {
            InetAddress.getAllByName(host).any { addr ->
                addr.isAnyLocalAddress || addr.isLoopbackAddress ||
                    addr.isLinkLocalAddress || addr.isSiteLocalAddress ||
                    addr.isMulticastAddress || isPrivateHost(addr.hostAddress)
            }
        } catch (_: Exception) {
            true
        }
    }

    fun downloadUrlBlocked(url: String, resolveDns: Boolean = true): Boolean {
        val low = url.lowercase()
        if (!low.startsWith("https://") && !low.startsWith("http://")) return true
        val host = hostOf(url)
        if (host.isEmpty() || isPrivateHost(host)) return true
        if (!resolveDns) return false
        return resolvedHostIsPrivate(host)
    }

    fun isRedirectStatus(status: Int): Boolean =
        status == 301 || status == 302 || status == 303 || status == 307 || status == 308

    fun joinRedirect(current: String, location: String): String {
        if (location.isEmpty()) return ""
        if (location.startsWith("http://") || location.startsWith("https://")) return location
        return try {
            URL(URL(current), location).toString()
        } catch (_: Exception) {
            ""
        }
    }

    // ---- Shannon cluster F (Android download hardening) ----

    private fun originOf(url: String): Triple<String, String, Int>? {
        return try {
            val uri = URI(url)
            val scheme = uri.scheme?.lowercase() ?: return null
            if (scheme != "http" && scheme != "https") return null
            var host = uri.host ?: return null
            if (host.startsWith("[") && host.endsWith("]"))
                host = host.substring(1, host.length - 1)
            host = host.lowercase().trimEnd('.')
            if (host.isEmpty()) return null
            val port = if (uri.port >= 0) uri.port
                       else if (scheme == "https") 443 else 80
            Triple(scheme, host, port)
        } catch (_: Exception) {
            null
        }
    }

    /** Exact scheme+host+port match. Fails closed on unparseable URLs.
     *  Subdomains and http<->https changes are NOT same-origin: the stored
     *  cookie string carries no per-cookie Domain/Secure attributes, so
     *  exact origin is the only safe scope for it. */
    fun sameOrigin(a: String, b: String): Boolean {
        val x = originOf(a) ?: return false
        val y = originOf(b) ?: return false
        return x == y
    }

    /** True only for a direct child of dir (canonical; defeats ../ and
     *  sibling-prefix tricks such as quarantine-evil/). */
    fun isDirectChildOf(dir: File, file: File): Boolean = try {
        file.canonicalFile.parentFile == dir.canonicalFile
    } catch (_: Exception) {
        false
    }
}
