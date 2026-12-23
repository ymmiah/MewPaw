package com.mewlith.mewpaw

import android.content.Context
import org.json.JSONObject
import java.io.File
import java.util.UUID

/** Persisted download records keyed by unique id, never bare filename. */
object DownloadStore {
    private const val PREFS = "downloads"

    data class Record(
        val id: String,
        val url: String,
        val name: String,
        val cookie: String = "",
        val done: Long = 0,
        val etag: String = "",
        val status: String = "queued",
        val total: Long = -1,
        val lastModified: String = "",
        val attempts: Int = 0,
        val permanent: Boolean = false
    )

    fun newId(): String = "dl-" + UUID.randomUUID().toString().replace("-", "").take(12)

    fun save(context: Context, rec: Record) {
        val json = JSONObject()
            .put("id", rec.id)
            .put("url", rec.url)
            .put("name", rec.name)
            .put("cookie", rec.cookie)
            .put("done", rec.done)
            .put("etag", rec.etag)
            .put("status", rec.status)
            .put("total", rec.total)
            .put("lastModified", rec.lastModified)
            .put("attempts", rec.attempts)
            .put("permanent", rec.permanent)
        context.getSharedPreferences(PREFS, Context.MODE_PRIVATE)
            .edit().putString("item:${rec.id}", json.toString()).apply()
        val ids = ids(context).toMutableSet()
        ids.add(rec.id)
        context.getSharedPreferences(PREFS, Context.MODE_PRIVATE)
            .edit().putStringSet("ids", ids).apply()
    }

    fun load(context: Context, id: String): Record? {
        val raw = context.getSharedPreferences(PREFS, Context.MODE_PRIVATE)
            .getString("item:$id", null) ?: return null
        return try {
            val o = JSONObject(raw)
            Record(
                id = o.optString("id", id),
                url = o.optString("url"),
                name = o.optString("name", "download.bin"),
                cookie = o.optString("cookie"),
                done = o.optLong("done", 0),
                etag = o.optString("etag"),
                status = o.optString("status", "queued"),
                total = o.optLong("total", -1),
                lastModified = o.optString("lastModified"),
                attempts = o.optInt("attempts", 0),
                permanent = o.optBoolean("permanent", false)
            )
        } catch (_: Exception) {
            null
        }
    }

    fun ids(context: Context): Set<String> =
        context.getSharedPreferences(PREFS, Context.MODE_PRIVATE)
            .getStringSet("ids", emptySet()) ?: emptySet()

    fun all(context: Context): List<Record> =
        ids(context).mapNotNull { load(context, it) }

    fun updateProgress(context: Context, id: String, done: Long, etag: String,
                       status: String, total: Long? = null,
                       lastModified: String? = null,
                       permanent: Boolean? = null,
                       attempts: Int? = null) {
        val cur = load(context, id) ?: return
        save(context, cur.copy(
            done = done,
            // Callers pass the working record's validators exactly;
            // empty means cleared (fresh entity), not "keep old".
            etag = etag,
            status = status,
            total = total ?: cur.total,
            lastModified = lastModified ?: cur.lastModified,
            permanent = permanent ?: cur.permanent,
            attempts = attempts ?: cur.attempts))
    }

    fun remove(context: Context, id: String) {
        val ids = ids(context).toMutableSet()
        ids.remove(id)
        context.getSharedPreferences(PREFS, Context.MODE_PRIVATE)
            .edit().remove("item:$id").putStringSet("ids", ids).apply()
    }

    fun uniqueName(dir: File, name: String): String {
        var candidate = DownloadGuard.sanitizeFileName(name)
        if (!File(dir, candidate).exists()) return candidate
        val dot = candidate.lastIndexOf('.')
        val stem = if (dot > 0) candidate.substring(0, dot) else candidate
        val ext = if (dot > 0) candidate.substring(dot) else ""
        for (i in 2 until 1000) {
            val c = "$stem ($i)$ext"
            if (!File(dir, c).exists()) return c
        }
        return "$stem (${System.currentTimeMillis()})$ext"
    }
}
