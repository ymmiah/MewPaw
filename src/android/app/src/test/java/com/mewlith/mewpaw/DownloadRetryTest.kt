package com.mewlith.mewpaw

import org.junit.Assert.assertEquals
import org.junit.Assert.assertFalse
import org.junit.Assert.assertTrue
import org.junit.Test

class DownloadRetryTest {
    @Test fun permanentFailuresNeverRetry() {
        assertFalse(DownloadRetryPolicy.shouldRetry(permanent = true, attemptsMade = 1))
        assertFalse(DownloadRetryPolicy.shouldRetry(permanent = true, attemptsMade = 4))
    }

    @Test fun transientFailuresRetryUpToFiveAttemptsTotal() {
        assertEquals(5, DownloadRetryPolicy.MAX_ATTEMPTS)
        assertTrue(DownloadRetryPolicy.shouldRetry(permanent = false, attemptsMade = 1))
        assertTrue(DownloadRetryPolicy.shouldRetry(permanent = false, attemptsMade = 4))
        assertFalse(DownloadRetryPolicy.shouldRetry(permanent = false, attemptsMade = 5))
        assertFalse(DownloadRetryPolicy.shouldRetry(permanent = false, attemptsMade = 6))
    }
}
