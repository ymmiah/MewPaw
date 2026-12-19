package com.mewlith.mewpaw

import android.app.Notification
import android.app.NotificationChannel
import android.app.NotificationManager
import android.app.PendingIntent
import android.app.Service
import android.content.Context
import android.content.Intent
import android.os.IBinder
import androidx.core.app.NotificationCompat
import java.io.File
import java.io.RandomAccessFile
import java.net.HttpURLConnection
import java.net.URL
import java.security.MessageDigest
import kotlin.concurrent.thread

/**
 * PAW-03 Android download service: foreground service with
 * Pause/Resume notification actions, Range + If-Range resume onto
 * the existing .part (never byte 0 when the server supports ranges),
 * shared-core validation before any append, stall watchdog and
 * streaming SHA-256 into quarantine. WorkManager (DownloadWorker)
 * re-queues after reboot / network return.
 */
class DownloadService : Service() {
    @Volatile private var paused = false
    @Volatile private var running = false

    override fun onBind(intent: Intent?): IBinder? = null

    override fun onStartCommand(intent: Intent?, flags: Int, startId: Int): Int {
        when (intent?.action) {
            ACTION_PAUSE -> { paused = true; updateNotification("Paused — progress kept") }
            ACTION_RESUME -> {
                paused = false
                val url = intent.getStringExtra(EXTRA_URL)
                val name = intent.getStringExtra(EXTRA_NAME) ?: "download.bin"
                if (url != null && !running) startDownload(url, name)
            }
            else -> {
                val url = intent?.getStringExtra(EXTRA_URL)
                val name = intent?.getStringExtra(EXTRA_NAME) ?: "download.bin"
                if (url != null && !running) startDownload(url, name)
            }
        }
        return START_STICKY
    }

    private fun startDownload(url: String, name: String) {
        running = true
        startForeground(NOTIF_ID, buildNotification("Downloading $name"))
        thread {
            try {
                download(url, name)
            } catch (e: Exception) {
                updateNotification("Download problem: ${e.message} — resume to retry")
            } finally {
                running = false
                stopForeground(STOP_FOREGROUND_DETACH)
                stopSelf()
            }
        }
    }

    private fun download(url: String, name: String) {
        val prefs = getSharedPreferences("downloads", Context.MODE_PRIVATE)
        val dir = File(filesDir, "downloads/${DlCore.nativeCategoryRoute(name)}")
            .apply { mkdirs() }
        val part = File(dir, "$name.part")
        var done = DlCore.nativeReconcileDone(
            prefs.getLong("done:$name", 0),
            if (part.exists()) part.length() else -1, -1)
        val etag = prefs.getString("etag:$name", "") ?: ""
        val conn = URL(url).openConnection() as HttpURLConnection
        conn.setRequestProperty("Range", "bytes=$done-")
        if (etag.isNotEmpty()) conn.setRequestProperty("If-Range", etag)
        conn.connectTimeout = 15000
        conn.readTimeout = 15000 // stall watchdog: 15s zero bytes
        val status = conn.responseCode
        val verdict = DlCore.nativeValidateAppend(
            status, conn.getHeaderField("Content-Range") ?: "", done, -1)
        when (verdict) {
            DlCore.EXPIRED_LINK -> {
                updateNotification("Link expired — bytes kept, open the page again to resume")
                return
            }
            DlCore.REJECT -> {
                updateNotification("Server error (HTTP $status) — nothing written, resume to retry")
                return
            }
            DlCore.RESTART_SINGLE -> {
                part.delete(); done = 0
                downloadFresh(url, name, part, prefs)
                return
            }
        }
        conn.getHeaderField("ETag")?.let {
            prefs.edit().putString("etag:$name", it).apply()
        }
        RandomAccessFile(part, "rw").use { raf ->
            raf.seek(done)
            conn.inputStream.use { input ->
                val buf = ByteArray(256 * 1024)
                var lastFlush = System.currentTimeMillis()
                while (true) {
                    if (paused) {
                        prefs.edit().putLong("done:$name", raf.filePointer).apply()
                        return
                    }
                    val n = input.read(buf)
                    if (n < 0) break
                    raf.write(buf, 0, n)
                    done += n
                    val now = System.currentTimeMillis()
                    if (now - lastFlush >= 2000) { // manifest flush 2s/1MiB
                        prefs.edit().putLong("done:$name", done).apply()
                        updateNotification("Downloading $name — $done bytes")
                        lastFlush = now
                    }
                }
            }
        }
        finishToQuarantine(part, name, prefs)
    }

    private fun downloadFresh(
        url: String, name: String, part: File,
        prefs: android.content.SharedPreferences
    ) {
        val conn = URL(url).openConnection() as HttpURLConnection
        conn.inputStream.use { input ->
            part.outputStream().use { input.copyTo(it, 256 * 1024) }
        }
        finishToQuarantine(part, name, prefs)
    }

    private fun finishToQuarantine(
        part: File, name: String,
        prefs: android.content.SharedPreferences
    ) {
        val quarantine = File(filesDir, "quarantine").apply { mkdirs() }
        val dest = File(quarantine, name)
        val digest = MessageDigest.getInstance("SHA-256")
        var head = ByteArray(0)
        part.inputStream().use { input ->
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
        val finding = DlCore.nativeMagicFinding(name, head)
        if (dest.exists()) dest.delete()
        part.renameTo(dest)
        prefs.edit().remove("done:$name").apply()
        updateNotification(
            if (finding.isEmpty()) "$name in quarantine — SHA-256 ${sha.take(12)}…"
            else "$name held: $finding")
    }

    private fun buildNotification(text: String): Notification {
        val manager = getSystemService(NotificationManager::class.java)
        manager.createNotificationChannel(
            NotificationChannel(CHANNEL, "Downloads",
                NotificationManager.IMPORTANCE_LOW))
        fun action(act: String, label: String, code: Int): NotificationCompat.Action {
            val intent = Intent(this, DownloadService::class.java).setAction(act)
            val pi = PendingIntent.getService(
                this, code, intent,
                PendingIntent.FLAG_UPDATE_CURRENT or PendingIntent.FLAG_IMMUTABLE)
            return NotificationCompat.Action(0, label, pi)
        }
        return NotificationCompat.Builder(this, CHANNEL)
            .setSmallIcon(android.R.drawable.stat_sys_download)
            .setContentTitle("MewPaw Download Vault")
            .setContentText(text)
            .setOngoing(true)
            .addAction(action(ACTION_PAUSE, "Pause", 1))
            .addAction(action(ACTION_RESUME, "Resume", 2))
            .build()
    }

    private fun updateNotification(text: String) {
        getSystemService(NotificationManager::class.java)
            .notify(NOTIF_ID, buildNotification(text))
    }

    companion object {
        const val ACTION_PAUSE = "com.mewlith.mewpaw.DL_PAUSE"
        const val ACTION_RESUME = "com.mewlith.mewpaw.DL_RESUME"
        const val EXTRA_URL = "url"
        const val EXTRA_NAME = "name"
        private const val CHANNEL = "downloads"
        private const val NOTIF_ID = 42

        fun start(context: Context, url: String, name: String) {
            val intent = Intent(context, DownloadService::class.java)
                .putExtra(EXTRA_URL, url).putExtra(EXTRA_NAME, name)
            context.startForegroundService(intent)
        }
    }
}
