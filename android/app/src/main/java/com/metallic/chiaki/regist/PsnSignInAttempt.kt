// SPDX-License-Identifier: LicenseRef-AGPL-3.0-only-OpenSSL
package com.metallic.chiaki.regist

import android.content.Context
import com.metallic.chiaki.common.PsnAccount

/**
 * A network response is merely prepared. Only the current, still-visible login
 * attempt may persist it, on the UI thread, after checking the lifecycle.
 */
internal class PsnSignInAttempt(context: Context, private val purpose: PsnAuth.Purpose) {
    companion object {
        private val lock = Any()
        private var generation = 0L
    }

    private val account = PsnAccount(context.applicationContext)
    private val id: Long
    private val ticket: Long?
    private var active = true

    init {
        synchronized(lock) {
            id = ++generation
            ticket = if(purpose == PsnAuth.Purpose.INTERNET_PLAY) account.beginSignIn() else null
        }
    }

    data class Prepared(val accountId: String?, val signIn: PsnAccount.PreparedSignIn?)

    fun prepare(code: String): Prepared = when(purpose) {
        PsnAuth.Purpose.REGISTRATION -> Prepared(PsnAuth.fetchAccountId(code), null)
        PsnAuth.Purpose.INTERNET_PLAY -> Prepared(null, account.prepareSignIn(code))
    }

    fun complete(prepared: Prepared): String? = synchronized(lock) {
        if(!active || id != generation) throw PsnAccount.SelectionChangedException()
        if(ticket != null) account.completeSignIn(ticket, requireNotNull(prepared.signIn))
        active = false
        prepared.accountId
    }

    fun close() {
        synchronized(lock) {
            if(active) {
                active = false
                if(id == generation) generation++
                ticket?.let { account.cancelSignIn(it) }
            }
        }
    }
}
