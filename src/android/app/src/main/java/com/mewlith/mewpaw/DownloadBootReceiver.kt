package com.mewlith.mewpaw

import android.content.BroadcastReceiver
import android.content.Context
import android.content.Intent

/** Re-queue unfinished downloads after reboot. */
class DownloadBootReceiver : BroadcastReceiver() {
    override fun onReceive(context: Context, intent: Intent?) {
        if (intent?.action != Intent.ACTION_BOOT_COMPLETED) return
        for (rec in DownloadStore.all(context)) {
            if (rec.status == "downloading" || rec.status == "queued" || rec.status == "paused") {
                DownloadWorker.enqueueExisting(context, rec.id, wifiOnly = false)
            }
        }
    }
}
