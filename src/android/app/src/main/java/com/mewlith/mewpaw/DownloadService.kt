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
    @Volatile private var currentId: String = ""

    override fun onBind(intent: Intent?): IBinder? = null

    override fun onStartCommand(intent: Intent?, flags: Int, startId: Int): Int {
        val id = intent?.getStringExtra(EXTRA_ID)
            ?: getSharedPreferences(PREFS, Context.MODE_PRIVATE).getString(KEY_ACTIVE, "")
            ?: ""
        when (intent?.action) {
            ACTION_PAUSE -> {
                paused = true
                if (id.isNotEmpty()) {
                    DownloadStore.load(this, id)?.let {
                        DownloadStore.save(this, it.copy(status = "paused"))
                    }
                }
                updateNotification(id, "Paused — progress kept")
            }
            ACTION_RESUME -> {
                paused = false
                val rec = resolve(intent, id)
                if (rec != null && !running) startDownload(rec)
            }
            else -> {
                val rec = resolve(intent, id)
                if (rec != null && rec.url.isNotEmpty() && !running) startDownload(rec)
                else if (rec == null) {
                    // START_STICKY restart with a null intent: resume any
                    // unfinished persisted download instead of dropping it.
                    val pending = DownloadStore.all(this).firstOrNull {
                        it.status == "downloading" || it.status == "queued" || it.status == "paused"
                    }
                    if (pending != null && pending.url.isNotEmpty() && !running)
                        startDownload(pending)
                }
            }
        }
        return START_STICKY
    }

    private fun resolve(intent: Intent?, id: String): DownloadStore.Record? {
        if (id.isNotEmpty()) DownloadStore.load(this, id)?.let { return it }
        val url = intent?.getStringExtra(EXTRA_URL) ?: return null
        val name = DownloadGuard.sanitizeFileName(
            intent.getStringExtra(EXTRA_NAME) ?: "download.bin")
        val cookie = intent.getStringExtra(EXTRA_COOKIE) ?: ""
        val newId = if (id.isNotEmpty()) id else DownloadStore.newId()
        val rec = DownloadStore.Record(newId, url, name, cookie, status = "queued")
        DownloadStore.save(this, rec)
        return rec
    }

    private fun startDownload(rec: DownloadStore.Record) {
        running = true
        paused = false
        currentId = rec.id
        getSharedPreferences(PREFS, Context.MODE_PRIVATE)
            .edit().putString(KEY_ACTIVE, rec.id).apply()
        DownloadStore.save(this, rec.copy(status = "downloading"))
        startForeground(notifId(rec.id), buildNotification(rec, "Downloading ${rec.name}"))
        thread {
            try {
                download(rec)
            } catch (e: Exception) {
                DownloadStore.updateProgress(this, rec.id, rec.done, rec.etag, "error")
                updateNotification(rec.id, "Download problem: ${e.message} — resume to retry")
            } finally {
                running = false
                stopForeground(STOP_FOREGROUND_DETACH)
                stopSelf()
            }
        }
    }

    private fun download(rec: DownloadStore.Record) {
        val dir = File(filesDir, "downloads/${DlCore.nativeCategoryRoute(rec.name)}")
            .apply { mkdirs() }
        val part = File(dir, "${rec.id}.part")
        var done = DlCore.nativeReconcileDone(
            rec.done, if (part.exists()) part.length() else -1, -1)
        val conn = open(rec, done)
        val status = conn.responseCode
        val verdict = DlCore.nativeValidateAppend(
            status, conn.getHeaderField("Content-Range") ?: "", done, -1)
        when (verdict) {
            DlCore.EXPIRED_LINK -> {
                DownloadStore.updateProgress(this, rec.id, done, rec.etag, "paused")
                updateNotification(rec.id, "Link expired — bytes kept, open the page again to resume")
                return
            }
            DlCore.REJECT -> {
                DownloadStore.updateProgress(this, rec.id, done, rec.etag, "error")
                updateNotification(rec.id, "Server error (HTTP $status) — nothing written, resume to retry")
                return
            }
            DlCore.RESTART_SINGLE -> {
                part.delete(); done = 0
                downloadFresh(rec, part)
                return
            }
        }
        val etag = conn.getHeaderField("ETag") ?: rec.etag
        RandomAccessFile(part, "rw").use { raf ->
            raf.seek(done)
            conn.inputStream.use { input ->
                val buf = ByteArray(256 * 1024)
                var lastFlush = System.currentTimeMillis()
                var sinceFlush = 0L
                while (true) {
                    if (paused) {
                        DownloadStore.updateProgress(this, rec.id, raf.filePointer, etag, "paused")
                        return
                    }
                    val n = input.read(buf)
                    if (n < 0) break
                    raf.write(buf, 0, n)
                    done += n
                    sinceFlush += n
                    val now = System.currentTimeMillis()
                    if (sinceFlush >= 1024 * 1024 || now - lastFlush >= 2000) {
                        DownloadStore.updateProgress(this, rec.id, done, etag, "downloading")
                        updateNotification(rec.id, "Downloading ${rec.name} — $done bytes")
                        lastFlush = now
                        sinceFlush = 0
                    }
                }
            }
        }
        finishToQuarantine(part, rec)
    }

    private fun downloadFresh(rec: DownloadStore.Record, part: File) {
        val conn = open(rec, 0, withRange = false)
        val status = conn.responseCode
        if (status !in 200..299) {
            DownloadStore.updateProgress(this, rec.id, 0, rec.etag, "error")
            updateNotification(rec.id, "Server error (HTTP $status) — nothing written")
            conn.disconnect()
            return
        }
        conn.inputStream.use { input ->
            part.outputStream().use { out ->
                val buf = ByteArray(256 * 1024)
                var done = 0L
                var lastFlush = System.currentTimeMillis()
                var sinceFlush = 0L
                while (true) {
                    if (paused) {
                        DownloadStore.updateProgress(this, rec.id, done, rec.etag, "paused")
                        return
                    }
                    val n = input.read(buf)
                    if (n < 0) break
                    out.write(buf, 0, n)
                    done += n
                    sinceFlush += n
                    val now = System.currentTimeMillis()
                    if (sinceFlush >= 1024 * 1024 || now - lastFlush >= 2000) {
                        DownloadStore.updateProgress(this, rec.id, done, rec.etag, "downloading")
                        lastFlush = now
                        sinceFlush = 0
                    }
                }
            }
        }
        finishToQuarantine(part, rec)
    }

    private fun open(rec: DownloadStore.Record, done: Long, withRange: Boolean = true): HttpURLConnection {
        var current = rec.url
        if (DownloadGuard.downloadUrlBlocked(current)) {
            throw IllegalStateException("Download refused: private/local address")
        }
        var hops = 0
        while (true) {
            val conn = URL(current).openConnection() as HttpURLConnection
            // Stored cookie belongs to rec.url's origin only; never
            // carry it across a redirect to another origin or scheme.
            val sameOrigin = DownloadGuard.sameOrigin(rec.url, current)
            if (withRange) conn.setRequestProperty("Range", "bytes=$done-")
            if (rec.etag.isNotEmpty()) conn.setRequestProperty("If-Range", rec.etag)
            if (sameOrigin && rec.cookie.isNotEmpty())
                conn.setRequestProperty("Cookie", rec.cookie)
            conn.connectTimeout = 15000
            conn.readTimeout = 15000
            conn.instanceFollowRedirects = false
            val status = conn.responseCode
            if (!DownloadGuard.isRedirectStatus(status)) return conn
            val location = conn.getHeaderField("Location") ?: ""
            conn.disconnect()
            val next = DownloadGuard.joinRedirect(current, location)
            hops++
            if (hops > 8 || next.isEmpty() || DownloadGuard.downloadUrlBlocked(next)) {
                throw IllegalStateException("Download refused: redirect to private/local address")
            }
            current = next
        }
    }

    private fun finishToQuarantine(part: File, rec: DownloadStore.Record) {
        val quarantine = File(filesDir, "quarantine").apply { mkdirs() }
        val destName = DownloadStore.uniqueName(quarantine, rec.name)
        val dest = DownloadGuard.containedFile(quarantine, destName)
        if (!dest.canonicalFile.toPath().startsWith(quarantine.canonicalFile.toPath())) {
            DownloadStore.updateProgress(this, rec.id, rec.done, rec.etag, "error")
            updateNotification(rec.id, "Download refused: filename escaped quarantine")
            return
        }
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
        val finding = DlCore.nativeMagicFinding(destName, head)
        part.renameTo(dest)
        DownloadStore.updateProgress(this, rec.id, 0, rec.etag, "quarantine")
        getSharedPreferences(PREFS, Context.MODE_PRIVATE).edit()
            .putString("quarantine:${rec.id}", dest.absolutePath)
            .putString("sha:${rec.id}", sha)
            .putString("finding:${rec.id}", finding)
            .apply()
        sendBroadcast(Intent(ACTION_QUARANTINE).setPackage(packageName)
            .putExtra(EXTRA_ID, rec.id)
            .putExtra(EXTRA_NAME, destName)
            .putExtra(EXTRA_PATH, dest.absolutePath)
            .putExtra(EXTRA_SHA, sha)
            .putExtra(EXTRA_FINDING, finding), PERMISSION_QUARANTINE)
        updateNotification(
            rec.id,
            if (finding.isEmpty()) "$destName in quarantine — SHA-256 ${sha.take(12)}…"
            else "$destName held: $finding")
    }

    private fun buildNotification(rec: DownloadStore.Record?, text: String): Notification {
        val manager = getSystemService(NotificationManager::class.java)
        manager.createNotificationChannel(
            NotificationChannel(CHANNEL, "Downloads",
                NotificationManager.IMPORTANCE_LOW))
        fun action(act: String, label: String, code: Int): NotificationCompat.Action {
            val intent = Intent(this, DownloadService::class.java).setAction(act)
            rec?.let {
                intent.putExtra(EXTRA_ID, it.id)
                    .putExtra(EXTRA_URL, it.url)
                    .putExtra(EXTRA_NAME, it.name)
                    .putExtra(EXTRA_COOKIE, it.cookie)
            }
            val pi = PendingIntent.getService(
                this, code + (rec?.id?.hashCode() ?: 0), intent,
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

    private fun updateNotification(id: String, text: String) {
        val rec = if (id.isNotEmpty()) DownloadStore.load(this, id) else null
        getSystemService(NotificationManager::class.java)
            .notify(notifId(id), buildNotification(rec, text))
    }

    private fun notifId(id: String) = if (id.isEmpty()) 42 else 1000 + (id.hashCode() and 0x0fff)

    companion object {
        const val ACTION_PAUSE = "com.mewlith.mewpaw.DL_PAUSE"
        const val ACTION_RESUME = "com.mewlith.mewpaw.DL_RESUME"
        const val ACTION_QUARANTINE = "com.mewlith.mewpaw.DL_QUARANTINE"
        const val PERMISSION_QUARANTINE = "com.mewlith.mewpaw.permission.QUARANTINE"
        const val EXTRA_URL = "url"
        const val EXTRA_NAME = "name"
        const val EXTRA_ID = "id"
        const val EXTRA_COOKIE = "cookie"
        const val EXTRA_PATH = "path"
        const val EXTRA_SHA = "sha"
        const val EXTRA_FINDING = "finding"
        private const val CHANNEL = "downloads"
        private const val PREFS = "downloads"
        private const val KEY_ACTIVE = "active_id"

        fun start(context: Context, rec: DownloadStore.Record) {
            DownloadStore.save(context, rec.copy(status = "queued"))
            val intent = Intent(context, DownloadService::class.java)
                .putExtra(EXTRA_ID, rec.id)
                .putExtra(EXTRA_URL, rec.url)
                .putExtra(EXTRA_NAME, rec.name)
                .putExtra(EXTRA_COOKIE, rec.cookie)
            context.startForegroundService(intent)
        }
    }
}
