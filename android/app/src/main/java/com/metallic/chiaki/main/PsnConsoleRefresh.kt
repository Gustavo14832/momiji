// SPDX-License-Identifier: LicenseRef-AGPL-3.0-only-OpenSSL
package com.metallic.chiaki.main

/** Main-thread state for a single account's console list. Times use elapsedRealtime(). */
internal class PsnConsoleRefresh(private val intervalMs: Long) {
    private var selection: Long? = null
    private var generation = 0L
    private var active = false
    private var lastSuccessMs: Long? = null

    fun select(revision: Long): Boolean {
        if (selection == revision) return false
        invalidate()
        selection = revision
        return true
    }

    fun invalidate() {
        generation++
        active = false
        lastSuccessMs = null
    }

    fun begin(nowMs: Long, force: Boolean): Long? {
        if (active || (!force && lastSuccessMs?.let { nowMs - it < intervalMs } == true)) return null
        active = true
        return ++generation
    }

    fun finish(ticket: Long, currentRevision: Long, successAtMs: Long?): Boolean {
        if (!active || ticket != generation || currentRevision != selection) return false
        active = false
        if (successAtMs != null) lastSuccessMs = successAtMs
        return true
    }
}
