package com.mewlith.mewpaw

import android.app.Activity
import android.app.AlertDialog
import android.content.BroadcastReceiver
import android.content.ClipData
import android.content.ClipboardManager
import android.content.Context
import android.content.Intent
import android.content.IntentFilter
import android.graphics.Bitmap
import android.graphics.Canvas
import android.graphics.Color
import android.graphics.Typeface
import android.graphics.drawable.GradientDrawable
import android.hardware.biometrics.BiometricPrompt
import android.net.Uri
import android.os.Build
import android.os.Bundle
import android.os.CancellationSignal
import android.os.Handler
import android.os.Looper
import android.security.keystore.KeyGenParameterSpec
import android.security.keystore.KeyProperties
import android.text.Editable
import android.text.InputType
import android.text.TextWatcher
import android.util.Base64
import android.view.Gravity
import android.view.View
import android.view.ViewGroup
import android.view.inputmethod.EditorInfo
import android.webkit.*
import android.widget.*
import org.json.JSONArray
import org.json.JSONObject
import java.io.ByteArrayInputStream
import java.io.ByteArrayOutputStream
import java.io.File
import java.net.HttpURLConnection
import java.net.URL
import java.security.KeyStore
import java.security.MessageDigest
import java.security.SecureRandom
import java.util.Calendar
import java.util.zip.ZipEntry
import java.util.zip.ZipInputStream
import java.util.zip.ZipOutputStream
import javax.crypto.Cipher
import javax.crypto.KeyGenerator
import javax.crypto.SecretKey
import javax.crypto.spec.GCMParameterSpec
import kotlin.concurrent.thread

/**
 * MewPaw Android shell. Same design/tokens/logo/icons/silk as desktop.
 * Browse safe. Stay private.
 *
 * Honest platform limits, also labelled in the UI:
 * - Private tabs are memory-only for history/session, but WebView storage is
 *   shared by the whole engine on Android (no per-tab profile without an
 *   extra dependency), so site storage from a private tab is cleared on close
 *   on a best-effort basis only.
 * - Containers organise tabs and drive shredding; cookies/storage are
 *   engine-shared, so they are not desktop-style isolated profiles.
 * - Fingerprint script can be detected; headers cannot be changed in WebView.
 * - Extension background workers are not run; extension storage is isolated
 *   per extension and never exposed to pages; extensions never see the vault.
 */
class MainActivity : Activity() {

    data class Theme(val name: String, val bg: Int, val panel: Int, val text: Int,
                     val muted: Int, val accent: Int, val accent2: Int, val border: Int,
                     val silk: IntArray)
    private val themes = listOf(
        Theme("Midnight", 0xFF0D1117.toInt(), 0xFF121826.toInt(), 0xFFF3F4F6.toInt(),
            0xFF9AA7BD.toInt(), 0xFF8B5CF6.toInt(), 0xFFA78BFA.toInt(), 0xFF26314A.toInt(),
            intArrayOf(0xFFF5F3FF.toInt(), 0xFFA78BFA.toInt(), 0xFF6D28D9.toInt())),
        Theme("Cloud", 0xFFF3F4F6.toInt(), 0xFFFFFFFF.toInt(), 0xFF0D1117.toInt(),
            0xFF5B6474.toInt(), 0xFF8B5CF6.toInt(), 0xFF7C3AED.toInt(), 0xFFD8DCE8.toInt(),
            intArrayOf(0xFFC4B5FD.toInt(), 0xFF7C3AED.toInt(), 0xFF2E1065.toInt())),
        Theme("Electric Violet", 0xFF1B1035.toInt(), 0xFF25174A.toInt(), 0xFFF3F4F6.toInt(),
            0xFFC4B5FD.toInt(), 0xFF8B5CF6.toInt(), 0xFFC4B5FD.toInt(), 0xFF4C2F8F.toInt(),
            intArrayOf(0xFFFFFFFF.toInt(), 0xFFF5D0FE.toInt(), 0xFFC084FC.toInt()))
    )
    private var themeIndex = 0
    private val theme get() = themes[themeIndex]

    /** A tab: its WebView, whether it is private, and its container. */
    data class Tab(val web: WebView, val isPrivate: Boolean, var containerId: String)

    private lateinit var root: LinearLayout
    private lateinit var topBar: LinearLayout
    private lateinit var bottomBar: LinearLayout
    private lateinit var suggestionBar: LinearLayout
    private lateinit var address: EditText
    private lateinit var shieldBtn: Button
    private lateinit var askPill: Button
    private lateinit var starBtn: ImageButton
    private lateinit var webHolder: FrameLayout
    private val tabs = mutableListOf<Tab>()
    private var current = 0
    private var blocked = 0
    private var trackingOn = true
    private val proceededHosts = mutableSetOf<String>()
    private val iconViews = mutableListOf<ImageButton>()

    private var searchSettings = SearchSettings()
    private var suggestionToken = 0
    private var library = Library()
    private var containers = Containers()
    private val extensions = mutableListOf<ExtensionDef>()
    private var errorLog = ErrorLog()

    private var pendingExportBytes: ByteArray? = null
    private var pendingImportAction: String = ""

    private fun prefs() = getSharedPreferences("mewpaw", MODE_PRIVATE)
    private fun dp(v: Int) = (v * resources.displayMetrics.density).toInt()
    private fun pill(bg: Int, stroke: Int): GradientDrawable = GradientDrawable().apply {
        shape = GradientDrawable.RECTANGLE; cornerRadius = dp(999).toFloat()
        setColor(bg); setStroke(dp(1), stroke)
    }
    private fun label(text: String, size: Float, color: Int, bold: Boolean = false) = TextView(this).apply {
        this.text = text; textSize = size; setTextColor(color)
        if (bold) setTypeface(typeface, Typeface.BOLD)
    }
    private fun iconBtn(res: Int, desc: String, onClick: () -> Unit): ImageButton =
        ImageButton(this).apply {
            setImageResource(res); contentDescription = desc
            setBackgroundColor(Color.TRANSPARENT); setPadding(dp(10), dp(10), dp(10), dp(10))
            layoutParams = LinearLayout.LayoutParams(dp(44), dp(44))
            setOnClickListener { onClick() }; iconViews.add(this)
        }
    private fun toast(msg: String) = Toast.makeText(this, msg, Toast.LENGTH_LONG).show()

    override fun onCreate(savedInstanceState: Bundle?) {
        super.onCreate(savedInstanceState)
        loadState()
        themeIndex = prefs().getInt("theme", 0).coerceIn(0, themes.lastIndex)
        root = LinearLayout(this).apply { orientation = LinearLayout.VERTICAL }
        buildTopBar(); buildAskPill(); buildSuggestionBar()
        webHolder = FrameLayout(this).apply {
            layoutParams = LinearLayout.LayoutParams(
                ViewGroup.LayoutParams.MATCH_PARENT, 0, 1f)
        }
        root.addView(webHolder)
        buildBottomBar()
        setContentView(root)
        val intentUrl = intent?.data?.toString()
        when {
            intentUrl != null && Library.isWebUrl(intentUrl) -> newTab(intentUrl)
            library.sessionTabs.isNotEmpty() -> {
                // Session restore: non-private tabs only (private never saved).
                for (url in library.sessionTabs) {
                    newTab(url, containerId = containers.containerForHost(PawShield.hostOf(url)))
                }
                showTab(library.sessionActive.coerceIn(0, tabs.lastIndex))
            }
            else -> newTab("https://example.org")
        }
        applyTheme()
        updateStar()
        val filter = IntentFilter(DownloadService.ACTION_QUARANTINE)
        if (Build.VERSION.SDK_INT >= 33) {
            registerReceiver(quarantineReceiver, filter, Context.RECEIVER_NOT_EXPORTED)
        } else {
            registerReceiver(quarantineReceiver, filter,
                DownloadService.PERMISSION_QUARANTINE, null)
        }
    }

    private val quarantineReceiver = object : BroadcastReceiver() {
        override fun onReceive(context: Context?, intent: Intent?) {
            val ctx = context ?: return
            val id = intent?.getStringExtra(DownloadService.EXTRA_ID) ?: return
            val path = intent.getStringExtra(DownloadService.EXTRA_PATH) ?: return
            // Only the file the service itself recorded for this id, and
            // only directly inside quarantine — never an arbitrary path.
            val stored = ctx.getSharedPreferences("downloads", Context.MODE_PRIVATE)
                .getString("quarantine:$id", null) ?: return
            val file = File(path)
            if (file.isFile &&
                DownloadGuard.isDirectChildOf(File(ctx.filesDir, "quarantine"), file) &&
                file.canonicalPath == File(stored).canonicalPath) {
                showQuarantineVerdict(file)
            }
        }
    }

    override fun onDestroy() {
        try { unregisterReceiver(quarantineReceiver) } catch (_: Exception) {}
        super.onDestroy()
    }

    override fun onPause() {
        super.onPause()
        saveSession()
        persistLibrary()
        try { CookieManager.getInstance().flush() } catch (e: Exception) { logError("cookie flush: ${e.message}") }
    }

    // ---------------- Persistent state ----------------
    private fun libraryFile() = File(filesDir, "library.txt")

    private fun loadState() {
        try {
            val file = libraryFile()
            if (file.exists()) library = Library.parse(file.readText())
        } catch (e: Exception) {
            library = Library()
        }
        containers = Containers.decode(prefs().getString("containers", "") ?: "")
        searchSettings = SearchSettings(
            defaultEngineId = prefs().getString(SearchSettings.KEY_DEFAULT, null)
                ?: SearchEngines.DEFAULT_ID,
            privateEngineId = prefs().getString(SearchSettings.KEY_PRIVATE, null)
                ?: SearchEngines.PRIVATE_DEFAULT_ID,
            suggestionsOn = prefs().getBoolean(SearchSettings.KEY_SUGGESTIONS, false),
            myWebFirst = prefs().getBoolean(SearchSettings.KEY_MYWEB_FIRST, true),
            customName = prefs().getString(SearchSettings.KEY_CUSTOM_NAME, "") ?: "",
            customTemplate = prefs().getString(SearchSettings.KEY_CUSTOM_TEMPLATE, "") ?: ""
        ).sanitized()
        loadExtensions()
        try {
            val logFile = File(filesDir, "error-log.txt")
            if (logFile.exists()) errorLog = ErrorLog.fromText(logFile.readText())
        } catch (e: Exception) {
            errorLog = ErrorLog()
        }
    }

    private fun persistLibrary() {
        try {
            libraryFile().writeText(library.serialize())
        } catch (e: Exception) {
            logError("save library: ${e.message}")
        }
    }

    private fun persistContainers() {
        prefs().edit().putString("containers", containers.encode()).apply()
    }

    private fun saveSession() {
        val urls = mutableListOf<String>()
        var active = 0
        tabs.forEachIndexed { index, tab ->
            if (!tab.isPrivate) {
                val url = tab.web.url
                if (url != null && Library.isWebUrl(url)) {
                    if (index == current) active = urls.size
                    urls.add(url)
                }
            }
        }
        library.setSession(urls, active)
    }

    private fun logError(message: String) {
        try {
            errorLog.append(System.currentTimeMillis(), Redact.redact(message, includeUrls = false))
            File(filesDir, "error-log.txt").writeText(errorLog.text())
        } catch (e: Exception) {
            // Logging must never crash the browser.
        }
    }

    // ---------------- Chrome (top / ask / suggestions / bottom) ----------------
    private fun buildTopBar() {
        topBar = LinearLayout(this).apply {
            orientation = LinearLayout.HORIZONTAL; gravity = Gravity.CENTER_VERTICAL
            setPadding(dp(8), dp(6), dp(8), dp(6))
        }
        val logoId = resources.getIdentifier("logo", "drawable", packageName)
        if (logoId != 0) topBar.addView(ImageView(this).apply {
            setImageResource(logoId); layoutParams = LinearLayout.LayoutParams(dp(34), dp(34))
        })
        topBar.addView(label("MewPaw.", 19f, theme.text, true).apply {
            setPadding(dp(6), 0, dp(4), 0)
        })
        topBar.addView(iconBtn(R.drawable.ic_back, "Back") { web().goBack() })
        topBar.addView(iconBtn(R.drawable.ic_forward, "Forward") { web().goForward() })
        topBar.addView(iconBtn(R.drawable.ic_refresh, "Refresh") { web().reload() })
        address = EditText(this).apply {
            hint = "Search or enter address"; textSize = 14.5f; isSingleLine = true
            imeOptions = EditorInfo.IME_ACTION_GO
            setPadding(dp(16), dp(8), dp(16), dp(8))
            layoutParams = LinearLayout.LayoutParams(0, ViewGroup.LayoutParams.WRAP_CONTENT, 1f)
            setOnEditorActionListener { _, action, _ ->
                if (action == EditorInfo.IME_ACTION_GO) { navigate(text.toString()); true } else false
            }
            addTextChangedListener(object : TextWatcher {
                override fun beforeTextChanged(s: CharSequence?, a: Int, b: Int, c: Int) {}
                override fun onTextChanged(s: CharSequence?, a: Int, b: Int, c: Int) {}
                override fun afterTextChanged(s: Editable?) {
                    if (address.hasFocus()) updateSuggestions(s?.toString() ?: "")
                }
            })
        }
        topBar.addView(address)
        starBtn = iconBtn(R.drawable.ic_star, "Bookmark this page") { toggleStar() }
        topBar.addView(starBtn)
        shieldBtn = Button(this).apply {
            text = "PawShield 98"; textSize = 12.5f; setAllCaps(false)
            setOnClickListener { showPawShield() }
        }
        topBar.addView(shieldBtn)
        root.addView(topBar)
    }

    private fun buildAskPill() {
        askPill = Button(this).apply {
            text = "✦  Ask AutoMoto"; textSize = 13.5f; setAllCaps(false)
            layoutParams = LinearLayout.LayoutParams(
                ViewGroup.LayoutParams.MATCH_PARENT, ViewGroup.LayoutParams.WRAP_CONTENT)
                .apply { setMargins(dp(14), dp(2), dp(14), dp(6)) }
            setOnClickListener { showAsk() }
        }
        root.addView(askPill)
    }

    private fun buildSuggestionBar() {
        suggestionBar = LinearLayout(this).apply {
            orientation = LinearLayout.VERTICAL
            setPadding(dp(14), dp(2), dp(14), dp(6))
            visibility = View.GONE
        }
        root.addView(suggestionBar)
    }

    /**
     * Omnibox rows: local bookmark/history matches, the web search entry,
     * and — only with the opt-in toggle, never in a private tab — engine
     * suggestions. My-web-first (on by default) puts local matches above
     * the web search entry.
     */
    private fun updateSuggestions(query: String, remote: List<String> = emptyList()) {
        suggestionBar.removeAllViews()
        val currentUrl = if (tabs.isEmpty()) "" else web().url ?: ""
        if (query.isBlank() || query == currentUrl) {
            suggestionToken++
            suggestionBar.visibility = View.GONE
            return
        }
        val isPrivate = tabs.isNotEmpty() && curTab().isPrivate
        // Private tabs never show suggestions: no local rows, no remote
        // rows, only the search entry. My web stays available there only
        // when the user explicitly picks it (!my or the private engine).
        val localRows = (if (isPrivate) emptyList() else library.suggest(query, 5))
            .map { hit ->
                val mark = if (hit.source == "bookmark") "★" else "◷"
                suggestionRow("$mark  ${hit.title} — ${hit.url}") {
                    suggestionBar.visibility = View.GONE
                    web().loadUrl(hit.url)
                }
            }
        val searchRow = suggestionRow(searchEntryLabel(query, isPrivate), searchIcon = true) {
            navigate(query)
        }
        val remoteRows = remote.map { suggestion ->
            suggestionRow("⌕  $suggestion") { navigate(suggestion) }
        }
        val rows = if (searchSettings.myWebFirst) {
            localRows + searchRow + remoteRows
        } else {
            listOf(searchRow) + remoteRows + localRows
        }
        rows.forEach { suggestionBar.addView(it) }
        suggestionBar.visibility = View.VISIBLE
        if (remote.isEmpty()) maybeFetchSuggestions(query, isPrivate)
    }

    private fun suggestionRow(
        text: String, searchIcon: Boolean = false, onClick: () -> Unit
    ): Button = Button(this).apply {
        this.text = text
        textSize = 13f; setAllCaps(false); gravity = Gravity.START or Gravity.CENTER_VERTICAL
        background = pill(theme.panel, theme.border)
        setTextColor(theme.text)
        if (searchIcon) {
            setCompoundDrawablesWithIntrinsicBounds(R.drawable.ic_search, 0, 0, 0)
            compoundDrawablePadding = dp(8)
            compoundDrawables[0]?.setTint(theme.accent2)
        }
        layoutParams = LinearLayout.LayoutParams(
            ViewGroup.LayoutParams.MATCH_PARENT, ViewGroup.LayoutParams.WRAP_CONTENT)
            .apply { setMargins(0, dp(2), 0, dp(2)) }
        setOnClickListener { onClick() }
    }

    /** Label for the omnibox entry: open, bang search, or engine search. */
    private fun searchEntryLabel(query: String, isPrivate: Boolean): String =
        when (val classified = Search.classify(query)) {
            is Search.Classified.Url -> "Open ${classified.url}"
            is Search.Classified.Bang ->
                "Search ${SearchEngines.displayName(classified.engineId, searchSettings)}" +
                    if (classified.rest.isEmpty()) "" else " for \"${classified.rest}\""
            else -> "Search " +
                SearchEngines.displayName(
                    searchSettings.engineIdFor(isPrivate), searchSettings) +
                " for \"${query.trim()}\""
        }

    /**
     * Engine suggestions send what you type to the engine, so this runs
     * only with the opt-in toggle on, in a normal tab, for a plain query
     * (never a bang or address), and only for engines that offer them.
     * No WebView cookies are sent with the request.
     */
    private fun maybeFetchSuggestions(query: String, isPrivate: Boolean) {
        val token = ++suggestionToken
        if (!Search.shouldFetchSuggestions(searchSettings, isPrivate)) return
        if (Search.classify(query) !is Search.Classified.Query) return
        val url = Search.suggestionsUrl(searchSettings, query) ?: return
        // Debounce: only fetch if this is still the latest query shortly
        // after typing pauses, so we send fewer partial queries.
        Handler(Looper.getMainLooper()).postDelayed({
            if (token == suggestionToken) fetchSuggestions(query, url, token)
        }, 250)
    }

    private fun fetchSuggestions(query: String, url: String, token: Int) {
        thread {
            val parsed = try {
                val connection = URL(url).openConnection() as HttpURLConnection
                connection.connectTimeout = 3000
                connection.readTimeout = 3000
                connection.setRequestProperty("User-Agent", "MewPaw/0.2.1")
                connection.inputStream.use { input ->
                    Search.parseSuggestions(
                        String(input.readBytes().copyOf(64 * 1024)
                            .takeWhile { it != 0.toByte() }.toByteArray(),
                            Charsets.UTF_8))
                }
            } catch (e: Exception) {
                emptyList()
            }
            if (parsed.isNotEmpty()) {
                runOnUiThread {
                    if (token == suggestionToken && address.hasFocus() &&
                        address.text.toString() == query) {
                        updateSuggestions(query, parsed)
                    }
                }
            }
        }
    }

    private fun buildBottomBar() {
        bottomBar = LinearLayout(this).apply {
            orientation = LinearLayout.HORIZONTAL; gravity = Gravity.CENTER
            setPadding(dp(6), dp(4), dp(6), dp(8))
        }
        fun item(res: Int, text: String, fn: () -> Unit) {
            val col = LinearLayout(this).apply {
                orientation = LinearLayout.VERTICAL; gravity = Gravity.CENTER
                layoutParams = LinearLayout.LayoutParams(0, ViewGroup.LayoutParams.WRAP_CONTENT, 1f)
            }
            col.addView(iconBtn(res, text, fn))
            col.addView(label(text, 11f, theme.muted))
            bottomBar.addView(col)
        }
        item(R.drawable.ic_tabs, "Tabs") { showTabs() }
        item(R.drawable.ic_library, "Library") { showLibrary() }
        item(R.drawable.ic_share, "Share") { share() }
        item(R.drawable.ic_shield, "PawShield") { showPawShield() }
        item(R.drawable.ic_more, "More") { showMore() }
        root.addView(bottomBar)
    }

    private fun applyTheme() {
        val t = theme
        root.setBackgroundColor(t.bg); topBar.setBackgroundColor(t.bg)
        bottomBar.setBackgroundColor(t.panel)
        suggestionBar.setBackgroundColor(t.bg)
        address.background = pill(t.panel, t.border); address.setTextColor(t.text)
        address.setHintTextColor(t.muted)
        shieldBtn.background = pill(t.accent, t.accent); shieldBtn.setTextColor(Color.WHITE)
        askPill.background = pill(t.panel, t.accent); askPill.setTextColor(t.accent2)
        // Icons change colour with the theme.
        iconViews.forEach { it.setColorFilter(t.accent2) }
        tabs.forEach { applySilk(it.web) }
        prefs().edit().putInt("theme", themeIndex).apply()
    }

    /** Silk scroller: floating gradient pill thumb, colour per theme. */
    private fun applySilk(web: WebView) {
        val thumb = GradientDrawable(GradientDrawable.Orientation.TOP_BOTTOM, theme.silk).apply {
            shape = GradientDrawable.RECTANGLE; cornerRadius = dp(999).toFloat()
        }
        web.verticalScrollbarThumbDrawable = thumb
        web.verticalScrollbarTrackDrawable = GradientDrawable().apply {
            shape = GradientDrawable.RECTANGLE; cornerRadius = dp(999).toFloat()
            setColor(Color.TRANSPARENT)
        }
        web.scrollBarStyle = View.SCROLLBARS_INSIDE_OVERLAY
        web.isVerticalScrollBarEnabled = true
        web.scrollBarFadeDuration = 900
        web.scrollBarDefaultDelayBeforeFade = 1200
    }

    private fun recreateBars() { // recolour text labels after theme change
        root.removeAllViews(); iconViews.clear()
        buildTopBar(); buildAskPill(); buildSuggestionBar()
        root.addView(webHolder); buildBottomBar(); applyTheme()
        address.setText(web().url ?: ""); updateShield(); updateStar()
    }

    // ---------------- Tabs ----------------
    private fun web(): WebView = tabs[current].web
    private fun curTab(): Tab = tabs[current]

    private fun newTab(url: String, isPrivate: Boolean = false, containerId: String = "personal") {
        val w = WebView(this)
        w.settings.apply {
            javaScriptEnabled = true; domStorageEnabled = true
            allowFileAccess = false; allowContentAccess = false
            mixedContentMode = WebSettings.MIXED_CONTENT_NEVER_ALLOW
            safeBrowsingEnabled = true
            userAgentString = userAgentString.replace("; wv", "")
        }
        CookieManager.getInstance().setAcceptThirdPartyCookies(w, false)
        w.webViewClient = object : WebViewClient() {
            override fun shouldOverrideUrlLoading(view: WebView, request: WebResourceRequest): Boolean {
                val u = request.url.toString()
                if (!u.startsWith("https://") && !u.startsWith("http://")) return true
                val host = PawShield.hostOf(u)
                val phish = PawShield.checkPhishing(u)
                if (phish.verdict == "block" && host !in proceededHosts) {
                    showPhishing(u, phish); return true
                }
                return false
            }
            override fun shouldInterceptRequest(view: WebView, request: WebResourceRequest): WebResourceResponse? {
                val pageHost = PawShield.hostOf(view.url ?: "")
                return if (PawShield.shouldBlock(request.url.toString(), pageHost, trackingOn)) {
                    blocked++; runOnUiThread { updateShield() }
                    WebResourceResponse("text/plain", "utf-8", "".byteInputStream())
                } else null
            }
            override fun onPageStarted(view: WebView, url: String, favicon: Bitmap?) {
                val host = PawShield.hostOf(url)
                if (host.isNotEmpty()) {
                    view.evaluateJavascript(
                        Fingerprint.script(fingerprintLevelFor(host), host), null)
                }
            }
            override fun onPageFinished(view: WebView, url: String) {
                val tab = tabs.firstOrNull { it.web == view }
                if (view == web()) {
                    address.setText(url)
                    updateStar()
                }
                // History: non-private web tabs only. Private is never recorded.
                if (tab != null && !tab.isPrivate) {
                    if (library.recordHistory(url, view.title ?: "", System.currentTimeMillis(), false)) {
                        persistLibrary()
                    }
                    saveSession()
                }
                // Cosmetic hiding for known ad containers.
                view.evaluateJavascript(
                    "document.querySelectorAll('[class*=ad-banner],[id*=google_ads],.adsbygoogle')" +
                    ".forEach(e=>e.style.display='none')", null)
                if (tab != null) injectExtensions(view, url, tab)
            }
            override fun onReceivedSslError(view: WebView, handler: SslErrorHandler, error: android.net.http.SslError) {
                handler.cancel() // never bypass certificate errors
                toast("Certificate problem — page blocked by PawShield")
            }
        }
        w.webChromeClient = object : WebChromeClient() {
            override fun onPermissionRequest(request: PermissionRequest) = request.deny()
        }
        w.setDownloadListener { downloadUrl, _, contentDisposition, mime, _ ->
                // PAW-03: one entry path. WorkManager starts the
                // foreground service and waits until the transfer ends.
                val name = DownloadGuard.sanitizeFileName(
                    android.webkit.URLUtil.guessFileName(
                        downloadUrl, contentDisposition, mime))
                val cookie = CookieManager.getInstance().getCookie(downloadUrl) ?: ""
                DownloadWorker.enqueue(this, downloadUrl, name, wifiOnly = false, cookie = cookie)
                toast("Downloading $name — pause/resume from the notification")
            }
        applySilk(w)
        tabs.add(Tab(w, isPrivate, containerId))
        current = tabs.lastIndex
        webHolder.removeAllViews(); webHolder.addView(w)
        w.loadUrl(url)
        updateStar()
    }

    private fun showTab(index: Int) {
        if (tabs.isEmpty()) return
        current = index.coerceIn(0, tabs.lastIndex)
        webHolder.removeAllViews(); webHolder.addView(web())
        address.setText(web().url ?: "")
        updateStar()
        saveSession()
    }

    private fun closeTab(index: Int) {
        if (index !in tabs.indices) return
        val tab = tabs.removeAt(index)
        if (tab.isPrivate) {
            // Best effort only: WebView storage is engine-shared on Android,
            // so this cannot promise desktop-style private isolation.
            try {
                tab.web.clearCache(true)
                tab.web.clearHistory()
                tab.web.clearFormData()
            } catch (e: Exception) {
                logError("private tab cleanup: ${e.message}")
            }
        }
        tab.web.destroy()
        if (tabs.isEmpty()) {
            newTab("https://example.org")
        } else {
            showTab(minOf(index, tabs.lastIndex))
        }
        saveSession()
        persistLibrary()
    }

    private fun navigate(input: String) {
        // Bangs beat the picker; private tabs use the private-tab engine.
        val resolved = Search.resolve(input, searchSettings, curTab().isPrivate)
        if (resolved.action is SearchAction.Empty) return
        suggestionBar.visibility = View.GONE
        performSearch(resolved.action)
    }

    private fun performSearch(action: SearchAction) {
        when (action) {
            is SearchAction.Empty -> Unit
            is SearchAction.Navigate -> web().loadUrl(action.url)
            // POST keeps the terms out of the address bar and history.
            is SearchAction.Post ->
                web().postUrl(action.url, action.body.toByteArray(Charsets.UTF_8))
            is SearchAction.MyWeb -> {
                val html = Search.myWebHtml(
                    action.query, myWebHits(action.query), dark = themeIndex != 1)
                web().loadDataWithBaseURL(null, html, "text/html", "utf-8", null)
            }
        }
    }

    /** My web hits: bookmarks/history on this device only, nothing sent. */
    private fun myWebHits(query: String): List<Search.MyWebHit> {
        if (query.isBlank()) {
            val bookmarks = library.liveBookmarks().map {
                Search.MyWebHit(it.title, it.url, "bookmark")
            }
            val history = library.liveHistory().map {
                Search.MyWebHit(it.title, it.url, "history")
            }
            return (bookmarks + history).distinctBy { it.url }.take(50)
        }
        return library.suggest(query, 50).map {
            Search.MyWebHit(it.title, it.url, it.source)
        }
    }

    private fun persistSearchSettings() {
        searchSettings = searchSettings.sanitized()
        prefs().edit()
            .putString(SearchSettings.KEY_DEFAULT, searchSettings.defaultEngineId)
            .putString(SearchSettings.KEY_PRIVATE, searchSettings.privateEngineId)
            .putBoolean(SearchSettings.KEY_SUGGESTIONS, searchSettings.suggestionsOn)
            .putBoolean(SearchSettings.KEY_MYWEB_FIRST, searchSettings.myWebFirst)
            .putString(SearchSettings.KEY_CUSTOM_NAME, searchSettings.customName)
            .putString(SearchSettings.KEY_CUSTOM_TEMPLATE, searchSettings.customTemplate)
            .apply()
    }

    private fun showTabs() {
        val list = LinearLayout(this).apply { orientation = LinearLayout.VERTICAL }
        val scroll = ScrollView(this).apply { addView(list) }
        lateinit var dialog: AlertDialog
        tabs.forEachIndexed { index, tab ->
            val container = containers.byId(tab.containerId)
            val row = LinearLayout(this).apply {
                orientation = LinearLayout.HORIZONTAL; gravity = Gravity.CENTER_VERTICAL
                setPadding(dp(16), dp(10), dp(8), dp(10))
            }
            // Colour dot for the tab's container.
            row.addView(label("●", 16f, parseColor(container.colorHex)).apply {
                setPadding(0, 0, dp(10), 0)
            })
            val title = tab.web.title ?: tab.web.url ?: "New tab"
            val prefix = buildString {
                if (index == current) append("● ")
                if (tab.isPrivate) append("[Private] ")
            }
            row.addView(label("$prefix$title\n${container.name}", 14f, theme.text).apply {
                layoutParams = LinearLayout.LayoutParams(
                    0, ViewGroup.LayoutParams.WRAP_CONTENT, 1f)
            })
            row.addView(Button(this).apply {
                text = "✕"; setAllCaps(false)
                setOnClickListener { dialog.dismiss(); closeTab(index) }
            })
            row.setOnClickListener { dialog.dismiss(); showTab(index) }
            list.addView(row)
        }
        val note = label(
            "Private tabs are never saved to history or session restore. " +
                "Site storage is shared by the engine on Android, so private " +
                "cleanup on close is best effort.",
            12f, theme.muted).apply { setPadding(dp(16), dp(8), dp(16), dp(8)) }
        list.addView(note)
        dialog = AlertDialog.Builder(this).setTitle("Tabs (${tabs.size})")
            .setView(scroll)
            .setPositiveButton("New tab") { _, _ -> newTab("https://example.org") }
            .setNeutralButton("New private tab") { _, _ ->
                newTab("https://example.org", isPrivate = true)
                toast("Private tab: no history, no session restore")
            }
            .setNegativeButton("Close", null)
            .create()
        dialog.show()
    }

    private fun parseColor(hex: String): Int = try {
        Color.parseColor(hex)
    } catch (e: Exception) {
        theme.accent2
    }

    // ---------------- PawShield / ask / share / more ----------------
    private fun updateShield() {
        val score = if (trackingOn) minOf(98, 88 + blocked) else 42
        shieldBtn.text = "PawShield $score"
    }

    private fun showPhishing(url: String, phish: PawShield.Phish) {
        AlertDialog.Builder(this)
            .setTitle("⚠ PawShield warning")
            .setMessage(phish.message + "\n\nThe padlock only means the connection is encrypted — it does not prove the site is real.")
            .setPositiveButton("Go to the real site") { _, _ -> web().loadUrl("https://" + phish.realSite) }
            .setNegativeButton("Go back") { _, _ -> if (web().canGoBack()) web().goBack() }
            .setNeutralButton("Proceed anyway") { _, _ ->
                proceededHosts.add(PawShield.hostOf(url)); web().loadUrl(url)
            }.show()
    }

    private fun showPawShield() {
        val host = PawShield.hostOf(web().url ?: "")
        val msg = "Score ${shieldBtn.text.removePrefix("PawShield ")}\n" +
            "Trackers/ads blocked this session: $blocked\n" +
            "Third-party cookies: blocked\nCertificate errors: never bypassed\n" +
            "Tracking protection: ${if (trackingOn) "ON" else "OFF for all sites"}\n" +
            "Fingerprint level for $host: ${fingerprintLevelFor(host).label}\n" +
            "Container: ${containers.byId(curTab().containerId).name}" +
            if (curTab().isPrivate) "\nPrivate tab: no history, no session restore" else ""
        AlertDialog.Builder(this).setTitle("PawShield").setMessage(msg)
            .setPositiveButton(if (trackingOn) "Turn off" else "Turn on") { _, _ ->
                trackingOn = !trackingOn; updateShield(); web().reload()
            }
            .setNeutralButton("Fingerprint") { _, _ -> showFingerprint() }
            .setNegativeButton("Close", null).show()
    }

    private fun share() {
        val url = web().url ?: return
        startActivity(Intent.createChooser(Intent(Intent.ACTION_SEND).apply {
            type = "text/plain"; putExtra(Intent.EXTRA_TEXT, url)
        }, "Share"))
    }

    private fun showAsk() {
        AlertDialog.Builder(this).setTitle("Ask AutoMoto")
            .setMessage("On this page PawShield blocked $blocked tracker/ad requests. " +
                "AutoMoto runs in its own sandbox profile on desktop; on mobile this panel " +
                "summarises locally and never sends page content anywhere by itself.")
            .setPositiveButton("OK", null).show()
    }

    private fun showMore() {
        val items = arrayOf(
            "Theme: ${theme.name} (tap to change)",
            "New private tab",
            "Library (bookmarks, history, sync)",
            "Containers",
            "Extensions",
            "Fingerprint protection",
            "Shred this site",
            "New Identity (wipe site data)",
            "Backup & PIN",
            "Report a problem",
            "Downloads quarantine",
            "Vault (biometric)",
            "Find in page",
            "Desktop site",
            "Search (engines & suggestions)"
        )
        AlertDialog.Builder(this).setTitle("MewPaw — Browse safe. Stay private.")
            .setItems(items) { _, i ->
                when (i) {
                    0 -> { themeIndex = (themeIndex + 1) % themes.size; applyTheme(); recreateBars() }
                    1 -> { newTab("https://example.org", isPrivate = true)
                        toast("Private tab: no history, no session restore") }
                    2 -> showLibrary()
                    3 -> showContainers()
                    4 -> showExtensions()
                    5 -> showFingerprint()
                    6 -> confirmShredSite()
                    7 -> confirmNewIdentity()
                    8 -> showBackupPin()
                    9 -> showReport()
                    10 -> showDownloads()
                    11 -> unlockVault()
                    12 -> promptText("Find in page", "Text to find", "") { query ->
                        if (query.isNotEmpty()) web().findAllAsync(query)
                    }
                    13 -> { web().settings.userAgentString =
                        "Mozilla/5.0 (X11; Linux x86_64) AppleWebKit/537.36 Chrome/120 Safari/537.36"
                        web().reload() }
                    14 -> showSearchSettings()
                }
            }.show()
    }

    // ---------------- Search settings ----------------
    private fun showSearchSettings() {
        val list = LinearLayout(this).apply { orientation = LinearLayout.VERTICAL }
        val scroll = ScrollView(this).apply { addView(list) }
        lateinit var dialog: AlertDialog
        fun row(text: String, onClick: () -> Unit) {
            list.addView(Button(this).apply {
                this.text = text; textSize = 14f; setAllCaps(false)
                gravity = Gravity.START or Gravity.CENTER_VERTICAL
                setCompoundDrawablesWithIntrinsicBounds(R.drawable.ic_search, 0, 0, 0)
                compoundDrawablePadding = dp(8)
                compoundDrawables[0]?.setTint(theme.accent2)
                setOnClickListener { dialog.dismiss(); onClick() }
            })
        }
        fun note(text: String) {
            list.addView(label(text, 12f, theme.muted).apply {
                setPadding(dp(16), dp(6), dp(16), dp(6))
            })
        }
        note("Your search goes straight to the engine you pick — MewPaw adds " +
            "no account and no tracking. Each engine says who sees your " +
            "search and whose index answers it.")
        row("Default engine: " +
            SearchEngines.displayName(searchSettings.defaultEngineId, searchSettings)) {
            showEnginePicker(isPrivate = false)
        }
        row("Private tab engine: " +
            SearchEngines.displayName(searchSettings.privateEngineId, searchSettings)) {
            showEnginePicker(isPrivate = true)
        }
        row("Search suggestions: " + if (searchSettings.suggestionsOn) "ON" else "OFF") {
            searchSettings = searchSettings.copy(
                suggestionsOn = !searchSettings.suggestionsOn)
            persistSearchSettings(); showSearchSettings()
        }
        note("Suggestions are off by default. When on, what you type is sent " +
            "to your default engine for suggestions (DuckDuckGo and Brave " +
            "only — other engines send nothing). Private tabs never send " +
            "suggestions.")
        row("My web first: " + if (searchSettings.myWebFirst) "ON" else "OFF") {
            searchSettings = searchSettings.copy(myWebFirst = !searchSettings.myWebFirst)
            persistSearchSettings(); showSearchSettings()
        }
        note("Show matching bookmarks and history above the web search " +
            "entry while you type. Local matches never leave this device.")
        row("Custom engine name: " +
            searchSettings.customName.ifEmpty { "(not set)" }) {
            promptText("Custom engine name", "e.g. My search",
                searchSettings.customName) { name ->
                searchSettings = searchSettings.copy(customName = name.trim().take(40))
                persistSearchSettings(); showSearchSettings()
            }
        }
        row("Custom template: " +
            searchSettings.customTemplate.ifEmpty { "(not set)" }) {
            promptText("Custom template", "https://example.com/search?q=%s",
                searchSettings.customTemplate) { template ->
                val trimmed = template.trim()
                val error = if (trimmed.isEmpty()) null
                    else Search.validateCustomTemplate(trimmed)
                if (error != null) {
                    toast(error)
                } else {
                    searchSettings = searchSettings.copy(customTemplate = trimmed)
                    persistSearchSettings()
                }
                showSearchSettings()
            }
        }
        note("Custom must be https with %s where the search words go. Until " +
            "a valid template is set, choosing Custom falls back to DuckDuckGo.")
        note("Bangs: " + SearchEngines.bangs.entries
            .sortedBy { it.key }
            .joinToString("  ") { (bang, engineId) ->
                "!$bang " + SearchEngines.displayName(engineId, searchSettings)
            } + "\nType a bang first, then your search — for example " +
            "\"!mojeek cats\". A bang on its own opens that engine. " +
            "Unknown bangs are searched as typed.")
        dialog = AlertDialog.Builder(this).setTitle("Search")
            .setView(scroll)
            .setNegativeButton("Close", null)
            .create()
        dialog.show()
    }

    private fun showEnginePicker(isPrivate: Boolean) {
        val selectedId = searchSettings.engineIdFor(isPrivate)
        val labels = SearchEngines.all.map { engine ->
            val mark = if (engine.id == selectedId) "●" else "○"
            "$mark ${SearchEngines.displayName(engine.id, searchSettings)}\n" +
                "${engine.whoSees}\n${engine.indexNote}\n${engine.methodNote}"
        }.toTypedArray()
        AlertDialog.Builder(this)
            .setTitle(if (isPrivate) "Private tab search engine"
                      else "Default search engine")
            .setItems(labels) { _, i ->
                val picked = SearchEngines.all[i].id
                searchSettings = if (isPrivate) {
                    searchSettings.copy(privateEngineId = picked)
                } else {
                    searchSettings.copy(defaultEngineId = picked)
                }
                persistSearchSettings()
                toast("Search engine: " +
                    SearchEngines.displayName(picked, searchSettings))
                showSearchSettings()
            }
            .setNegativeButton("Back") { _, _ -> showSearchSettings() }
            .show()
    }

    // ---------------- Small prompt helpers ----------------
    private fun promptText(
        title: String, hint: String, initial: String,
        password: Boolean = false, numeric: Boolean = false,
        onOk: (String) -> Unit
    ) {
        val input = EditText(this).apply {
            this.hint = hint
            setText(initial)
            isSingleLine = true
            inputType = when {
                password && numeric -> InputType.TYPE_CLASS_NUMBER or
                    InputType.TYPE_NUMBER_VARIATION_PASSWORD
                password -> InputType.TYPE_CLASS_TEXT or
                    InputType.TYPE_TEXT_VARIATION_PASSWORD
                numeric -> InputType.TYPE_CLASS_NUMBER
                else -> InputType.TYPE_CLASS_TEXT
            }
        }
        AlertDialog.Builder(this).setTitle(title).setView(input)
            .setPositiveButton("OK") { _, _ -> onOk(input.text.toString()) }
            .setNegativeButton("Cancel", null).show()
    }

    private fun promptPassphrase(title: String, message: String, onOk: (String) -> Unit) {
        val input = EditText(this).apply {
            hint = "Passphrase (at least 8 characters)"
            isSingleLine = true
            inputType = InputType.TYPE_CLASS_TEXT or InputType.TYPE_TEXT_VARIATION_PASSWORD
        }
        val dialog = AlertDialog.Builder(this).setTitle(title).setMessage(message)
            .setView(input)
            .setPositiveButton("Continue", null)
            .setNegativeButton("Cancel", null)
            .create()
        dialog.setOnShowListener {
            dialog.getButton(AlertDialog.BUTTON_POSITIVE).setOnClickListener {
                val passphrase = input.text.toString()
                if (passphrase.length < 8) {
                    toast("Passphrase must be at least 8 characters")
                } else {
                    dialog.dismiss()
                    onOk(passphrase)
                }
            }
        }
        dialog.show()
    }

    private fun confirm(title: String, message: String, actionLabel: String, action: () -> Unit) {
        AlertDialog.Builder(this).setTitle(title).setMessage(message)
            .setPositiveButton(actionLabel) { _, _ -> action() }
            .setNegativeButton("Cancel", null).show()
    }

    // ---------------- File pickers (create / open document) ----------------
    private fun launchCreateDocument(name: String, mime: String, bytes: ByteArray) {
        pendingExportBytes = bytes
        val intent = Intent(Intent.ACTION_CREATE_DOCUMENT).apply {
            addCategory(Intent.CATEGORY_OPENABLE)
            type = mime
            putExtra(Intent.EXTRA_TITLE, name)
        }
        try {
            @Suppress("DEPRECATION")
            startActivityForResult(intent, REQ_CREATE)
        } catch (e: Exception) {
            logError("create document: ${e.message}")
            toast("No file picker available on this device")
        }
    }

    private fun launchOpenDocument(action: String, mime: String = "*/*") {
        pendingImportAction = action
        val intent = Intent(Intent.ACTION_OPEN_DOCUMENT).apply {
            addCategory(Intent.CATEGORY_OPENABLE)
            type = mime
        }
        try {
            @Suppress("DEPRECATION")
            startActivityForResult(intent, REQ_OPEN)
        } catch (e: Exception) {
            logError("open document: ${e.message}")
            toast("No file picker available on this device")
        }
    }

    @Deprecated("Deprecated in Java")
    override fun onActivityResult(requestCode: Int, resultCode: Int, data: Intent?) {
        super.onActivityResult(requestCode, resultCode, data)
        if (resultCode != RESULT_OK) return
        val uri = data?.data ?: return
        when (requestCode) {
            REQ_CREATE -> {
                val bytes = pendingExportBytes ?: return
                pendingExportBytes = null
                thread {
                    try {
                        contentResolver.openOutputStream(uri)?.use { it.write(bytes) }
                            ?: throw IllegalStateException("Could not open the file")
                        runOnUiThread { toast("Saved") }
                    } catch (e: Exception) {
                        logError("export write: ${e.message}")
                        runOnUiThread { toast("Could not save: ${e.message}") }
                    }
                }
            }
            REQ_OPEN -> {
                val action = pendingImportAction
                thread {
                    try {
                        val bytes = contentResolver.openInputStream(uri)?.use { it.readBytes() }
                            ?: throw IllegalStateException("Could not open the file")
                        if (bytes.size > 20 * 1024 * 1024) {
                            throw IllegalStateException("File is too large")
                        }
                        runOnUiThread { handleImport(action, bytes) }
                    } catch (e: Exception) {
                        logError("import read: ${e.message}")
                        runOnUiThread { toast("Could not open that file: ${e.message}") }
                    }
                }
            }
        }
    }

    private fun handleImport(action: String, bytes: ByteArray) {
        when (action) {
            "bookmarks" -> {
                val count = library.importBookmarksHtml(
                    String(bytes, Charsets.UTF_8), System.currentTimeMillis())
                persistLibrary()
                updateStar()
                toast("Imported $count bookmark(s). Only http/https links are accepted.")
            }
            "sync" -> importSync(String(bytes, Charsets.UTF_8))
            "extension" -> installExtensionZip(bytes)
        }
    }

    // ---------------- Library: star, bookmarks, history, sync ----------------
    private fun updateStar() {
        if (!::starBtn.isInitialized || tabs.isEmpty()) return
        val url = web().url ?: ""
        val marked = library.isBookmarked(url)
        starBtn.alpha = if (marked) 1f else 0.45f
        starBtn.contentDescription =
            if (marked) "Remove bookmark" else "Bookmark this page"
    }

    private fun toggleStar() {
        val url = web().url ?: ""
        if (!Library.isWebUrl(url)) {
            toast("Only web pages can be bookmarked")
            return
        }
        val nowBookmarked = library.toggleBookmark(
            url, web().title ?: url, System.currentTimeMillis())
        persistLibrary()
        updateStar()
        toast(if (nowBookmarked) "Bookmarked" else "Bookmark removed")
    }

    private fun showLibrary() {
        val starred = library.isBookmarked(web().url ?: "")
        val items = arrayOf(
            if (starred) "★ Remove bookmark for this page" else "☆ Bookmark this page",
            "Bookmarks (${library.liveBookmarks().size})",
            "History (${library.liveHistory().size})",
            "Folders",
            "Import bookmarks (HTML)",
            "Export bookmarks (HTML)",
            "Import sync file",
            "Export sync file"
        )
        AlertDialog.Builder(this).setTitle("Library")
            .setMessage("Sync files contain bookmarks, history and session tabs. " +
                "The vault is never included.")
            .setItems(items) { _, i ->
                when (i) {
                    0 -> toggleStar()
                    1 -> showBookmarks(library.liveBookmarks(), "Bookmarks")
                    2 -> showHistory(library.liveHistory(), "History")
                    3 -> showFolders()
                    4 -> launchOpenDocument("bookmarks", "text/html")
                    5 -> launchCreateDocument(
                        "bookmarks.html", "text/html",
                        library.exportBookmarksHtml().toByteArray(Charsets.UTF_8))
                    6 -> launchOpenDocument("sync")
                    7 -> exportSync()
                }
            }
            .setNegativeButton("Close", null).show()
    }

    private fun showFolders() {
        val folders = library.folders()
        if (folders.isEmpty()) {
            toast("No bookmark folders yet")
            return
        }
        AlertDialog.Builder(this).setTitle("Folders")
            .setItems(folders.toTypedArray()) { _, i ->
                val folder = folders[i]
                showBookmarks(
                    library.liveBookmarks().filter {
                        it.folder.ifEmpty { "Bookmarks" } == folder
                    }, folder)
            }
            .setNegativeButton("Close", null).show()
    }

    private fun showBookmarks(bookmarks: List<Library.Bookmark>, title: String) {
        if (bookmarks.isEmpty()) {
            AlertDialog.Builder(this).setTitle(title)
                .setMessage("No bookmarks here yet. Tap the star to add one.")
                .setPositiveButton("OK", null).show()
            return
        }
        val labels = bookmarks.map {
            "★ ${it.title}\n${it.folder.ifEmpty { "Bookmarks" }} · ${it.url}"
        }.toTypedArray()
        AlertDialog.Builder(this).setTitle(title)
            .setItems(labels) { _, i -> web().loadUrl(bookmarks[i].url) }
            .setPositiveButton("Search") { _, _ ->
                promptText("Search bookmarks", "Title, address or folder", "") { query ->
                    showBookmarks(library.searchBookmarks(query), "Bookmarks: $query")
                }
            }
            .setNeutralButton("Delete…") { _, _ -> showDeleteBookmark(bookmarks) }
            .setNegativeButton("Folders") { _, _ -> showFolders() }
            .show()
    }

    private fun showDeleteBookmark(bookmarks: List<Library.Bookmark>) {
        val labels = bookmarks.map { "✕ ${it.title} — ${it.url}" }.toTypedArray()
        AlertDialog.Builder(this).setTitle("Delete which bookmark?")
            .setItems(labels) { _, i ->
                library.deleteBookmark(bookmarks[i].id, System.currentTimeMillis())
                persistLibrary()
                updateStar()
                toast("Bookmark deleted")
            }
            .setNegativeButton("Cancel", null).show()
    }

    private fun showHistory(entries: List<Library.HistoryEntry>, title: String) {
        if (entries.isEmpty()) {
            AlertDialog.Builder(this).setTitle(title)
                .setMessage("No history. Private tabs are never recorded.")
                .setPositiveButton("OK", null)
                .setNeutralButton("Clear…") { _, _ -> showClearHistory() }
                .show()
            return
        }
        val labels = entries.map { "◷ ${it.title}\n${it.url} · ${it.count} visit(s)" }
            .toTypedArray()
        AlertDialog.Builder(this).setTitle(title)
            .setItems(labels) { _, i -> web().loadUrl(entries[i].url) }
            .setPositiveButton("Search") { _, _ ->
                promptText("Search history", "Title or address", "") { query ->
                    showHistory(library.searchHistory(query), "History: $query")
                }
            }
            .setNeutralButton("Clear…") { _, _ -> showClearHistory() }
            .setNegativeButton("Close", null)
            .show()
    }

    private fun showClearHistory() {
        val items = arrayOf("Last hour", "Today", "All time")
        AlertDialog.Builder(this).setTitle("Clear history")
            .setMessage("Cleared entries are tombstoned, so the clear also " +
                "applies when you merge a sync file from another device.")
            .setItems(items) { _, i ->
                val now = System.currentTimeMillis()
                val cutoff = when (i) {
                    0 -> now - 60L * 60L * 1000L
                    1 -> Calendar.getInstance().apply {
                        set(Calendar.HOUR_OF_DAY, 0); set(Calendar.MINUTE, 0)
                        set(Calendar.SECOND, 0); set(Calendar.MILLISECOND, 0)
                    }.timeInMillis
                    else -> 0L
                }
                val cleared = library.clearHistory(cutoff, now)
                persistLibrary()
                toast("Cleared $cleared history entr${if (cleared == 1) "y" else "ies"}")
            }
            .setNegativeButton("Cancel", null).show()
    }

    private fun exportSync() {
        promptPassphrase(
            "Export sync file",
            "Choose a passphrase (at least 8 characters). The file holds " +
                "bookmarks, history and session tabs — never the vault. " +
                "Anyone with the file and passphrase can open it."
        ) { passphrase ->
            saveSession()
            val libraryText = library.serialize()
            toast("Sealing sync file…")
            thread {
                try {
                    val blob = SyncBlob.seal(passphrase, libraryText)
                    runOnUiThread {
                        launchCreateDocument(
                            "mewpaw-sync.txt", "text/plain",
                            blob.toByteArray(Charsets.UTF_8))
                    }
                } catch (e: OutOfMemoryError) {
                    runOnUiThread { toast("Sync export needs more memory than this phone can give it") }
                } catch (e: Exception) {
                    logError("sync export: ${e.message}")
                    runOnUiThread { toast("Sync export failed: ${e.message}") }
                }
            }
        }
    }

    private fun importSync(blob: String) {
        promptPassphrase(
            "Import sync file",
            "Enter the passphrase for this sync file. It will be merged with " +
                "this device (newest wins; deletions win ties). The vault is " +
                "never included. A file sealed on desktop may take a while " +
                "to open on a phone."
        ) { passphrase ->
            toast("Opening sync file…")
            thread {
                try {
                    val libraryText = SyncBlob.open(passphrase, blob)
                    val incoming = Library.parse(libraryText)
                    runOnUiThread {
                        library.merge(incoming)
                        persistLibrary()
                        updateStar()
                        toast("Sync merged: ${library.liveBookmarks().size} bookmark(s), " +
                            "${library.liveHistory().size} history entr" +
                            if (library.liveHistory().size == 1) "y" else "ies")
                    }
                } catch (e: OutOfMemoryError) {
                    runOnUiThread { toast("This sync file needs more memory than this phone can give it. Try opening it on desktop instead.") }
                } catch (e: Exception) {
                    logError("sync import: ${e.message}")
                    runOnUiThread { toast("Sync import failed: ${e.message}") }
                }
            }
        }
    }

    // ---------------- Containers, shred, new identity ----------------
    private val containerLimitNote =
        "Honest limit: on Android, cookies and site storage are shared by the " +
            "whole browser engine, so containers organise tabs and drive " +
            "shredding but do not give desktop-style isolated storage."

    private fun showContainers() {
        val labels = containers.defs.map { def ->
            val tabCount = tabs.count { it.containerId == def.id }
            val siteCount = containers.hostsFor(def.id).size
            "● ${def.name} — $tabCount tab(s), $siteCount assigned site(s)"
        }.toTypedArray()
        AlertDialog.Builder(this).setTitle("Containers")
            .setMessage(containerLimitNote)
            .setItems(labels) { _, i -> showContainerActions(containers.defs[i]) }
            .setPositiveButton("Add custom") { _, _ ->
                promptText("New container", "Name", "") { name ->
                    val def = containers.addCustom(name)
                    if (def == null) {
                        toast("Give the container a name")
                    } else {
                        persistContainers()
                        toast("Container ${def.name} added")
                        showContainers()
                    }
                }
            }
            .setNegativeButton("Close", null).show()
    }

    private fun showContainerActions(def: ContainerDef) {
        val host = PawShield.hostOf(web().url ?: "")
        val items = arrayOf(
            "New tab in ${def.name}",
            "Open this page in ${def.name}",
            "Assign $host to ${def.name} (subdomains inherit)",
            "Shred ${def.name}…"
        )
        AlertDialog.Builder(this).setTitle("● ${def.name}")
            .setMessage(containerLimitNote)
            .setItems(items) { _, i ->
                when (i) {
                    0 -> newTab("https://example.org", containerId = def.id)
                    1 -> newTab(web().url ?: "https://example.org", containerId = def.id)
                    2 -> {
                        if (host.isEmpty()) {
                            toast("Open a web page first")
                        } else {
                            containers.assign(host, def.id)
                            curTab().containerId = def.id
                            persistContainers()
                            toast("$host now opens in ${def.name}; subdomains inherit")
                        }
                    }
                    3 -> confirmShredContainer(def)
                }
            }
            .setNegativeButton("Close", null).show()
    }

    private fun confirmShredSite() {
        val host = PawShield.hostOf(web().url ?: "")
        if (host.isEmpty()) {
            toast("Open a web page first")
            return
        }
        confirm(
            "Shred $host?",
            "This clears stored site data and cache for $host and removes it " +
                "from history.\n\nHonest limit: Android has no per-site cookie " +
                "delete, so cookies for $host cannot be removed on their own. " +
                "Use New Identity to remove all cookies.",
            "Shred site"
        ) {
            try {
                WebStorage.getInstance().deleteOrigin("https://$host")
                WebStorage.getInstance().deleteOrigin("http://$host")
            } catch (e: Exception) {
                logError("shred site storage: ${e.message}")
            }
            web().clearCache(true)
            web().clearFormData()
            val cleared = library.clearHistoryForHost(host, System.currentTimeMillis())
            persistLibrary()
            web().loadUrl("about:blank")
            toast("Shredded $host ($cleared history entr" +
                (if (cleared == 1) "y" else "ies") + " removed; cookies need New Identity)")
        }
    }

    private fun confirmShredContainer(def: ContainerDef) {
        confirm(
            "Shred ${def.name}?",
            "This closes every ${def.name} tab, removes its assigned sites " +
                "from history, clears their stored site data and cache, and " +
                "removes the site assignments. The container itself stays.\n\n" +
                containerLimitNote,
            "Shred container"
        ) {
            val now = System.currentTimeMillis()
            val hosts = containers.hostsFor(def.id).toMutableSet()
            // Close tabs in this container (from the end so indices stay valid).
            for (index in tabs.indices.reversed()) {
                if (tabs[index].containerId == def.id) {
                    PawShield.hostOf(tabs[index].web.url ?: "")
                        .takeIf { it.isNotEmpty() }?.let { hosts.add(it) }
                    if (tabs.size > 1) closeTab(index)
                    else tabs[index].web.loadUrl("about:blank")
                }
            }
            var cleared = 0
            for (host in hosts) {
                cleared += library.clearHistoryForHost(host, now)
                try {
                    WebStorage.getInstance().deleteOrigin("https://$host")
                    WebStorage.getInstance().deleteOrigin("http://$host")
                } catch (e: Exception) {
                    logError("shred container storage: ${e.message}")
                }
                containers.assign(host, "personal")
            }
            if (tabs.isNotEmpty()) web().clearCache(true)
            persistLibrary()
            persistContainers()
            saveSession()
            toast("Shredded ${def.name} ($cleared history entries removed)")
        }
    }

    private fun confirmNewIdentity() {
        confirm(
            "New Identity?",
            "This removes all cookies, site storage, cache, history and the " +
                "saved session, and closes all tabs. Bookmarks and the vault " +
                "are kept.",
            "Wipe and start fresh"
        ) {
            try {
                CookieManager.getInstance().removeAllCookies(null)
                CookieManager.getInstance().flush()
                WebStorage.getInstance().deleteAllData()
            } catch (e: Exception) {
                logError("new identity storage: ${e.message}")
            }
            val now = System.currentTimeMillis()
            library.clearHistory(0L, now)
            library.setSession(emptyList(), 0)
            for (tab in tabs) {
                tab.web.clearCache(true)
                tab.web.clearHistory()
                tab.web.destroy()
            }
            tabs.clear()
            blocked = 0
            persistLibrary()
            newTab("https://example.org")
            updateShield()
            toast("New Identity ready. Bookmarks and vault kept.")
        }
    }

    // ---------------- Fingerprint levels ----------------
    private fun fingerprintLevelFor(host: String): FingerprintLevel {
        val perSite = prefs().getString("fp_site_$host", null)
        if (perSite != null) return FingerprintLevel.fromName(perSite)
        return FingerprintLevel.fromName(prefs().getString("fp_global", null))
    }

    private fun showFingerprint() {
        val host = PawShield.hostOf(web().url ?: "")
        val global = FingerprintLevel.fromName(prefs().getString("fp_global", null))
        val perSite = prefs().getString("fp_site_$host", null)
        val items = arrayOf(
            "Everywhere: ${global.label}",
            "This site ($host): ${perSite?.let { FingerprintLevel.fromName(it).label } ?: "Default"}"
        )
        AlertDialog.Builder(this).setTitle("Fingerprint protection")
            .setMessage(
                "Standard: reduced user agent, do-not-track.\n" +
                    "Strong: per-site canvas/WebGL/audio noise, one language, " +
                    "hardware buckets, battery and sensors off.\n" +
                    "Maximum: canvas readback blocked, UTC time, pixel ratio 1, " +
                    "WebRTC off.\n\n" +
                    "Honest limits: injected protection can be detected by a " +
                    "determined site, request headers cannot be changed inside " +
                    "WebView, and full letterboxing is not possible on Android. " +
                    "Changes apply on the next page load.")
            .setItems(items) { _, i ->
                if (i == 0) chooseFingerprintLevel("Fingerprint everywhere") { level ->
                    prefs().edit().putString("fp_global", level.name).apply()
                    toast("Fingerprint everywhere: ${level.label} (next page load)")
                } else {
                    val choices = arrayOf("Default", "Standard", "Strong", "Maximum")
                    AlertDialog.Builder(this).setTitle("Fingerprint for $host")
                        .setItems(choices) { _, choice ->
                            val editor = prefs().edit()
                            when (choice) {
                                0 -> editor.remove("fp_site_$host")
                                1 -> editor.putString("fp_site_$host", "STANDARD")
                                2 -> editor.putString("fp_site_$host", "STRONG")
                                else -> editor.putString("fp_site_$host", "MAXIMUM")
                            }
                            editor.apply()
                            toast("Fingerprint for $host: ${choices[choice]} (next page load)")
                        }
                        .setNegativeButton("Cancel", null).show()
                }
            }
            .setNegativeButton("Close", null).show()
    }

    private fun chooseFingerprintLevel(title: String, onPick: (FingerprintLevel) -> Unit) {
        val levels = FingerprintLevel.values()
        AlertDialog.Builder(this).setTitle(title)
            .setItems(levels.map { it.label }.toTypedArray()) { _, i -> onPick(levels[i]) }
            .setNegativeButton("Cancel", null).show()
    }

    // ---------------- Extensions ----------------
    private val extensionLimitNote =
        "Extensions run content scripts only: background workers are not run, " +
            "extension storage is kept separate per extension and is never " +
            "exposed to pages, and extensions never see the vault. " +
            "Private tabs are off unless you allow an extension there."

    private fun extensionDir(id: String) = File(filesDir, "extensions/$id")

    private fun loadExtensions() {
        extensions.clear()
        try {
            val raw = prefs().getString("extensions_json", null) ?: return
            val array = JSONArray(raw)
            for (i in 0 until array.length()) {
                val obj = array.getJSONObject(i)
                val scripts = mutableListOf<ContentScriptDef>()
                val scriptArray = obj.optJSONArray("contentScripts") ?: JSONArray()
                for (j in 0 until scriptArray.length()) {
                    val script = scriptArray.getJSONObject(j)
                    scripts.add(ContentScriptDef(
                        jsonStringList(script.optJSONArray("matches")),
                        jsonStringList(script.optJSONArray("js")),
                        jsonStringList(script.optJSONArray("css"))))
                }
                val disabled = mutableSetOf<String>()
                disabled.addAll(jsonStringList(obj.optJSONArray("disabledSites")))
                extensions.add(ExtensionDef(
                    id = obj.optString("id"),
                    name = obj.optString("name"),
                    version = obj.optString("version"),
                    description = obj.optString("description"),
                    permissions = jsonStringList(obj.optJSONArray("permissions")),
                    hostPermissions = jsonStringList(obj.optJSONArray("hostPermissions")),
                    contentScripts = scripts,
                    popupFile = obj.optString("popup"),
                    optionsFile = obj.optString("options"),
                    enabled = obj.optBoolean("enabled", true),
                    allowPrivate = obj.optBoolean("allowPrivate", false),
                    disabledSites = disabled))
            }
        } catch (e: Exception) {
            extensions.clear()
        }
    }

    private fun jsonStringList(array: JSONArray?): List<String> {
        if (array == null) return emptyList()
        val out = mutableListOf<String>()
        for (i in 0 until array.length()) out.add(array.optString(i))
        return out
    }

    private fun saveExtensions() {
        try {
            val array = JSONArray()
            for (ext in extensions) {
                val scripts = JSONArray()
                for (script in ext.contentScripts) {
                    scripts.put(JSONObject()
                        .put("matches", JSONArray(script.matches))
                        .put("js", JSONArray(script.jsFiles))
                        .put("css", JSONArray(script.cssFiles)))
                }
                array.put(JSONObject()
                    .put("id", ext.id).put("name", ext.name)
                    .put("version", ext.version).put("description", ext.description)
                    .put("permissions", JSONArray(ext.permissions))
                    .put("hostPermissions", JSONArray(ext.hostPermissions))
                    .put("contentScripts", scripts)
                    .put("popup", ext.popupFile).put("options", ext.optionsFile)
                    .put("enabled", ext.enabled).put("allowPrivate", ext.allowPrivate)
                    .put("disabledSites", JSONArray(ext.disabledSites.toList())))
            }
            prefs().edit().putString("extensions_json", array.toString()).apply()
        } catch (e: Exception) {
            logError("save extensions: ${e.message}")
        }
    }

    private fun showExtensions() {
        val labels = extensions.map {
            "${if (it.enabled) "●" else "○"} ${it.name} ${it.version}" +
                if (it.allowPrivate) " (allowed in private)" else ""
        }.toTypedArray()
        AlertDialog.Builder(this).setTitle("Extensions (${extensions.size})")
            .setMessage(extensionLimitNote)
            .setItems(labels) { _, i -> showExtensionDetail(extensions[i]) }
            .setPositiveButton("Install from zip") { _, _ -> launchOpenDocument("extension") }
            .setNeutralButton("Install sample") { _, _ -> installSampleExtension() }
            .setNegativeButton("Close", null).show()
    }

    private fun permissionSummary(ext: ExtensionDef): String {
        val lines = mutableListOf<String>()
        for (permission in ext.permissions) {
            val (text, sensitive) = ExtensionPermissions.describe(permission)
            lines.add((if (sensitive) "⚠ " else "• ") + text)
        }
        for (host in ext.hostPermissions) {
            val (text, sensitive) = ExtensionPermissions.describeHost(host)
            lines.add((if (sensitive) "⚠ " else "• ") + text)
        }
        for (script in ext.contentScripts) {
            for (pattern in script.matches) {
                val (text, sensitive) = ExtensionPermissions.describeHost(pattern)
                lines.add((if (sensitive) "⚠ " else "• ") + text)
            }
        }
        if (lines.isEmpty()) lines.add("• No special permissions")
        return lines.distinct().joinToString("\n")
    }

    private fun showExtensionDetail(ext: ExtensionDef) {
        val host = PawShield.hostOf(web().url ?: "")
        val siteOn = host.isNotEmpty() && host !in ext.disabledSites
        val items = arrayOf(
            if (ext.enabled) "Disable" else "Enable",
            "Allow in private tabs: ${if (ext.allowPrivate) "ON" else "OFF"} (tap to change)",
            "Run on $host: ${if (siteOn) "ON" else "OFF"} (tap to change)",
            "Open popup",
            "Open options",
            "Remove extension"
        )
        AlertDialog.Builder(this).setTitle("${ext.name} ${ext.version}")
            .setMessage(ext.description + "\n\nIt can:\n" + permissionSummary(ext) +
                "\n\n" + extensionLimitNote)
            .setItems(items) { _, i ->
                when (i) {
                    0 -> { ext.enabled = !ext.enabled; saveExtensions()
                        toast("${ext.name} ${if (ext.enabled) "enabled" else "disabled"}") }
                    1 -> { ext.allowPrivate = !ext.allowPrivate; saveExtensions()
                        toast("${ext.name} in private tabs: ${if (ext.allowPrivate) "allowed" else "off"}") }
                    2 -> {
                        if (host.isEmpty()) toast("Open a web page first")
                        else {
                            if (siteOn) ext.disabledSites.add(host)
                            else ext.disabledSites.remove(host)
                            saveExtensions()
                            toast("${ext.name} on $host: ${if (siteOn) "off" else "on"}")
                        }
                    }
                    3 -> showExtensionPage(ext, ext.popupFile, "popup")
                    4 -> showExtensionPage(ext, ext.optionsFile, "options")
                    5 -> confirm("Remove ${ext.name}?",
                        "Its files and its separate storage will be deleted.",
                        "Remove") {
                        extensions.remove(ext)
                        extensionDir(ext.id).deleteRecursively()
                        getSharedPreferences("ext_${ext.id}", MODE_PRIVATE)
                            .edit().clear().apply()
                        saveExtensions()
                        toast("${ext.name} removed")
                    }
                }
            }
            .setNegativeButton("Close", null).show()
    }

    private fun showExtensionPage(ext: ExtensionDef, fileName: String, kind: String) {
        if (fileName.isEmpty()) {
            toast("${ext.name} has no $kind page")
            return
        }
        val file = File(extensionDir(ext.id), fileName)
        if (!file.exists()) {
            toast("That $kind page is missing")
            return
        }
        val page = WebView(this).apply {
            settings.javaScriptEnabled = false
            settings.allowFileAccess = false
            settings.allowContentAccess = false
            loadDataWithBaseURL("about:blank", file.readText(), "text/html", "utf-8", null)
        }
        AlertDialog.Builder(this).setTitle("${ext.name} $kind")
            .setView(page)
            .setPositiveButton("Close", null).show()
    }

    private fun installExtensionZip(bytes: ByteArray) {
        try {
            val files = linkedMapOf<String, ByteArray>()
            var total = 0
            ZipInputStream(ByteArrayInputStream(bytes)).use { zip ->
                var entry = zip.nextEntry
                while (entry != null) {
                    val name = entry.name.replace('\\', '/')
                    if (!entry.isDirectory && !name.contains("..")) {
                        val data = zip.readBytes()
                        total += data.size
                        if (total > 10 * 1024 * 1024) {
                            throw IllegalStateException("Extension is too large")
                        }
                        files[name] = data
                    }
                    entry = zip.nextEntry
                }
            }
            val manifestKey = files.keys.firstOrNull { it == "manifest.json" }
                ?: files.keys.firstOrNull { it.endsWith("/manifest.json") }
                ?: throw IllegalStateException("No manifest.json in that zip")
            val prefix = manifestKey.removeSuffix("manifest.json")
            val manifest = JSONObject(String(files[manifestKey]!!, Charsets.UTF_8))
            val name = manifest.optString("name", "Unnamed extension")
            val scripts = mutableListOf<ContentScriptDef>()
            val scriptArray = manifest.optJSONArray("content_scripts") ?: JSONArray()
            for (i in 0 until scriptArray.length()) {
                val script = scriptArray.getJSONObject(i)
                scripts.add(ContentScriptDef(
                    jsonStringList(script.optJSONArray("matches")),
                    jsonStringList(script.optJSONArray("js")),
                    jsonStringList(script.optJSONArray("css"))))
            }
            val popup = manifest.optJSONObject("action")?.optString("default_popup", "")
                ?.ifEmpty { manifest.optJSONObject("browser_action")
                    ?.optString("default_popup", "") ?: "" } ?: ""
            val options = manifest.optString("options_page", "").ifEmpty {
                manifest.optJSONObject("options_ui")?.optString("page", "") ?: ""
            }
            val id = name.lowercase().replace(Regex("[^a-z0-9]+"), "-").trim('-')
                .ifEmpty { "extension" }
            val ext = ExtensionDef(
                id = id, name = name,
                version = manifest.optString("version", ""),
                description = manifest.optString("description", ""),
                permissions = jsonStringList(manifest.optJSONArray("permissions")),
                hostPermissions = jsonStringList(manifest.optJSONArray("host_permissions")),
                contentScripts = scripts,
                popupFile = popup, optionsFile = options)
            AlertDialog.Builder(this).setTitle("Install ${ext.name}?")
                .setMessage("It can:\n" + permissionSummary(ext) + "\n\n" +
                    extensionLimitNote)
                .setPositiveButton("Install") { _, _ ->
                    val dir = extensionDir(ext.id)
                    dir.deleteRecursively()
                    dir.mkdirs()
                    for ((path, data) in files) {
                        if (!path.startsWith(prefix)) continue
                        val relative = path.removePrefix(prefix)
                        if (relative.isEmpty() || relative.contains("..")) continue
                        val out = File(dir, relative)
                        out.parentFile?.mkdirs()
                        out.writeBytes(data)
                    }
                    extensions.removeAll { it.id == ext.id }
                    extensions.add(ext)
                    // Isolated per-extension storage; never exposed to pages.
                    getSharedPreferences("ext_${ext.id}", MODE_PRIVATE).edit()
                        .putLong("installed", System.currentTimeMillis()).apply()
                    saveExtensions()
                    toast("${ext.name} installed")
                }
                .setNegativeButton("Cancel", null).show()
        } catch (e: Exception) {
            logError("extension install: ${e.message}")
            toast("Could not install that extension: ${e.message}")
        }
    }

    private fun installSampleExtension() {
        val ext = ExtensionDef(
            id = "mewpaw-sample-note",
            name = "MewPaw Sample Note",
            version = "1.0",
            description = "Bundled sample: adds a small MewPaw note badge to pages.",
            permissions = listOf("storage"),
            hostPermissions = listOf("*://*/*"),
            contentScripts = listOf(ContentScriptDef(
                listOf("*://*/*"), listOf("sample.js"), listOf("sample.css"))),
            popupFile = "popup.html", optionsFile = "")
        val dir = extensionDir(ext.id)
        dir.mkdirs()
        File(dir, "manifest.json").writeText(
            "{\"name\":\"MewPaw Sample Note\",\"version\":\"1.0\"," +
                "\"description\":\"Bundled sample extension.\"," +
                "\"permissions\":[\"storage\"],\"host_permissions\":[\"*://*/*\"]," +
                "\"content_scripts\":[{\"matches\":[\"*://*/*\"]," +
                "\"js\":[\"sample.js\"],\"css\":[\"sample.css\"]}]," +
                "\"action\":{\"default_popup\":\"popup.html\"}}")
        File(dir, "sample.js").writeText(
            "(function(){try{if(document.getElementById('mewpaw-sample-note'))return;" +
                "var d=document.createElement('div');d.id='mewpaw-sample-note';" +
                "d.textContent='MewPaw sample note';document.body.appendChild(d);}catch(e){}})();")
        File(dir, "sample.css").writeText(
            "#mewpaw-sample-note{position:fixed;right:12px;bottom:12px;z-index:2147483647;" +
                "background:#0D1117;color:#F3F4F6;border:1px solid #8B5CF6;" +
                "border-radius:999px;padding:6px 12px;font:13px sans-serif;}")
        File(dir, "popup.html").writeText(
            "<html><body style=\"font-family:sans-serif;background:#0D1117;color:#F3F4F6\">" +
                "<h3>MewPaw Sample Note</h3><p>This sample adds a small badge to pages. " +
                "Background workers are not run on Android.</p></body></html>")
        extensions.removeAll { it.id == ext.id }
        extensions.add(ext)
        getSharedPreferences("ext_${ext.id}", MODE_PRIVATE).edit()
            .putLong("installed", System.currentTimeMillis()).apply()
        saveExtensions()
        toast("Sample extension installed — reload a page to see its badge")
    }

    private fun injectExtensions(view: WebView, url: String, tab: Tab) {
        for (ext in extensions) {
            if (!ext.runsOn(url, tab.isPrivate)) continue
            for (script in ext.contentScripts) {
                if (script.matches.none { MatchPatterns.matches(it, url) }) continue
                for (cssFile in script.cssFiles) {
                    val file = File(extensionDir(ext.id), cssFile)
                    if (!file.exists()) continue
                    try {
                        val css = JSONObject.quote(file.readText())
                        view.evaluateJavascript(
                            "(function(){try{var s=document.createElement('style');" +
                                "s.textContent=$css;document.head.appendChild(s);}catch(e){}})();",
                            null)
                    } catch (e: Exception) {
                        logError("extension css ${ext.id}: ${e.message}")
                    }
                }
                for (jsFile in script.jsFiles) {
                    val file = File(extensionDir(ext.id), jsFile)
                    if (!file.exists()) continue
                    try {
                        view.evaluateJavascript(file.readText(), null)
                    } catch (e: Exception) {
                        logError("extension js ${ext.id}: ${e.message}")
                    }
                }
            }
        }
    }

    // ---------------- Backup, PIN, erase ----------------
    private fun showBackupPin() {
        val pinSet = prefs().contains("pin_hash")
        val items = arrayOf(
            "Export backup (zip)",
            if (pinSet) "Change PIN" else "Set PIN (optional, off by default)",
            "Remove PIN",
            "Erase all MewPaw data…"
        )
        AlertDialog.Builder(this).setTitle("Backup & PIN")
            .setMessage(
                "Backups hold bookmarks, history and settings. Passwords are " +
                    "not exported on mobile — the vault stays on this device.\n\n" +
                    "A PIN protects Erase inside MewPaw. Honest limit: Android " +
                    "cannot be stopped from uninstalling the app, so the PIN " +
                    "cannot block uninstall.")
            .setItems(items) { _, i ->
                when (i) {
                    0 -> exportBackup()
                    1 -> setPinFlow()
                    2 -> removePinFlow()
                    3 -> eraseFlow()
                }
            }
            .setNegativeButton("Close", null).show()
    }

    private fun exportBackup() {
        try {
            val bookmarksJson = JSONArray()
            for (b in library.liveBookmarks()) {
                bookmarksJson.put(JSONObject()
                    .put("id", b.id).put("url", b.url).put("title", b.title)
                    .put("folder", b.folder).put("created", b.created))
            }
            val historyJson = JSONArray()
            for (h in library.liveHistory()) {
                historyJson.put(JSONObject()
                    .put("url", h.url).put("title", h.title)
                    .put("visited", h.visited).put("count", h.count))
            }
            val libraryJson = JSONObject()
                .put("bookmarks", bookmarksJson).put("history", historyJson)
            val settingsJson = JSONObject()
                .put("theme", theme.name)
                .put("fingerprintGlobal",
                    FingerprintLevel.fromName(prefs().getString("fp_global", null)).name)
                .put("containers", containers.encode())
            val readme = "MewPaw backup\n" +
                "Browse safe. Stay private.\n\n" +
                "Contents:\n" +
                "- bookmarks.html: import via Library > Import bookmarks (HTML).\n" +
                "- library.json: bookmarks and history as JSON.\n" +
                "- settings.json: theme, fingerprint level and containers.\n\n" +
                "Passwords are NOT in this backup. On mobile the vault stays " +
                "on the device and is never exported.\n\n" +
                "To move to another device, prefer Library > Export sync file: " +
                "it is passphrase-encrypted and merges cleanly.\n"
            val out = ByteArrayOutputStream()
            ZipOutputStream(out).use { zip ->
                fun add(name: String, text: String) {
                    zip.putNextEntry(ZipEntry(name))
                    zip.write(text.toByteArray(Charsets.UTF_8))
                    zip.closeEntry()
                }
                add("bookmarks.html", library.exportBookmarksHtml())
                add("library.json", libraryJson.toString(2))
                add("settings.json", settingsJson.toString(2))
                add("README.txt", readme)
            }
            launchCreateDocument("mewpaw-backup.zip", "application/zip", out.toByteArray())
        } catch (e: Exception) {
            logError("backup export: ${e.message}")
            toast("Backup failed: ${e.message}")
        }
    }

    private fun pinHash(pin: String, salt: ByteArray): ByteArray =
        Crypto.argon2id(pin.toByteArray(Charsets.UTF_8), salt, 1, 16 * 1024, 32)

    private fun verifyPin(pin: String, onResult: (Boolean) -> Unit) {
        val saltB64 = prefs().getString("pin_salt", null)
        val hashB64 = prefs().getString("pin_hash", null)
        if (saltB64 == null || hashB64 == null) {
            onResult(false)
            return
        }
        thread {
            val ok = try {
                val salt = Base64.decode(saltB64, Base64.NO_WRAP)
                val expected = Base64.decode(hashB64, Base64.NO_WRAP)
                val actual = pinHash(pin, salt)
                var diff = expected.size xor actual.size
                for (i in 0 until minOf(expected.size, actual.size)) {
                    diff = diff or (expected[i].toInt() xor actual[i].toInt())
                }
                diff == 0
            } catch (e: Exception) {
                logError("pin verify: ${e.message}")
                false
            }
            runOnUiThread { onResult(ok) }
        }
    }

    private fun promptPin(title: String, onOk: (String) -> Unit) {
        promptText(title, "PIN (4–16 digits)", "", password = true, numeric = true) { pin ->
            if (!ParityHelpers.isValidPin(pin)) {
                toast("PIN must be 4–16 digits")
            } else {
                onOk(pin)
            }
        }
    }

    private fun setPinFlow() {
        val storeNewPin = {
            promptPin("Set PIN") { pin ->
                thread {
                    try {
                        val salt = ByteArray(16)
                        SecureRandom().nextBytes(salt)
                        val hash = pinHash(pin, salt)
                        runOnUiThread {
                            prefs().edit()
                                .putString("pin_salt",
                                    Base64.encodeToString(salt, Base64.NO_WRAP))
                                .putString("pin_hash",
                                    Base64.encodeToString(hash, Base64.NO_WRAP))
                                .apply()
                            toast("PIN set. It protects Erase inside MewPaw.")
                        }
                    } catch (e: Exception) {
                        logError("pin set: ${e.message}")
                        runOnUiThread { toast("Could not set PIN: ${e.message}") }
                    }
                }
            }
        }
        if (prefs().contains("pin_hash")) {
            promptPin("Enter current PIN") { current ->
                verifyPin(current) { ok ->
                    if (ok) storeNewPin() else toast("Wrong PIN")
                }
            }
        } else {
            storeNewPin()
        }
    }

    private fun removePinFlow() {
        if (!prefs().contains("pin_hash")) {
            toast("No PIN is set")
            return
        }
        promptPin("Enter PIN to remove it") { pin ->
            verifyPin(pin) { ok ->
                if (ok) {
                    prefs().edit().remove("pin_salt").remove("pin_hash").apply()
                    toast("PIN removed")
                } else {
                    toast("Wrong PIN")
                }
            }
        }
    }

    private fun eraseFlow() {
        val confirmErase = {
            confirm(
                "Erase all MewPaw data?",
                "This deletes bookmarks, history, session, containers, " +
                    "extensions, downloads in quarantine, settings and the " +
                    "vault on this device, and clears cookies, site storage " +
                    "and cache. It cannot be undone.\n\n" +
                    "Honest limit: the PIN cannot block uninstalling MewPaw " +
                    "from Android settings.",
                "Erase everything"
            ) { eraseAllData() }
        }
        if (prefs().contains("pin_hash")) {
            promptPin("Enter PIN to erase") { pin ->
                verifyPin(pin) { ok ->
                    if (ok) confirmErase() else toast("Wrong PIN — nothing erased")
                }
            }
        } else {
            confirmErase()
        }
    }

    private fun eraseAllData() {
        try {
            CookieManager.getInstance().removeAllCookies(null)
            CookieManager.getInstance().flush()
            WebStorage.getInstance().deleteAllData()
        } catch (e: Exception) {
            logError("erase storage: ${e.message}")
        }
        for (tab in tabs) {
            try {
                tab.web.clearCache(true)
                tab.web.clearHistory()
            } catch (e: Exception) {
                // Keep erasing.
            }
            tab.web.destroy()
        }
        tabs.clear()
        try {
            filesDir.listFiles()?.forEach { it.deleteRecursively() }
            cacheDir.listFiles()?.forEach { it.deleteRecursively() }
        } catch (e: Exception) {
            logError("erase files: ${e.message}")
        }
        prefs().edit().clear().apply()
        for (ext in extensions) {
            getSharedPreferences("ext_${ext.id}", MODE_PRIVATE).edit().clear().apply()
        }
        library = Library()
        containers = Containers()
        extensions.clear()
        errorLog = ErrorLog()
        blocked = 0
        themeIndex = 0
        recreateBarsAfterErase()
        toast("All MewPaw data erased")
    }

    private fun recreateBarsAfterErase() {
        // Tabs were destroyed; start one fresh tab, then recolour the chrome.
        newTab("https://example.org")
        recreateBars()
        updateShield()
    }

    // ---------------- Report a problem ----------------
    private fun appVersion(): String = try {
        @Suppress("DEPRECATION")
        packageManager.getPackageInfo(packageName, 0).versionName ?: "0.2.1"
    } catch (e: Exception) {
        "0.2.1"
    }

    private fun buildReport(includeSite: Boolean): String {
        val site = web().url ?: ""
        val raw = buildString {
            append("MewPaw problem report\n")
            append("Version: ").append(appVersion()).append("\n")
            append("Android: ").append(Build.VERSION.RELEASE)
                .append(" (SDK ").append(Build.VERSION.SDK_INT).append(")\n")
            append("Device: ").append(Build.MANUFACTURER).append(" ")
                .append(Build.MODEL).append("\n")
            append("Theme: ").append(theme.name).append("\n")
            append("Tabs: ").append(tabs.size)
                .append(" (private: ").append(tabs.count { it.isPrivate }).append(")\n")
            append("Trackers blocked this session: ").append(blocked).append("\n")
            if (includeSite && site.isNotEmpty()) {
                append("Current site: ").append(site).append("\n")
            }
            append("\nWhat happened (please describe):\n\n\n")
            append("Recent in-app errors:\n")
            append(if (errorLog.isEmpty()) "(none recorded)" else errorLog.text())
            append("\n")
        }
        return Redact.redact(raw, includeUrls = includeSite)
    }

    private fun captureScreenshot(): File? {
        return try {
            val view = web()
            val width = maxOf(view.width, 1)
            val height = maxOf(view.height, 1)
            val bitmap = Bitmap.createBitmap(width, height, Bitmap.Config.ARGB_8888)
            view.draw(Canvas(bitmap))
            val file = File(cacheDir, "report-screenshot.png")
            file.outputStream().use { bitmap.compress(Bitmap.CompressFormat.PNG, 100, it) }
            file
        } catch (e: Exception) {
            logError("screenshot: ${e.message}")
            null
        }
    }

    private fun showReport() {
        val layout = LinearLayout(this).apply {
            orientation = LinearLayout.VERTICAL
            setPadding(dp(16), dp(8), dp(16), dp(8))
        }
        layout.addView(label(
            "Check and edit this report before anything is sent. Site " +
                "addresses, emails, tokens and file paths are removed unless " +
                "you opt in below. Nothing is sent until you press submit on " +
                "the form that opens; no token is stored.",
            13f, theme.text))
        val editor = EditText(this).apply {
            setText(buildReport(includeSite = false))
            minLines = 8
            gravity = Gravity.TOP
            inputType = InputType.TYPE_CLASS_TEXT or
                InputType.TYPE_TEXT_FLAG_MULTI_LINE
        }
        layout.addView(editor)
        val includeSite = CheckBox(this).apply {
            text = "Include current site address"
            isChecked = false
            setOnCheckedChangeListener { _, checked ->
                editor.setText(buildReport(includeSite = checked))
            }
        }
        layout.addView(includeSite)
        val attachShot = CheckBox(this).apply {
            text = "Attach screenshot (you attach it manually on the form)"
            isChecked = false
        }
        layout.addView(attachShot)
        val consent = CheckBox(this).apply {
            text = "I agree to open a prefilled issue form with this report"
            isChecked = false
        }
        layout.addView(consent)
        val scroll = ScrollView(this).apply { addView(layout) }
        val dialog = AlertDialog.Builder(this).setTitle("Report a problem")
            .setView(scroll)
            .setPositiveButton("Open issue form", null)
            .setNeutralButton("Copy report", null)
            .setNegativeButton("Cancel", null)
            .create()
        dialog.setOnShowListener {
            dialog.getButton(AlertDialog.BUTTON_NEUTRAL).setOnClickListener {
                val clipboard = getSystemService(CLIPBOARD_SERVICE) as ClipboardManager
                clipboard.setPrimaryClip(
                    ClipData.newPlainText("MewPaw report", editor.text.toString()))
                toast("Report copied")
            }
            dialog.getButton(AlertDialog.BUTTON_POSITIVE).setOnClickListener {
                if (!consent.isChecked) {
                    toast("Please tick the consent box first")
                    return@setOnClickListener
                }
                var body = editor.text.toString()
                if (attachShot.isChecked) {
                    val shot = captureScreenshot()
                    body += if (shot != null) {
                        "\n\n[Screenshot saved on device as report-screenshot.png — " +
                            "please attach it manually on this form.]"
                    } else {
                        "\n\n[Screenshot could not be captured.]"
                    }
                }
                if (body.length > 6000) {
                    body = body.substring(0, 6000) + "\n\n[Report truncated to fit the form. " +
                        "Use Copy report for the full text.]"
                }
                val title = Uri.encode("MewPaw Android problem report (${appVersion()})")
                val url = "https://github.com/ymmiah/MewPaw/issues/new" +
                    "?title=$title&body=" + Uri.encode(body)
                try {
                    startActivity(Intent(Intent.ACTION_VIEW, Uri.parse(url)))
                    toast("Form opened — nothing is sent until you press submit there")
                    dialog.dismiss()
                } catch (e: Exception) {
                    logError("report open: ${e.message}")
                    // Share-sheet fallback with the same text.
                    try {
                        startActivity(Intent.createChooser(
                            Intent(Intent.ACTION_SEND).apply {
                                type = "text/plain"
                                putExtra(Intent.EXTRA_TEXT, body)
                            }, "Share report"))
                        dialog.dismiss()
                    } catch (e2: Exception) {
                        toast("Could not open the form — use Copy report instead")
                    }
                }
            }
        }
        dialog.show()
    }

    // ---- Downloads quarantine ----
    private fun downloadToQuarantine(url: String, mime: String?) {
        toast("Download held in quarantine for checking…")
        thread {
            try {
                if (DownloadGuard.downloadUrlBlocked(url)) {
                    runOnUiThread { toast("Download refused: private/local address") }
                    return@thread
                }
                val name = DownloadGuard.sanitizeFileName(
                    Uri.parse(url).lastPathSegment?.substringAfterLast('/') ?: "download.bin")
                val dir = File(filesDir, "quarantine").apply { mkdirs() }
                val file = DownloadGuard.containedFile(dir, name)
                URL(url).openStream().use { input -> file.outputStream().use { input.copyTo(it) } }
                val head = file.inputStream().use { val all = it.readBytes(); all.copyOf(minOf(4096, all.size)) }
                val verdict = PawShield.downloadVerdict(file.name, head)
                val sha = MessageDigest.getInstance("SHA-256").digest(file.readBytes())
                    .joinToString("") { "%02x".format(it) }
                runOnUiThread {
                    AlertDialog.Builder(this).setTitle("Download checked")
                        .setMessage("${file.name}\nVerdict: $verdict\nSHA-256: $sha\n" +
                            "Publisher signature: not verified (labelled).")
                        .setPositiveButton("Release") { _, _ ->
                            val out = File(getExternalFilesDir(null), file.name)
                            if (out.exists()) toast("File already exists — not overwritten")
                            else { file.copyTo(out); file.delete(); toast("Saved to ${out.name}") }
                        }
                        .setNegativeButton("Delete") { _, _ -> file.delete() }
                        .setNeutralButton("Keep in quarantine", null).show()
                }
            } catch (e: Exception) {
                logError("download: ${e.message}")
                runOnUiThread { toast("Download failed: ${e.message}") }
            }
        }
    }

    private fun showDownloads() {
        val dir = File(filesDir, "quarantine")
        val files = dir.listFiles()?.filter { it.isFile } ?: emptyList()
        if (files.isEmpty()) {
            AlertDialog.Builder(this).setTitle("Quarantine")
                .setMessage("No held downloads.")
                .setPositiveButton("OK", null).show()
            return
        }
        AlertDialog.Builder(this).setTitle("Quarantine")
            .setItems(files.map { it.name }.toTypedArray()) { _, which ->
                showQuarantineVerdict(files[which])
            }
            .setNegativeButton("Close", null).show()
    }

    private fun showQuarantineVerdict(file: File) {
        if (!file.isFile ||
            !DownloadGuard.isDirectChildOf(File(filesDir, "quarantine"), file)) {
            toast("Refused: not a quarantined download")
            return
        }
        thread {
            try {
                val digest = MessageDigest.getInstance("SHA-256")
                var head = ByteArray(0)
                file.inputStream().use { input ->
                    val buf = ByteArray(256 * 1024)
                    var first = true
                    while (true) {
                        val n = input.read(buf)
                        if (n < 0) break
                        if (first) { head = buf.copyOf(minOf(n, 8192)); first = false }
                        digest.update(buf, 0, n)
                    }
                }
                val sha = digest.digest().joinToString("") { "%02x".format(it) }
                val finding = try { DlCore.nativeMagicFinding(file.name, head) } catch (_: Exception) { "" }
                val verdict = if (finding.isEmpty()) PawShield.downloadVerdict(file.name, head) else finding
                runOnUiThread {
                    AlertDialog.Builder(this).setTitle("Download checked")
                        .setMessage("${file.name}\nVerdict: $verdict\nSHA-256: $sha\n" +
                            "Publisher signature: not verified (labelled).")
                        .setPositiveButton("Release") { _, _ ->
                            val outDir = getExternalFilesDir(null) ?: filesDir
                            val outName = DownloadStore.uniqueName(outDir, file.name)
                            val out = File(outDir, outName)
                            file.copyTo(out, overwrite = false)
                            file.delete()
                            toast("Saved to ${out.name}")
                        }
                        .setNegativeButton("Delete") { _, _ -> file.delete() }
                        .setNeutralButton("Keep in quarantine", null).show()
                }
            } catch (e: Exception) {
                logError("quarantine: ${e.message}")
                runOnUiThread { toast("Could not check ${file.name}") }
            }
        }
    }

    // ---- Vault: AES-GCM key in keystore, biometric unlock ----
    private fun vaultKey(): SecretKey {
        val ks = KeyStore.getInstance("AndroidKeyStore").apply { load(null) }
        (ks.getEntry("mewpaw-vault", null) as? KeyStore.SecretKeyEntry)?.let { return it.secretKey }
        val gen = KeyGenerator.getInstance(KeyProperties.KEY_ALGORITHM_AES, "AndroidKeyStore")
        gen.init(KeyGenParameterSpec.Builder("mewpaw-vault",
            KeyProperties.PURPOSE_ENCRYPT or KeyProperties.PURPOSE_DECRYPT)
            .setBlockModes(KeyProperties.BLOCK_MODE_GCM)
            .setEncryptionPaddings(KeyProperties.ENCRYPTION_PADDING_NONE).build())
        return gen.generateKey()
    }

    private fun unlockVault() {
        val prompt = BiometricPrompt.Builder(this)
            .setTitle("Unlock MewPaw vault")
            .setSubtitle("Secrets never leave this device or reach the page/model")
            .setNegativeButton("Cancel", mainExecutor) { _, _ -> }
            .build()
        prompt.authenticate(CancellationSignal(), mainExecutor,
            object : BiometricPrompt.AuthenticationCallback() {
                override fun onAuthenticationSucceeded(result: BiometricPrompt.AuthenticationResult) {
                    showVault()
                }
                override fun onAuthenticationError(code: Int, msg: CharSequence) {
                    toast("Vault locked: $msg")
                }
            })
    }

    private fun showVault() {
        val file = File(filesDir, "vault.txt")
        val entries = if (file.exists()) decryptVault(file.readText()) else ""
        val input = EditText(this).apply { hint = "site | username | password" }
        AlertDialog.Builder(this).setTitle("Vault")
            .setMessage(if (entries.isEmpty()) "No entries yet." else entries)
            .setView(input)
            .setPositiveButton("Add entry") { _, _ ->
                val updated = (entries + "\n" + input.text).trim()
                file.writeText(encryptVault(updated)); toast("Saved encrypted")
            }
            .setNegativeButton("Lock", null).show()
    }

    private fun encryptVault(plain: String): String {
        val cipher = Cipher.getInstance("AES/GCM/NoPadding")
        cipher.init(Cipher.ENCRYPT_MODE, vaultKey())
        val ct = cipher.doFinal(plain.toByteArray())
        return Base64.encodeToString(cipher.iv, Base64.NO_WRAP) + ":" +
            Base64.encodeToString(ct, Base64.NO_WRAP)
    }

    private fun decryptVault(data: String): String = try {
        val (iv, ct) = data.split(":")
        val cipher = Cipher.getInstance("AES/GCM/NoPadding")
        cipher.init(Cipher.DECRYPT_MODE, vaultKey(),
            GCMParameterSpec(128, Base64.decode(iv, Base64.NO_WRAP)))
        String(cipher.doFinal(Base64.decode(ct, Base64.NO_WRAP)))
    } catch (e: Exception) {
        logError("vault decrypt failed")
        ""
    }

    @Deprecated("Deprecated in Java")
    override fun onBackPressed() {
        if (tabs.isNotEmpty() && web().canGoBack()) web().goBack()
        else super.onBackPressed()
    }

    companion object {
        private const val REQ_CREATE = 4101
        private const val REQ_OPEN = 4102
    }
}
