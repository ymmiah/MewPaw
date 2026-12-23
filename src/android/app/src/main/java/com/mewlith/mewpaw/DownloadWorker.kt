package com.mewlith.mewpaw

import android.content.Context
import androidx.work.BackoffPolicy
import androidx.work.Constraints
import androidx.work.ExistingWorkPolicy
import androidx.work.NetworkType
import androidx.work.OneTimeWorkRequestBuilder
import androidx.work.WorkManager
import androidx.work.Worker
import androidx.work.WorkerParameters
import androidx.work.workDataOf
import java.util.concurrent.TimeUnit

/**
 * PAW-03: WorkManager re-queues interrupted downloads after reboot,
 * sleep or network return (optionally Wi-Fi only). The foreground
 * service does the transfer and resumes from the .part offset.
 * doWork waits until the persisted record leaves the active states
 * so process death does not report success before the bytes land.
 */
/** Pure retry decision, unit-tested without Android/WorkManager. */
object DownloadRetryPolicy {
    const val MAX_ATTEMPTS = 5

    // attemptsMade is 1-based (current run included).
    fun shouldRetry(permanent: Boolean, attemptsMade: Int): Boolean =
        !permanent && attemptsMade < MAX_ATTEMPTS
}

class DownloadWorker(context: Context, params: WorkerParameters) :
    Worker(context, params) {
    override fun doWork(): Result {
        val id = inputData.getString("id") ?: return Result.failure()
        val rec = DownloadStore.load(applicationContext, id) ?: return Result.failure()
        if (rec.url.isEmpty()) return Result.failure()
        if (rec.status == "quarantine" || rec.status == "done") return Result.success()
        if (rec.permanent) return Result.failure()
        if (runAttemptCount >= MAX_ATTEMPTS) {
            DownloadStore.updateProgress(applicationContext, id,
                rec.done, rec.etag, "error", permanent = true)
            return Result.failure()
        }
        DownloadService.start(applicationContext, rec)
        val deadline = System.currentTimeMillis() + 6L * 60L * 60L * 1000L
        while (System.currentTimeMillis() < deadline) {
            if (isStopped) return Result.retry()
            val now = DownloadStore.load(applicationContext, id) ?: return Result.failure()
            when (now.status) {
                "quarantine", "done" -> return Result.success()
                "error" -> return if (shouldRetry(now.permanent, runAttemptCount + 1))
                    Result.retry() else Result.failure()
                "paused" -> return Result.success()
            }
            try {
                Thread.sleep(1000)
            } catch (_: InterruptedException) {
                return Result.retry()
            }
        }
        return Result.retry()
    }

    companion object {
        const val MAX_ATTEMPTS = DownloadRetryPolicy.MAX_ATTEMPTS

        fun shouldRetry(permanent: Boolean, attemptsMade: Int): Boolean =
            DownloadRetryPolicy.shouldRetry(permanent, attemptsMade)

        fun enqueue(context: Context, url: String, name: String,
                    wifiOnly: Boolean, cookie: String = ""): String {
            val id = DownloadStore.newId()
            DownloadStore.save(
                context,
                DownloadStore.Record(id, url, name, cookie, status = "queued"))
            val constraints = Constraints.Builder()
                .setRequiredNetworkType(
                    if (wifiOnly) NetworkType.UNMETERED
                    else NetworkType.CONNECTED)
                .build()
            val request = OneTimeWorkRequestBuilder<DownloadWorker>()
                .setConstraints(constraints)
                .setBackoffCriteria(BackoffPolicy.EXPONENTIAL, 30, TimeUnit.SECONDS)
                .setInputData(workDataOf("id" to id, "url" to url, "name" to name))
                .build()
            WorkManager.getInstance(context).enqueueUniqueWork(
                "download:$id", ExistingWorkPolicy.KEEP, request)
            return id
        }

        fun enqueueExisting(context: Context, id: String, wifiOnly: Boolean) {
            val rec = DownloadStore.load(context, id) ?: return
            val constraints = Constraints.Builder()
                .setRequiredNetworkType(
                    if (wifiOnly) NetworkType.UNMETERED
                    else NetworkType.CONNECTED)
                .build()
            val request = OneTimeWorkRequestBuilder<DownloadWorker>()
                .setConstraints(constraints)
                .setBackoffCriteria(BackoffPolicy.EXPONENTIAL, 30, TimeUnit.SECONDS)
                .setInputData(workDataOf("id" to rec.id, "url" to rec.url, "name" to rec.name))
                .build()
            WorkManager.getInstance(context).enqueueUniqueWork(
                "download:$id", ExistingWorkPolicy.KEEP, request)
        }
    }
}
