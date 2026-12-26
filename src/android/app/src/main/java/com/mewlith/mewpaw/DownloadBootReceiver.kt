package com.mewlith.mewpaw

import android.content.BroadcastReceiver
import android.content.Context
import android.content.Intent

/** Re-queue unfinished downloads after reboot. */
class DownloadBootReceiver : BroadcastReceiver() {
    override fun onReceive(context: Context, intent: Intent?) {
        if (intent?.action != Intent.ACTION_BOOT_COMPLETED) return
        for (rec in DownloadStore.all(context)) {
            // Paused/error/permanent survive reboot untouched; attempts
            // are not reset here (only explicit user resume resets).
            if (!rec.permanent &&
                (rec.status == "downloading" || rec.status == "queued")) {
                DownloadWorker.enqueueExisting(context, rec.id, wifiOnly = false)
            }
        }
    }
}
