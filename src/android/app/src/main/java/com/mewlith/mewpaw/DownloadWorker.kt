package com.mewlith.mewpaw

import android.content.Context
import androidx.work.Constraints
import androidx.work.ExistingWorkPolicy
import androidx.work.NetworkType
import androidx.work.OneTimeWorkRequestBuilder
import androidx.work.WorkManager
import androidx.work.Worker
import androidx.work.WorkerParameters
import androidx.work.workDataOf

/**
 * PAW-03: WorkManager re-queues interrupted downloads after reboot,
 * sleep or network return (optionally Wi-Fi only). The foreground
 * service does the transfer and resumes from the .part offset.
 */
class DownloadWorker(context: Context, params: WorkerParameters) :
    Worker(context, params) {
    override fun doWork(): Result {
        val url = inputData.getString("url") ?: return Result.failure()
        val name = inputData.getString("name") ?: "download.bin"
        DownloadService.start(applicationContext, url, name)
        return Result.success()
    }

    companion object {
        fun enqueue(context: Context, url: String, name: String,
                    wifiOnly: Boolean) {
            val constraints = Constraints.Builder()
                .setRequiredNetworkType(
                    if (wifiOnly) NetworkType.UNMETERED
                    else NetworkType.CONNECTED)
                .build()
            val request = OneTimeWorkRequestBuilder<DownloadWorker>()
                .setConstraints(constraints)
                .setInputData(workDataOf("url" to url, "name" to name))
                .build()
            WorkManager.getInstance(context).enqueueUniqueWork(
                "download:$name", ExistingWorkPolicy.KEEP, request)
        }
    }
}
