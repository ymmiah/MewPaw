package com.mewlith.mewpaw

import android.app.Activity
import android.app.AlertDialog
import android.content.Intent
import android.graphics.Color
import android.graphics.Typeface
import android.graphics.drawable.GradientDrawable
import android.hardware.biometrics.BiometricPrompt
import android.net.Uri
import android.os.Bundle
import android.os.CancellationSignal
import android.security.keystore.KeyGenParameterSpec
import android.security.keystore.KeyProperties
import android.util.Base64
import android.view.Gravity
import android.view.View
import android.view.ViewGroup
import android.view.inputmethod.EditorInfo
import android.webkit.*
import android.widget.*
import java.io.File
import java.net.URL
import java.security.KeyStore
import java.security.MessageDigest
import javax.crypto.Cipher
import javax.crypto.KeyGenerator
import javax.crypto.SecretKey
import javax.crypto.spec.GCMParameterSpec
import kotlin.concurrent.thread

/** MewPaw Android shell. Same design/tokens/logo/icons/silk as desktop. */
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

    private lateinit var root: LinearLayout
    private lateinit var topBar: LinearLayout
    private lateinit var bottomBar: LinearLayout
    private lateinit var address: EditText
    private lateinit var shieldBtn: Button
    private lateinit var askPill: Button
    private lateinit var webHolder: FrameLayout
    private val tabs = mutableListOf<WebView>()
    private var current = 0
    private var blocked = 0
    private var trackingOn = true
    private val proceededHosts = mutableSetOf<String>()
    private val iconViews = mutableListOf<ImageButton>()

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

    override fun onCreate(savedInstanceState: Bundle?) {
        super.onCreate(savedInstanceState)
        themeIndex = getSharedPreferences("mewpaw", MODE_PRIVATE).getInt("theme", 0)
        root = LinearLayout(this).apply { orientation = LinearLayout.VERTICAL }
        buildTopBar(); buildAskPill()
        webHolder = FrameLayout(this).apply {
            layoutParams = LinearLayout.LayoutParams(
                ViewGroup.LayoutParams.MATCH_PARENT, 0, 1f)
        }
        root.addView(webHolder)
        buildBottomBar()
        setContentView(root)
        newTab(intent?.data?.toString() ?: "https://example.org")
        applyTheme()
    }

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
        }
        topBar.addView(address)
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
        item(R.drawable.ic_share, "Share") { share() }
        item(R.drawable.ic_shield, "PawShield") { showPawShield() }
        item(R.drawable.ic_more, "More") { showMore() }
        root.addView(bottomBar)
    }

    private fun applyTheme() {
        val t = theme
        root.setBackgroundColor(t.bg); topBar.setBackgroundColor(t.bg)
        bottomBar.setBackgroundColor(t.panel)
        address.background = pill(t.panel, t.border); address.setTextColor(t.text)
        address.setHintTextColor(t.muted)
        shieldBtn.background = pill(t.accent, t.accent); shieldBtn.setTextColor(Color.WHITE)
        askPill.background = pill(t.panel, t.accent); askPill.setTextColor(t.accent2)
        // Icons change colour with the theme.
        iconViews.forEach { it.setColorFilter(t.accent2) }
        tabs.forEach { applySilk(it) }
        getSharedPreferences("mewpaw", MODE_PRIVATE).edit().putInt("theme", themeIndex).apply()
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

    private fun web(): WebView = tabs[current]

    private fun newTab(url: String) {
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
            override fun onPageFinished(view: WebView, url: String) {
                if (view == web()) address.setText(url)
                // Cosmetic hiding for known ad containers.
                view.evaluateJavascript(
                    "document.querySelectorAll('[class*=ad-banner],[id*=google_ads],.adsbygoogle')" +
                    ".forEach(e=>e.style.display='none')", null)
            }
            override fun onReceivedSslError(view: WebView, handler: SslErrorHandler, error: android.net.http.SslError) {
                handler.cancel() // never bypass certificate errors
                toast("Certificate problem — page blocked by PawShield")
            }
        }
        w.webChromeClient = object : WebChromeClient() {
            override fun onPermissionRequest(request: PermissionRequest) = request.deny()
        }
        w.setDownloadListener { url, _, _, mime, _ -> downloadToQuarantine(url, mime) }
        applySilk(w)
        tabs.add(w); current = tabs.lastIndex
        webHolder.removeAllViews(); webHolder.addView(w)
        w.loadUrl(url)
    }

    private fun navigate(input: String) {
        val q = input.trim(); if (q.isEmpty()) return
        val url = when {
            q.startsWith("https://") || q.startsWith("http://") -> q
            q.contains(".") && !q.contains(" ") -> "https://$q"
            else -> "https://duckduckgo.com/?q=" + Uri.encode(q)
        }
        web().loadUrl(url)
    }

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
        val msg = "Score ${shieldBtn.text.removePrefix("PawShield ")}\n" +
            "Trackers/ads blocked this session: $blocked\n" +
            "Third-party cookies: blocked\nCertificate errors: never bypassed\n" +
            "Tracking protection: ${if (trackingOn) "ON" else "OFF for all sites"}"
        AlertDialog.Builder(this).setTitle("PawShield").setMessage(msg)
            .setPositiveButton(if (trackingOn) "Turn off" else "Turn on") { _, _ ->
                trackingOn = !trackingOn; updateShield(); web().reload()
            }
            .setNegativeButton("Close", null).show()
    }

    private fun showTabs() {
        val titles = tabs.mapIndexed { i, w -> "${if (i == current) "● " else ""}${w.title ?: w.url ?: "New tab"}" }
            .toTypedArray()
        AlertDialog.Builder(this).setTitle("Tabs (${tabs.size})")
            .setItems(titles) { _, i ->
                current = i; webHolder.removeAllViews(); webHolder.addView(web())
                address.setText(web().url ?: "")
            }
            .setPositiveButton("New tab") { _, _ -> newTab("https://example.org") }
            .setNegativeButton("Close tab") { _, _ ->
                if (tabs.size > 1) { tabs.removeAt(current).destroy(); current = 0
                    webHolder.removeAllViews(); webHolder.addView(web()) }
            }.show()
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
        val items = arrayOf("Theme: ${theme.name} (tap to change)", "Downloads quarantine",
            "Vault (biometric)", "Find in page", "Desktop site")
        AlertDialog.Builder(this).setTitle("MewPaw").setItems(items) { _, i ->
            when (i) {
                0 -> { themeIndex = (themeIndex + 1) % themes.size; applyTheme(); recreateBars() }
                1 -> showDownloads()
                2 -> unlockVault()
                3 -> web().findAllAsync("")
                4 -> { web().settings.userAgentString =
                    "Mozilla/5.0 (X11; Linux x86_64) AppleWebKit/537.36 Chrome/120 Safari/537.36"
                    web().reload() }
            }
        }.show()
    }

    private fun recreateBars() { // recolour text labels after theme change
        root.removeAllViews(); iconViews.clear()
        buildTopBar(); buildAskPill(); root.addView(webHolder); buildBottomBar(); applyTheme()
        address.setText(web().url ?: ""); updateShield()
    }

    // ---- Downloads quarantine ----
    private fun downloadToQuarantine(url: String, mime: String?) {
        toast("Download held in quarantine for checking…")
        thread {
            try {
                val name = Uri.parse(url).lastPathSegment?.substringAfterLast('/') ?: "download.bin"
                val dir = File(filesDir, "quarantine").apply { mkdirs() }
                val file = File(dir, name.replace(Regex("[^A-Za-z0-9._-]"), "_"))
                URL(url).openStream().use { input -> file.outputStream().use { input.copyTo(it) } }
                val head = file.inputStream().use { it.readNBytes(4096) }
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
            } catch (e: Exception) { runOnUiThread { toast("Download failed: ${e.message}") } }
        }
    }

    private fun showDownloads() {
        val dir = File(filesDir, "quarantine")
        val files = dir.listFiles()?.map { it.name }?.toTypedArray() ?: emptyArray()
        AlertDialog.Builder(this).setTitle("Quarantine")
            .setMessage(if (files.isEmpty()) "No held downloads." else files.joinToString("\n"))
            .setPositiveButton("OK", null).show()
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
    } catch (e: Exception) { "" }

    private fun toast(msg: String) = Toast.makeText(this, msg, Toast.LENGTH_LONG).show()

    @Deprecated("Deprecated in Java")
    override fun onBackPressed() {
        if (web().canGoBack()) web().goBack() else super.onBackPressed()
    }
}
