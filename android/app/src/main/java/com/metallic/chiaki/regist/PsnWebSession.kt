// SPDX-License-Identifier: LicenseRef-AGPL-3.0-only-OpenSSL
package com.metallic.chiaki.regist

import android.os.Handler
import android.os.Looper
import android.webkit.CookieManager
import android.webkit.WebStorage
import android.util.Log

/** Serializes process-global WebView cookie cleanup; only the current owner may load. */
internal class PsnWebSession {
    companion object {
        private data class Task(val owner: Long, val after: ((Boolean) -> Unit)?)
        private val main = Handler(Looper.getMainLooper())
        private var sequence = 0L
        private var owner = 0L
        private var pending: Task? = null
        private var clearing = false

        private fun checkMain() = check(Looper.myLooper() == Looper.getMainLooper())

        private fun drain() {
            if(clearing) return
            val task = pending ?: return
            pending = null
            clearing = true
            fun finished(ok: Boolean) {
                main.post {
                    // Do not load a new sign-in if cleanup itself failed.
                    val cleaned = ok && runCatching { WebStorage.getInstance().deleteAllData() }.isSuccess
                    clearing = false
                    if(!cleaned) Log.w("PsnWebSession", "Cookie cleanup failed")
                    try {
                        if(task.owner == owner) task.after?.invoke(cleaned)
                    } finally {
                        drain()
                    }
                }
            }
            try {
                CookieManager.getInstance().removeAllCookies { _ -> finished(true) }
            } catch(error: RuntimeException) {
                Log.w("PsnWebSession", "Cookie cleanup failed", error)
                finished(false)
            }
        }
    }

    private val id: Long
    init {
        checkMain()
        id = ++sequence
        owner = id
    }

    fun clearThen(after: (Boolean) -> Unit) {
        checkMain()
        if(id != owner) return
        pending = Task(id, after)
        drain()
    }

    fun close() {
        checkMain()
        if(id != owner) return
        owner = 0L
        pending = Task(0L, null)
        drain()
    }
}
