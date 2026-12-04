// SPDX-License-Identifier: LicenseRef-AGPL-3.0-only-OpenSSL

package com.metallic.chiaki.common

import android.content.Context
import android.util.Base64
import androidx.core.content.edit
import com.metallic.chiaki.regist.PsnAuth
import java.io.IOException

/**
 * PSN credentials stay in the existing private preference file. A selection revision
 * distinguishes explicit sign-ins/sign-outs, even when the same account signs in again.
 * No storage lock is held during a network request.
 */
class PsnAccount(context: Context)
{
    companion object {
        private const val FILE = "psn_account"
        private const val KEY_ACCESS_TOKEN = "access_token"
        private const val KEY_REFRESH_TOKEN = "refresh_token"
        private const val KEY_EXPIRES_AT = "expires_at"
        private const val KEY_ACCOUNT_ID = "account_id"
        private const val KEY_ONLINE_ID = "online_id"
        private const val REFRESH_MARGIN_MS = 5 * 60 * 1000L
        private val lock = Any()
        private val refreshLock = Any()
        private var revision = 0L
        private var attempt = 0L
    }
    class SelectionChangedException : IOException("PSN account selection changed")
    class PreparedSignIn internal constructor(
        internal val tokens: PsnAuth.Tokens,
        internal val account: PsnAuth.Account
    )
    class Credentials(val accessToken: String, val accountId: ByteArray, val revision: Long)
    private val preferences = context.applicationContext.getSharedPreferences(FILE, Context.MODE_PRIVATE)

    val selectionRevision get() = synchronized(lock) { revision }
    val isSignedIn get() = synchronized(lock) {
        !preferences.getString(KEY_REFRESH_TOKEN, null).isNullOrEmpty() && readAccountId() != null
    }
    val onlineId: String? get() = synchronized(lock) { preferences.getString(KEY_ONLINE_ID, null) }
    val accountId: ByteArray? get() = synchronized(lock) { readAccountId() }

    private fun readAccountId() = preferences.getString(KEY_ACCOUNT_ID, null)
        ?.let { runCatching { Base64.decode(it, Base64.DEFAULT) }.getOrNull() }
        ?.takeIf { it.size == 8 }

    fun beginSignIn(): Long = synchronized(lock) { ++attempt }

    fun cancelSignIn(ticket: Long) {
        synchronized(lock) { if (ticket == attempt) attempt++ }
    }

    fun prepareSignIn(code: String): PreparedSignIn {
        val tokens = PsnAuth.fetchTokens(code, PsnAuth.Purpose.INTERNET_PLAY)
        return PreparedSignIn(tokens, PsnAuth.fetchAccount(tokens.accessToken))
    }

    fun completeSignIn(ticket: Long, prepared: PreparedSignIn) = synchronized(lock) {
        if (ticket != attempt) throw SelectionChangedException()
        preferences.edit(commit = true) {
            putTokens(prepared.tokens)
            putString(KEY_ACCOUNT_ID, prepared.account.accountId)
            putString(KEY_ONLINE_ID, prepared.account.onlineId)
        }
        attempt++
        revision++
    }

    fun signIn(code: String) {
        val ticket = beginSignIn()
        completeSignIn(ticket, prepareSignIn(code))
    }

    fun signOut() = synchronized(lock) {
        attempt++
        revision++
        preferences.edit(commit = true) { clear() }
    }

    private fun checkRevision(expected: Long) {
        if (revision != expected) throw SelectionChangedException()
    }

    private fun validToken(): String? {
        val access = preferences.getString(KEY_ACCESS_TOKEN, null)
        return access?.takeIf {
            it.isNotEmpty() && preferences.getLong(KEY_EXPIRES_AT, 0) > System.currentTimeMillis() + REFRESH_MARGIN_MS
        }
    }

    /** Share the refresh operation, but never hold the account-state lock over HTTP. */
    fun accessToken(expectedRevision: Long = selectionRevision): String {
        synchronized(lock) {
            checkRevision(expectedRevision)
            if (preferences.getString(KEY_REFRESH_TOKEN, null).isNullOrEmpty())
                throw PsnAuth.SignInRejectedException(401)
            validToken()?.let { return it }
        }
        return synchronized(refreshLock) refresh@ {
            val refresh = synchronized(lock) account@ {
                checkRevision(expectedRevision)
                val stored = preferences.getString(KEY_REFRESH_TOKEN, null)
                    ?.takeIf { it.isNotEmpty() } ?: throw PsnAuth.SignInRejectedException(401)
                validToken()?.let { return@account null }
                stored
            }
            if (refresh == null) {
                return@refresh synchronized(lock) {
                    checkRevision(expectedRevision)
                    validToken() ?: throw SelectionChangedException()
                }
            }
            val tokens = try {
                PsnAuth.refreshTokens(refresh)
            } catch (error: PsnAuth.SignInRejectedException) {
                synchronized(lock) {
                    checkRevision(expectedRevision)
                    // Leave the selection revision intact for this request's current 401 callback.
                    preferences.edit(commit = true) { clear() }
                }
                throw error
            }
            synchronized(lock) {
                checkRevision(expectedRevision)
                preferences.edit(commit = true) { putTokens(tokens) }
                tokens.accessToken
            }
        }
    }

    fun credentials(expectedRevision: Long = selectionRevision): Credentials {
        val token = accessToken(expectedRevision)
        return synchronized(lock) {
            checkRevision(expectedRevision)
            Credentials(token, readAccountId() ?: throw PsnAuth.SignInRejectedException(401), expectedRevision)
        }
    }

    private fun android.content.SharedPreferences.Editor.putTokens(tokens: PsnAuth.Tokens) {
        putString(KEY_ACCESS_TOKEN, tokens.accessToken)
        putString(KEY_REFRESH_TOKEN, tokens.refreshToken)
        putLong(KEY_EXPIRES_AT, tokens.expiresAtMs)
    }
}
