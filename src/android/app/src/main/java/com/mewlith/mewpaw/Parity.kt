package com.mewlith.mewpaw

/**
 * Pure parity logic shared by the Android shell: containers, fingerprint
 * levels, extension match patterns and permission wording, report redaction
 * and the in-app error log. No android.* imports (JVM unit tests run this).
 */

// ---------------- Containers ----------------
data class ContainerDef(val id: String, val name: String, val colorHex: String)

/**
 * Container definitions plus site assignments. A site assigned to a container
 * covers its subdomains too (assign example.com, mail.example.com inherits).
 *
 * Honest limit: without a per-profile engine API, cookies and site storage
 * are shared by the whole WebView engine on Android. Containers here organise
 * tabs and drive shredding; they do not give desktop-style storage isolation.
 * The UI labels this plainly.
 */
class Containers {
    val defs = mutableListOf(
        ContainerDef("personal", "Personal", "#8B5CF6"),
        ContainerDef("work", "Work", "#38BDF8"),
        ContainerDef("banking", "Banking", "#34D399"),
        ContainerDef("shopping", "Shopping", "#FBBF24")
    )
    /** host -> container id */
    val assignments = linkedMapOf<String, String>()

    fun byId(id: String): ContainerDef =
        defs.firstOrNull { it.id == id } ?: defs[0]

    fun addCustom(name: String): ContainerDef? {
        val clean = name.trim()
        if (clean.isEmpty()) return null
        val palette = listOf("#F472B6", "#A78BFA", "#22D3EE", "#FB923C", "#A3E635")
        var id = clean.lowercase().replace(Regex("[^a-z0-9]+"), "-").trim('-')
        if (id.isEmpty()) id = "container"
        var unique = id
        var n = 2
        while (defs.any { it.id == unique }) { unique = "$id-$n"; n++ }
        val def = ContainerDef(unique, clean, palette[defs.size % palette.size])
        defs.add(def)
        return def
    }

    fun assign(host: String, containerId: String) {
        val clean = normaliseHost(host)
        if (clean.isEmpty()) return
        if (containerId == "personal") assignments.remove(clean)
        else assignments[clean] = containerId
    }

    /** Container for a host, inheriting from a parent domain assignment. */
    fun containerForHost(host: String): String {
        var current = normaliseHost(host)
        while (current.isNotEmpty()) {
            assignments[current]?.let { return it }
            val dot = current.indexOf('.')
            if (dot < 0) break
            current = current.substring(dot + 1)
        }
        return "personal"
    }

    fun hostsFor(containerId: String): List<String> =
        assignments.filterValues { it == containerId }.keys.toList()

    fun encode(): String {
        val sb = StringBuilder()
        for (def in defs) {
            sb.append("C\t").append(Library.escape(def.id)).append('\t')
                .append(Library.escape(def.name)).append('\t')
                .append(Library.escape(def.colorHex)).append('\n')
        }
        for ((host, id) in assignments) {
            sb.append("S\t").append(Library.escape(host)).append('\t')
                .append(Library.escape(id)).append('\n')
        }
        return sb.toString()
    }

    companion object {
        fun normaliseHost(host: String): String =
            host.trim().lowercase().removePrefix("www.").substringBefore("/")
                .substringBefore(":")

        fun decode(text: String): Containers {
            val containers = Containers()
            if (text.isBlank()) return containers
            val loaded = mutableListOf<ContainerDef>()
            for (line in text.lines()) {
                val parts = line.split("\t")
                when (parts.getOrNull(0)) {
                    "C" -> if (parts.size >= 4) loaded.add(
                        ContainerDef(
                            Library.unescape(parts[1]), Library.unescape(parts[2]),
                            Library.unescape(parts[3])))
                    "S" -> if (parts.size >= 3) {
                        containers.assignments[Library.unescape(parts[1])] =
                            Library.unescape(parts[2])
                    }
                }
            }
            if (loaded.isNotEmpty()) {
                containers.defs.clear()
                containers.defs.addAll(loaded)
            }
            return containers
        }
    }
}

// ---------------- Fingerprint levels ----------------
enum class FingerprintLevel(val label: String) {
    STANDARD("Standard"), STRONG("Strong"), MAXIMUM("Maximum");

    companion object {
        fun fromName(name: String?): FingerprintLevel =
            values().firstOrNull { it.name == name } ?: STANDARD
    }
}

/**
 * Fingerprint protection script, injected into the page.
 *
 * Honest limits (also labelled in the UI): injected script can be detected by
 * a determined site, request headers cannot be changed from inside WebView,
 * and full letterboxing (padding the window to a standard size) is not
 * possible on Android. Strong adds deterministic per-site noise so the same
 * site sees the same values on every visit but different sites cannot link
 * them. Maximum blocks canvas readback, reports UTC, pins the pixel ratio to
 * 1 and removes WebRTC.
 */
object Fingerprint {
    fun seedFor(host: String): Int {
        var hash = 5381
        for (c in host.lowercase()) hash = hash * 33 + c.code
        return hash and Int.MAX_VALUE
    }

    fun script(level: FingerprintLevel, host: String): String {
        if (level == FingerprintLevel.STANDARD) {
            return "(function(){try{/*mewpaw-fp-standard*/" +
                "Object.defineProperty(navigator,'doNotTrack',{get:function(){return '1';}});" +
                "}catch(e){}})();"
        }
        val seed = seedFor(host)
        val strong = """
            (function(){try{
            /*mewpaw-fp-strong*/
            var seed=$seed;
            function rnd(){seed=(seed*1103515245+12345)&0x7fffffff;return seed/0x7fffffff;}
            try{Object.defineProperty(navigator,'language',{get:function(){return 'en-GB';}});
            Object.defineProperty(navigator,'languages',{get:function(){return ['en-GB','en'];}});}catch(e){}
            try{Object.defineProperty(navigator,'hardwareConcurrency',{get:function(){return 4;}});
            Object.defineProperty(navigator,'deviceMemory',{get:function(){return 4;}});}catch(e){}
            try{delete Navigator.prototype.getBattery;
            Object.defineProperty(navigator,'getBattery',{value:undefined});}catch(e){}
            try{['Accelerometer','Gyroscope','Magnetometer','AmbientLightSensor'].forEach(function(n){
            try{Object.defineProperty(window,n,{value:undefined});}catch(e){}});}catch(e){}
            try{var origToDataURL=HTMLCanvasElement.prototype.toDataURL;
            HTMLCanvasElement.prototype.toDataURL=function(){
              try{var ctx=this.getContext('2d');
                if(ctx&&this.width>0&&this.height>0){
                  var img=ctx.getImageData(0,0,Math.min(this.width,8),Math.min(this.height,8));
                  for(var i=0;i<img.data.length;i+=4){img.data[i]=(img.data[i]+(rnd()>0.5?1:0))&0xff;}
                  ctx.putImageData(img,0,0);}}catch(e){}
              return origToDataURL.apply(this,arguments);};}catch(e){}
            try{var origGetParam=WebGLRenderingContext.prototype.getParameter;
            WebGLRenderingContext.prototype.getParameter=function(p){
              if(p===37445)return 'MewPaw';if(p===37446)return 'MewPaw Graphics';
              return origGetParam.apply(this,arguments);};}catch(e){}
            try{var origAnalyser=window.AnalyserNode;
            if(origAnalyser){var origFreq=origAnalyser.prototype.getFloatFrequencyData;
              origAnalyser.prototype.getFloatFrequencyData=function(a){
                origFreq.apply(this,arguments);
                for(var i=0;i<a.length;i++){a[i]=a[i]+(rnd()-0.5)*0.0001;}};}}catch(e){}
            }catch(e){}})();
        """.trimIndent()
        if (level == FingerprintLevel.STRONG) return strong
        val maximum = """
            (function(){try{
            /*mewpaw-fp-maximum*/
            try{HTMLCanvasElement.prototype.toDataURL=function(){return 'data:,';};
            HTMLCanvasElement.prototype.toBlob=function(cb){if(cb)cb(null);};
            var origGetContext=HTMLCanvasElement.prototype.getContext;
            HTMLCanvasElement.prototype.getContext=function(){
              var ctx=origGetContext.apply(this,arguments);
              if(ctx&&ctx.getImageData){ctx.getImageData=function(){
                throw new Error('Canvas readback is blocked by MewPaw Maximum');};}
              return ctx;};}catch(e){}
            try{var origResolved=Intl.DateTimeFormat.prototype.resolvedOptions;
            Intl.DateTimeFormat.prototype.resolvedOptions=function(){
              var o=origResolved.apply(this,arguments);o.timeZone='UTC';return o;};
            Date.prototype.getTimezoneOffset=function(){return 0;};}catch(e){}
            try{Object.defineProperty(window,'devicePixelRatio',{get:function(){return 1;}});}catch(e){}
            try{Object.defineProperty(window,'RTCPeerConnection',{value:undefined});
            Object.defineProperty(window,'webkitRTCPeerConnection',{value:undefined});
            if(navigator.mediaDevices){navigator.mediaDevices.getUserMedia=function(){
              return Promise.reject(new Error('Blocked by MewPaw Maximum'));};}}catch(e){}
            /*mewpaw-fp-letterbox: full letterboxing is not possible on Android;
              the window size is left as-is and this limit is labelled in the UI.*/
            }catch(e){}})();
        """.trimIndent()
        return strong + "\n" + maximum
    }
}

// ---------------- Extension match patterns ----------------
object MatchPatterns {
    /**
     * Browser-style match pattern subset: <all_urls>, or
     * scheme://host/path where scheme is * (http/https), http or https;
     * host is *, *.example.com (that host and subdomains) or an exact host;
     * path is a glob where * matches anything.
     */
    fun matches(pattern: String, url: String): Boolean {
        val p = pattern.trim()
        if (p == "<all_urls>") return Library.isWebUrl(url)
        val schemeEnd = p.indexOf("://")
        if (schemeEnd < 0) return false
        val scheme = p.substring(0, schemeEnd).lowercase()
        val rest = p.substring(schemeEnd + 3)
        val slash = rest.indexOf('/')
        val hostPattern = (if (slash < 0) rest else rest.substring(0, slash)).lowercase()
        val pathPattern = if (slash < 0) "/*" else rest.substring(slash)

        val urlScheme = url.substringBefore("://", "").lowercase()
        if (urlScheme != "http" && urlScheme != "https") return false
        if (scheme != "*" && scheme != urlScheme) return false

        val afterScheme = url.substring(urlScheme.length + 3)
        val urlSlash = afterScheme.indexOf('/')
        val urlHost = (if (urlSlash < 0) afterScheme else afterScheme.substring(0, urlSlash))
            .lowercase().substringBefore(":").substringAfter("@")
        val urlPath = if (urlSlash < 0) "/" else afterScheme.substring(urlSlash)
            .substringBefore("?").substringBefore("#")

        val hostOk = when {
            hostPattern == "*" -> true
            hostPattern.startsWith("*.") -> {
                val base = hostPattern.substring(2)
                urlHost == base || urlHost.endsWith(".$base")
            }
            else -> urlHost == hostPattern
        }
        if (!hostOk) return false
        return globMatches(pathPattern, urlPath)
    }

    fun globMatches(glob: String, value: String): Boolean {
        val regex = StringBuilder("^")
        for (c in glob) {
            if (c == '*') regex.append(".*")
            else regex.append(Regex.escape(c.toString()))
        }
        regex.append("$")
        return Regex(regex.toString()).matches(value)
    }
}

// ---------------- Extensions (model + plain-English permissions) ----------------
data class ContentScriptDef(
    val matches: List<String>,
    val jsFiles: List<String>,
    val cssFiles: List<String>
)

data class ExtensionDef(
    val id: String,
    val name: String,
    val version: String,
    val description: String,
    val permissions: List<String>,
    val hostPermissions: List<String>,
    val contentScripts: List<ContentScriptDef>,
    val popupFile: String,
    val optionsFile: String,
    var enabled: Boolean = true,
    var allowPrivate: Boolean = false,
    val disabledSites: MutableSet<String> = mutableSetOf()
) {
    fun runsOn(url: String, isPrivate: Boolean): Boolean {
        if (!enabled) return false
        if (isPrivate && !allowPrivate) return false
        val host = PawShield.hostOf(url)
        if (host in disabledSites) return false
        return contentScripts.any { script -> script.matches.any { MatchPatterns.matches(it, url) } }
    }
}

object ExtensionPermissions {
    /** Plain-English wording shown before install; sensitive ones flagged. */
    fun describe(permission: String): Pair<String, Boolean> = when (permission) {
        "tabs" -> "See the titles and addresses of your open tabs" to true
        "history" -> "Read and change your browsing history" to true
        "bookmarks" -> "Read and change your bookmarks" to true
        "cookies" -> "Read and change cookies for sites you visit" to true
        "webRequest", "webRequestBlocking" ->
            "See and change network requests your browser makes" to true
        "declarativeNetRequest" -> "Block or change network requests" to true
        "downloads" -> "Download files and see your downloads" to true
        "clipboardRead" -> "Read what you copy" to true
        "clipboardWrite" -> "Put text on your clipboard" to false
        "storage" -> "Save its own settings on this device" to false
        "activeTab" -> "Run on the tab you are looking at, when you tap it" to false
        "scripting" -> "Run its code inside pages you visit" to true
        "alarms" -> "Wake up on a timer" to false
        "notifications" -> "Show notifications" to false
        "contextMenus" -> "Add items to right-click menus" to false
        "geolocation" -> "See your location" to true
        "management" -> "Manage your other extensions" to true
        "privacy" -> "Change privacy settings" to true
        "proxy" -> "Route your traffic through a proxy" to true
        "nativeMessaging" -> "Talk to programs installed on this device" to true
        "unlimitedStorage" -> "Save unlimited data on this device" to false
        else -> "Use the '$permission' capability" to true
    }

    fun describeHost(pattern: String): Pair<String, Boolean> = when {
        pattern == "<all_urls>" || pattern == "*://*/*" ->
            "Run on every website you visit" to true
        else -> "Run on sites matching $pattern" to false
    }
}

// ---------------- Report redaction + error log ----------------
object Redact {
    private val email = Regex("[A-Za-z0-9._%+-]+@[A-Za-z0-9.-]+\\.[A-Za-z]{2,}")
    private val url = Regex("https?://[^\\s\"'<>]+")
    private val bearer = Regex("(?i)Bearer\\s+[A-Za-z0-9._~+/=-]+")
    private val secretPair = Regex(
        "(?i)\\b(password|passwd|pwd|token|api[_-]?key|secret|authorization|cookie)\\b" +
            "\\s*[:=]\\s*[^\\s,;\"']+")
    private val longToken = Regex("\\b[A-Za-z0-9_\\-]{32,}\\b")
    private val unixPath = Regex("(/home|/data|/storage|/sdcard|/Users)/[^\\s\"']*")
    private val windowsPath = Regex("[A-Za-z]:\\\\[^\\s\"']*")

    /**
     * Remove anything that should not leave the device in a problem report.
     * Site addresses are removed unless the user opted in; even then, secret
     * looking query values are stripped.
     */
    fun redact(text: String, includeUrls: Boolean): String {
        var out = text
        out = bearer.replace(out, "Bearer [removed]")
        out = secretPair.replace(out) { match ->
            val key = match.value.substringBefore("=").substringBefore(":").trim()
            val sep = if (match.value.contains("=")) "=" else ":"
            "$key$sep[removed]"
        }
        out = email.replace(out, "[email removed]")
        if (!includeUrls) {
            out = url.replace(out, "[site address removed]")
        } else {
            out = url.replace(out) { match ->
                match.value.replace(
                    Regex("(?i)([?&](token|key|password|secret|auth)=)[^&#]*"),
                    "$1[removed]")
            }
        }
        out = unixPath.replace(out, "[file path removed]")
        out = windowsPath.replace(out, "[file path removed]")
        out = longToken.replace(out, "[token removed]")
        return out
    }
}

/** Small ring buffer of recent in-app errors, for problem reports. */
class ErrorLog(private val cap: Int = 50) {
    private val lines = mutableListOf<String>()

    fun append(timestamp: Long, message: String) {
        val clean = message.replace("\n", " ").take(300)
        lines.add("$timestamp $clean")
        while (lines.size > cap) lines.removeAt(0)
    }

    fun text(): String = lines.joinToString("\n")
    fun isEmpty(): Boolean = lines.isEmpty()

    companion object {
        fun fromText(text: String, cap: Int = 50): ErrorLog {
            val log = ErrorLog(cap)
            for (line in text.lines()) {
                if (line.isBlank()) continue
                val stamp = line.substringBefore(" ").toLongOrNull() ?: 0L
                log.append(stamp, line.substringAfter(" ", ""))
            }
            return log
        }
    }
}

// ---------------- Small shared helpers ----------------
object ParityHelpers {
    fun isValidPin(pin: String): Boolean =
        pin.length in 4..16 && pin.all { it.isDigit() }

    fun jsonEscape(text: String): String {
        val sb = StringBuilder()
        for (c in text) {
            when (c) {
                '"' -> sb.append("\\\"")
                '\\' -> sb.append("\\\\")
                '\n' -> sb.append("\\n")
                '\r' -> sb.append("\\r")
                '\t' -> sb.append("\\t")
                else -> if (c.code < 0x20) {
                    sb.append("\\u").append(c.code.toString(16).padStart(4, '0'))
                } else sb.append(c)
            }
        }
        return sb.toString()
    }

    fun jsonString(text: String): String = "\"" + jsonEscape(text) + "\""
}
