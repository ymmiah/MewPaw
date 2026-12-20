package com.mewlith.mewpaw

/** Shared PAW-03 download core (mewpaw_dl_core) via JNI. */
object DlCore {
    init { System.loadLibrary("mewpaw_dl_core") }

    const val APPEND = 0
    const val RESTART_SINGLE = 1
    const val REJECT = 2
    const val EXPIRED_LINK = 3

    external fun nativeValidateAppend(
        status: Int, contentRange: String,
        expectedFrom: Long, segmentEnd: Long
    ): Int
    external fun nativeReconcileDone(
        manifestDone: Long, diskSize: Long, segmentLength: Long
    ): Long
    external fun nativeAdaptiveStreams(total: Long, rangeOk: Boolean): Int
    external fun nativeCategoryRoute(name: String): String
    external fun nativeMagicFinding(name: String, head: ByteArray): String
}
