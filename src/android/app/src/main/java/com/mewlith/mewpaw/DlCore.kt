package com.mewlith.mewpaw

/** Shared PAW-03 download core (mewpaw_dl_core) via JNI. */
object DlCore {
    init { System.loadLibrary("mewpaw_dl_core") }

    const val APPEND = 0
    const val RESTART_SINGLE = 1
    const val REJECT = 2
    const val EXPIRED_LINK = 3
    const val COMPLETE_ALREADY = 4

    // Mirror of core kMaxDownloadBytes (16 GiB); keep in sync.
    const val MAX_BYTES: Long = 16L * 1024 * 1024 * 1024

    data class AppendResult(
        val verdict: Int,
        val promised: Long,
        val respTotal: Long,
        val permanent: Boolean
    )

    private external fun nativeValidateAppendEx(
        status: Int, contentRange: String, expectedFrom: Long,
        segmentEnd: Long, savedTotal: Long, savedEtag: String,
        savedLastModified: String, respEtag: String,
        respLastModified: String, contentLength: Long,
        contentEncoded: Boolean
    ): LongArray

    fun validateAppend(
        status: Int, contentRange: String, expectedFrom: Long,
        segmentEnd: Long, savedTotal: Long, savedEtag: String,
        savedLastModified: String, respEtag: String,
        respLastModified: String, contentLength: Long,
        contentEncoded: Boolean
    ): AppendResult {
        val a = nativeValidateAppendEx(
            status, contentRange, expectedFrom, segmentEnd, savedTotal,
            savedEtag, savedLastModified, respEtag, respLastModified,
            contentLength, contentEncoded)
        return AppendResult(a[0].toInt(), a[1], a[2], a[3] != 0L)
    }

    external fun nativeReconcileDone(
        manifestDone: Long, diskSize: Long, segmentLength: Long
    ): Long
    external fun nativeAdaptiveStreams(total: Long, rangeOk: Boolean): Int
    external fun nativeCategoryRoute(name: String): String
    external fun nativeMagicFinding(name: String, head: ByteArray): String
}
