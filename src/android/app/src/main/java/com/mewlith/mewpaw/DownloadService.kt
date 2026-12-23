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
import java.io.InputStream
import java.io.RandomAccessFile
import java.net.HttpURLConnection
import java.net.URL
import java.security.MessageDigest
import kotlin.concurrent.thread

/**
 * PAW-03 Android download service: foreground service with
 * Pause/Resume notification actions, Range + If-Range resume onto
 * the existing .part, shared-core validation (validators + total +
 * promised bytes) before any append, exact-body copy with a 16 GiB
 * cap and free-space reserve, and streaming SHA-256 into
 * quarantine. A short body is never quarantined as complete.
 * WorkManager (DownloadWorker) re-queues within a 5-attempt budget.
 */
class DownloadService : Service() {
    private class PermanentDownloadException(message: String) :
        Exception(message)
    private class ShortBodyException(message: String) : Exception(message)
    private class PausedException : Exception()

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
                if (rec != null && !running) {
                    // Explicit user resume resets the retry budget.
                    val reset = rec.copy(attempts = 0, permanent = false,
                                         status = "queued")
                    DownloadStore.save(this, reset)
                    startDownload(reset)
                }
            }
            else -> {
                val rec = resolve(intent, id)
                if (rec != null && rec.url.isNotEmpty() && !running) startDownload(rec)
                else if (rec == null) {
                    // START_STICKY restart: resume unfinished work, but
                    // never a user-paused or permanent record.
                    val pending = DownloadStore.all(this).firstOrNull {
                        !it.permanent &&
                            (it.status == "downloading" || it.status == "queued")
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
            } catch (e: PermanentDownloadException) {
                val cur = DownloadStore.load(this, rec.id) ?: rec
                DownloadStore.updateProgress(this, rec.id, cur.done, cur.etag,
                    "error", permanent = true)
                updateNotification(rec.id, "Download refused: ${e.message}")
            } catch (e: Exception) {
                val cur = DownloadStore.load(this, rec.id) ?: rec
                DownloadStore.updateProgress(this, rec.id, cur.done, cur.etag,
                    "error", attempts = cur.attempts + 1)
                updateNotification(rec.id, "Download problem: ${e.message} — resume to retry")
            } finally {
                running = false
                stopForeground(STOP_FOREGROUND_DETACH)
                stopSelf()
            }
        }
    }

    private fun encoded(conn: HttpURLConnection): Boolean {
        val enc = conn.getHeaderField("Content-Encoding") ?: return false
        return enc.isNotEmpty() && !enc.equals("identity", ignoreCase = true)
    }

    private fun checkFreeSpace(part: File, remaining: Long) {
        if (remaining <= 0) return
        val usable = part.parentFile?.usableSpace ?: 0L
        if (usable > 0 && remaining > usable - RESERVE_BYTES)
            throw PermanentDownloadException("not enough free disk space")
    }

    /**
     * Copy exactly the promised body. Throws ShortBodyException on
     * clean EOF before promised, PermanentDownloadException past
     * the cap / promised length / free-space reserve, and
     * PausedException after saving paused progress.
     */
    private fun copyExact(
        input: InputStream,
        write: (ByteArray, Int) -> Unit,
        promised: Long,
        alreadyHave: Long,
        part: File,
        rec: DownloadStore.Record
    ): Long {
        val buf = ByteArray(256 * 1024)
        var received = 0L
        var lastFlush = System.currentTimeMillis()
        var sinceFlush = 0L
        var sinceSpaceCheck = 0L
        fun saveProgress(status: String) {
            DownloadStore.updateProgress(
                this, rec.id, alreadyHave + received, rec.etag, status,
                total = rec.total,
                lastModified = rec.lastModified)
        }
        while (true) {
            if (paused) {
                saveProgress("paused")
                throw PausedException()
            }
            val n = input.read(buf)
            if (n < 0) break
            if (alreadyHave + received + n > DlCore.MAX_BYTES) {
                saveProgress("downloading")
                throw PermanentDownloadException(
                    "larger than the 16 GiB limit")
            }
            if (promised >= 0 && received + n > promised) {
                saveProgress("downloading")
                throw PermanentDownloadException(
                    "body longer than promised")
            }
            write(buf, n)
            received += n
            sinceFlush += n
            sinceSpaceCheck += n
            if (sinceSpaceCheck >= 16L * 1024 * 1024) {
                sinceSpaceCheck = 0
                val usable = part.parentFile?.usableSpace ?: 0L
                if (usable in 1 until RESERVE_BYTES) {
                    saveProgress("downloading")
                    throw PermanentDownloadException("disk full")
                }
            }
            val now = System.currentTimeMillis()
            if (sinceFlush >= 1024 * 1024 || now - lastFlush >= 2000) {
                saveProgress("downloading")
                updateNotification(
                    rec.id, "Downloading ${rec.name} — ${alreadyHave + received} bytes")
                lastFlush = now
                sinceFlush = 0
            }
        }
        saveProgress("downloading")
        if (promised >= 0 && received < promised)
            throw ShortBodyException(
                "short response: $received of $promised bytes")
        return received
    }

    private fun download(rec: DownloadStore.Record) {
        val dir = File(filesDir, "downloads/${DlCore.nativeCategoryRoute(rec.name)}")
            .apply { mkdirs() }
        val part = File(dir, "${rec.id}.part")
        var working = rec
        var done = DlCore.nativeReconcileDone(
            rec.done, if (part.exists()) part.length() else -1, -1)
        if (done > DlCore.MAX_BYTES)
            throw PermanentDownloadException("larger than the 16 GiB limit")
        try {
            while (true) {
                val conn = open(working, done)
                try {
                    val status = conn.responseCode
                    val respEtag = conn.getHeaderField("ETag") ?: ""
                    val respLm = conn.getHeaderField("Last-Modified") ?: ""
                    val res = DlCore.validateAppend(
                        status, conn.getHeaderField("Content-Range") ?: "",
                        done, -1, working.total, working.etag,
                        working.lastModified, respEtag, respLm,
                        conn.contentLengthLong, encoded(conn))
                    when (res.verdict) {
                        DlCore.EXPIRED_LINK -> {
                            DownloadStore.updateProgress(
                                this, rec.id, done, working.etag, "paused")
                            updateNotification(rec.id,
                                "Link expired — bytes kept, open the page again to resume")
                            return
                        }
                        DlCore.REJECT -> {
                            DownloadStore.updateProgress(
                                this, rec.id, done, working.etag, "error",
                                permanent = res.permanent,
                                attempts = if (res.permanent) working.attempts
                                           else working.attempts + 1)
                            updateNotification(rec.id,
                                "Server error (HTTP $status) — nothing written")
                            return
                        }
                        DlCore.COMPLETE_ALREADY -> {
                            if (done == res.respTotal) {
                                finishToQuarantine(
                                    part, working.copy(done = done,
                                                       total = res.respTotal))
                            } else {
                                DownloadStore.updateProgress(
                                    this, rec.id, done, working.etag,
                                    "error", permanent = true)
                                updateNotification(rec.id,
                                    "Server says complete but bytes are missing")
                            }
                            return
                        }
                        DlCore.RESTART_SINGLE -> {
                            part.delete()
                            downloadFresh(
                                working.copy(done = 0, etag = "",
                                             lastModified = "", total = -1),
                                part)
                            return
                        }
                    }
                    // APPEND: adopt validators/total only after proof.
                    working = working.copy(
                        etag = respEtag.ifEmpty { working.etag },
                        lastModified = respLm.ifEmpty { working.lastModified },
                        total = if (res.respTotal > 0) res.respTotal
                                else working.total)
                    if (working.total > 0)
                        checkFreeSpace(part, working.total - done)
                    val received = RandomAccessFile(part, "rw").use { raf ->
                        raf.seek(done)
                        raf.setLength(done)
                        conn.inputStream.use { input ->
                            copyExact(input, { b, n -> raf.write(b, 0, n) },
                                      res.promised, done, part, working)
                        }
                    }
                    done += received
                    working = working.copy(done = done)
                    when {
                        working.total > 0 && done == working.total -> {
                            finishToQuarantine(part, working); return
                        }
                        working.total > 0 && done < working.total -> {
                            if (received == 0L)
                                throw ShortBodyException("no progress")
                            // Short range: continue from the new offset.
                        }
                        working.total < 0 && status == 206 -> {
                            if (received == 0L)
                                throw ShortBodyException("no progress")
                            // Unknown total: probe continuation.
                        }
                        working.total < 0 && status == 200 -> {
                            finishToQuarantine(
                                part, working.copy(total = done)); return
                        }
                        else -> throw ShortBodyException(
                            "unexpected completion state")
                    }
                } finally {
                    conn.disconnect()
                }
            }
        } catch (_: PausedException) {
            // Progress already saved as paused by copyExact.
            return
        }
    }

    private fun downloadFresh(rec: DownloadStore.Record, part: File) {
        val conn = open(rec, 0, withRange = false, withValidators = false)
        try {
            val status = conn.responseCode
            if (status != 200) {
                // A 206 to a no-Range request is not a fresh entity.
                val res = DlCore.validateAppend(
                    status, conn.getHeaderField("Content-Range") ?: "",
                    0, -1, -1, "", "",
                    conn.getHeaderField("ETag") ?: "",
                    conn.getHeaderField("Last-Modified") ?: "",
                    conn.contentLengthLong, encoded(conn))
                if (res.verdict == DlCore.EXPIRED_LINK) {
                    DownloadStore.updateProgress(
                        this, rec.id, 0, rec.etag, "paused")
                    updateNotification(rec.id,
                        "Link expired — open the page again to resume")
                } else {
                    DownloadStore.updateProgress(
                        this, rec.id, 0, rec.etag, "error",
                        permanent = res.permanent || status == 206,
                        attempts = if (res.permanent) rec.attempts
                                   else rec.attempts + 1)
                    updateNotification(rec.id,
                        "Server error (HTTP $status) — nothing written")
                }
                return
            }
            val respEtag = conn.getHeaderField("ETag") ?: ""
            val respLm = conn.getHeaderField("Last-Modified") ?: ""
            val cl = conn.contentLengthLong
            val promised = if (!encoded(conn) && cl >= 0) cl else -1L
            if (promised > DlCore.MAX_BYTES)
                throw PermanentDownloadException(
                    "larger than the 16 GiB limit")
            val working = rec.copy(
                etag = respEtag, lastModified = respLm,
                total = if (promised >= 0) promised else -1)
            if (promised > 0) checkFreeSpace(part, promised)
            val received = part.outputStream().use { out ->
                conn.inputStream.use { input ->
                    copyExact(input, { b, n -> out.write(b, 0, n) },
                              promised, 0, part, working)
                }
            }
            finishToQuarantine(
                part, working.copy(done = received,
                                   total = if (working.total > 0)
                                               working.total else received))
        } catch (_: PausedException) {
            return
        } finally {
            conn.disconnect()
        }
    }

    private fun open(
        rec: DownloadStore.Record,
        done: Long,
        withRange: Boolean = true,
        withValidators: Boolean = withRange
    ): HttpURLConnection {
        var current = rec.url
        if (DownloadGuard.downloadUrlBlocked(current)) {
            throw PermanentDownloadException(
                "private/local address")
        }
        var hops = 0
        while (true) {
            val conn = URL(current).openConnection() as HttpURLConnection
            // Stored cookie belongs to rec.url's origin only; never
            // carry it across a redirect to another origin or scheme.
            val sameOrigin = DownloadGuard.sameOrigin(rec.url, current)
            if (withRange) conn.setRequestProperty("Range", "bytes=$done-")
            if (withValidators) {
                val ifRange = rec.etag.ifEmpty { rec.lastModified }
                if (ifRange.isNotEmpty())
                    conn.setRequestProperty("If-Range", ifRange)
            }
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
                throw PermanentDownloadException(
                    "redirect to private/local address")
            }
            current = next
        }
    }

    private fun finishToQuarantine(part: File, rec: DownloadStore.Record) {
        if (rec.total > 0 && part.length() != rec.total) {
            DownloadStore.updateProgress(
                this, rec.id, part.length(), rec.etag, "error",
                total = rec.total)
            updateNotification(rec.id,
                "Download incomplete — not quarantined as complete")
            return
        }
        val quarantine = File(filesDir, "quarantine").apply { mkdirs() }
        val destName = DownloadStore.uniqueName(quarantine, rec.name)
        val dest = DownloadGuard.containedFile(quarantine, destName)
        if (!dest.canonicalFile.toPath().startsWith(quarantine.canonicalFile.toPath())) {
            DownloadStore.updateProgress(
                this, rec.id, rec.done, rec.etag, "error", permanent = true)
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
        if (!part.renameTo(dest)) {
            DownloadStore.updateProgress(
                this, rec.id, part.length(), rec.etag, "error",
                total = if (rec.total > 0) rec.total else null)
            updateNotification(rec.id,
                "Could not move the download into quarantine")
            return
        }
        DownloadStore.updateProgress(
            this, rec.id, dest.length(), rec.etag, "quarantine",
            total = dest.length(), lastModified = rec.lastModified,
            permanent = false, attempts = 0)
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
        private const val RESERVE_BYTES = 256L * 1024 * 1024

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
