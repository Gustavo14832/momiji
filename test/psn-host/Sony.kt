// Deterministic Sony HTTP boundary; no network or user accounts.
package com.metallic.chiaki.regist

import java.io.IOException

object PsnAuth {
    enum class Purpose { REGISTRATION, INTERNET_PLAY }
    data class Tokens(val accessToken: String, val refreshToken: String, val expiresAtMs: Long)
    data class Account(val accountId: String, val onlineId: String)
    class SignInRejectedException(status: Int): IOException("HTTP $status")
    val id = "AQIDBAUGBwg="
    var refresh: (String) -> Tokens = { error("Unexpected refresh") }
    fun fetchTokens(code: String, purpose: Purpose): Tokens {
        check(purpose == Purpose.INTERNET_PLAY)
        return Tokens(code, "test-refresh", if (code == "expired") 1L else Long.MAX_VALUE)
    }
    fun fetchAccount(code: String) = Account(id, code)
    fun fetchAccountId(code: String): String {
        require(code.isNotBlank())
        return id
    }
    fun refreshTokens(value: String) = refresh(value)
}
