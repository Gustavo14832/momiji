// SPDX-License-Identifier: LicenseRef-AGPL-3.0-only-OpenSSL
import android.content.Context
import com.metallic.chiaki.common.PsnAccount
import com.metallic.chiaki.main.PsnConsoleRefresh
import com.metallic.chiaki.regist.PsnAuth
import com.metallic.chiaki.regist.PsnWebSession
import android.webkit.CookieManager
import android.webkit.WebStorage
import android.os.Handler
import com.metallic.chiaki.regist.PsnAuth.Purpose.*
import com.metallic.chiaki.regist.PsnSignInAttempt
import java.io.IOException
import java.util.concurrent.CountDownLatch
import java.util.concurrent.ExecutionException
import java.util.concurrent.Executors
import java.util.concurrent.TimeUnit
import java.util.concurrent.atomic.AtomicInteger

private var passed = 0
private fun test(name: String, block: (Context) -> Unit) {
    PsnAuth.refresh = { error("Unexpected refresh") }
    block(Context())
    println("PASS $name")
    passed++
}
private inline fun <reified T : Throwable> expect(block: () -> Unit) {
    val e = runCatching(block).exceptionOrNull()
    check(e is T) { "Expected ${T::class.simpleName}, got ${e?.javaClass?.simpleName}" }
}
private fun refreshed() = PsnAuth.Tokens("renewed", "rotated", Long.MAX_VALUE)
private fun waitFor(latch: CountDownLatch) = check(latch.await(5, TimeUnit.SECONDS))
private fun staleRefresh(fail: Boolean) {
    val account = PsnAccount(Context())
    account.signIn("expired")
    val started = CountDownLatch(1)
    val resume = CountDownLatch(1)
    PsnAuth.refresh = {
        started.countDown()
        waitFor(resume)
        if (fail) throw PsnAuth.SignInRejectedException(401)
        refreshed()
    }
    val worker = Executors.newSingleThreadExecutor()
    try {
        val pending = worker.submit<String> { account.accessToken() }
        waitFor(started)
        account.signIn("new-account")
        resume.countDown()
        val error = runCatching { pending.get(5, TimeUnit.SECONDS) }.exceptionOrNull()
        check(error is ExecutionException && error.cause is PsnAccount.SelectionChangedException)
        check(account.credentials().accessToken == "new-account")
    } finally {
        resume.countDown()
        worker.shutdownNow()
    }
}

fun main() {
    test("credentials preserved in the existing file") { ctx ->
        val account = PsnAccount(ctx)
        account.signIn("first")
        val reopened = PsnAccount(ctx)
        check(reopened.isSignedIn && reopened.onlineId == "first")
        check(reopened.credentials().accountId.contentEquals(byteArrayOf(1,2,3,4,5,6,7,8)))
        check(reopened.accessToken() == "first")
    }
    test("reject corrupt stored account ID") { ctx ->
        val account = PsnAccount(ctx)
        account.signIn("first")
        for (bad in listOf("invalid!", "AQI=")) {
            ctx.getSharedPreferences("psn_account", 0).edit().putString("account_id", bad).commit()
            check(!account.isSignedIn)
            expect<PsnAuth.SignInRejectedException> { account.credentials() }
        }
    }
    test("empty access token with valid refresh") { ctx ->
        val account = PsnAccount(ctx)
        account.signIn("first")
        ctx.getSharedPreferences("psn_account", 0).edit().putString("access_token", "").commit()
        PsnAuth.refresh = { refreshed() }
        check(account.accessToken() == "renewed")
    }
    test("damaged expiry cannot wrap into future") { ctx ->
        val account = PsnAccount(ctx)
        account.signIn("first")
        ctx.getSharedPreferences("psn_account", 0).edit().putLong("expires_at", Long.MIN_VALUE).commit()
        PsnAuth.refresh = { refreshed() }
        check(account.accessToken() == "renewed")
    }
    test("transient failure preserves account and allows retry") { ctx ->
        val account = PsnAccount(ctx)
        account.signIn("expired")
        PsnAuth.refresh = { throw IOException("offline") }
        expect<IOException> { account.accessToken() }
        check(account.isSignedIn)
        PsnAuth.refresh = { refreshed() }
        check(account.accessToken() == "renewed")
    }
    test("current 401 expires selection") { ctx ->
        val account = PsnAccount(ctx)
        account.signIn("expired")
        PsnAuth.refresh = { throw PsnAuth.SignInRejectedException(401) }
        expect<PsnAuth.SignInRejectedException> { account.accessToken() }
        check(!account.isSignedIn)
    }
    test("old success cannot overwrite selection") { staleRefresh(false) }
    test("old rejection cannot clear new selection") { staleRefresh(true) }
    test("concurrent refresh calls share one request") { ctx ->
        val account = PsnAccount(ctx)
        account.signIn("expired")
        val calls = AtomicInteger()
        val start = CountDownLatch(1)
        val ready = CountDownLatch(6)
        val workers = Executors.newFixedThreadPool(6)
        PsnAuth.refresh = { calls.incrementAndGet(); refreshed() }
        try {
            val jobs = (1..6).map { workers.submit<String> {
                ready.countDown()
                waitFor(start)
                account.accessToken()
            } }
            waitFor(ready)
            start.countDown()
            check(jobs.all { it.get(5, TimeUnit.SECONDS) == "renewed" } && calls.get() == 1)
        } finally {
            start.countDown()
            workers.shutdownNow()
        }
    }
    test("registration returns ID without saving account") { ctx ->
        val attempt = PsnSignInAttempt(ctx, REGISTRATION)
        check(attempt.complete(attempt.prepare("reg")) == PsnAuth.id)
        check(!PsnAccount(ctx).isSignedIn)
    }
    test("cancel rejects prepared internet sign-in") { ctx ->
        val attempt = PsnSignInAttempt(ctx, INTERNET_PLAY)
        val prepared = attempt.prepare("first")
        attempt.close()
        attempt.close()
        expect<PsnAccount.SelectionChangedException> { attempt.complete(prepared) }
        check(!PsnAccount(ctx).isSignedIn)
    }
    test("latest attempt owns completion") { ctx ->
        val first = PsnSignInAttempt(ctx, INTERNET_PLAY)
        val older = first.prepare("old")
        val second = PsnSignInAttempt(ctx, INTERNET_PLAY)
        expect<PsnAccount.SelectionChangedException> { first.complete(older) }
        first.close()
        val current = second.prepare("new")
        check(second.complete(current) == null)
        expect<PsnAccount.SelectionChangedException> { second.complete(current) }
        check(PsnAccount(ctx).onlineId == "new")
    }
    test("sign-out blocks pending login") { ctx ->
        val attempt = PsnSignInAttempt(ctx, INTERNET_PLAY)
        val result = attempt.prepare("stale")
        PsnAccount(ctx).signOut()
        expect<PsnAccount.SelectionChangedException> { attempt.complete(result) }
        check(!PsnAccount(ctx).isSignedIn)
    }
    test("same account signed in again changes revision") { ctx ->
        val account = PsnAccount(ctx)
        account.signIn("same")
        val old = account.selectionRevision
        account.signIn("same")
        expect<PsnAccount.SelectionChangedException> { account.credentials(old) }
    }
    test("console cache refresh coalesces including forced requests") {
        val cache = PsnConsoleRefresh(60)
        check(cache.select(1) && !cache.select(1))
        val request = checkNotNull(cache.begin(10, false))
        check(cache.begin(11, true) == null)
        check(cache.finish(request, 1, 12))
        check(!cache.finish(request, 1, null))
    }
    test("console TTL begins at success and expires on boundary") {
        val cache = PsnConsoleRefresh(60)
        cache.select(1)
        check(cache.finish(checkNotNull(cache.begin(0, false)), 1, 45))
        check(cache.begin(104, false) == null)
        check(cache.begin(105, false) != null)
    }
    test("manual refresh bypasses TTL") {
        val cache = PsnConsoleRefresh(60)
        cache.select(1)
        check(cache.finish(checkNotNull(cache.begin(1, false)), 1, 5))
        check(cache.begin(6, true) != null)
    }
    test("failed refresh does not start TTL") {
        val cache = PsnConsoleRefresh(60)
        cache.select(1)
        check(cache.finish(checkNotNull(cache.begin(1, false)), 1, null))
        check(cache.begin(2, false) != null)
    }
    test("wrong selection cannot publish console result") {
        val cache = PsnConsoleRefresh(60)
        cache.select(1)
        val request = checkNotNull(cache.begin(1, false))
        check(!cache.finish(request, 2, 10))
        check(cache.select(2) && !cache.finish(request, 2, 11))
        check(cache.begin(12, false) != null)
    }
    test("logout invalidates in-flight console callback") {
        val cache = PsnConsoleRefresh(60)
        cache.select(1)
        val request = checkNotNull(cache.begin(1, false))
        cache.invalidate()
        check(!cache.finish(request, 1, 3))
        check(cache.begin(4, false) != null)
    }
    test("account switch discards previous console TTL") {
        val cache = PsnConsoleRefresh(60)
        cache.select(1)
        check(cache.finish(checkNotNull(cache.begin(1, false)), 1, 3))
        cache.select(2)
        check(cache.begin(4, false) != null)
    }
    test("empty cookie jar still permits login") {
        val session = PsnWebSession()
        var result: Boolean? = null
        session.clearThen { result = it }
        CookieManager.finish(false)
        Handler.runPosted()
        check(result == true)
    }
    test("failed cleanup is visible and retryable") {
        val session = PsnWebSession()
        val results = mutableListOf<Boolean>()
        CookieManager.fail = true
        session.clearThen { results.add(it) }
        Handler.runPosted()
        CookieManager.fail = false
        session.clearThen { results.add(it) }
        CookieManager.finish(true)
        Handler.runPosted()
        check(results == listOf(false, true))
    }
    test("superseded WebView cannot navigate after cookie callback") {
        val first = PsnWebSession()
        val results = mutableListOf<String>()
        first.clearThen { results.add("old") }
        val second = PsnWebSession()
        second.clearThen { if (it) results.add("new") }
        first.close()
        CookieManager.finish(true)
        Handler.runPosted()
        check(results.isEmpty())
        CookieManager.finish(true)
        Handler.runPosted()
        check(results == listOf("new"))
    }
    test("closing WebView suppresses in-flight callback") {
        val session = PsnWebSession()
        session.clearThen { error("Callback after closing") }
        session.close()
        CookieManager.finish(true)
        Handler.runPosted()
        CookieManager.finish(false)
        Handler.runPosted()
    }
    test("failure clearing WebStorage prevents navigation") {
        val session = PsnWebSession()
        WebStorage.fail = true
        var result: Boolean? = null
        session.clearThen { result = it }
        CookieManager.finish(true)
        Handler.runPosted()
        WebStorage.fail = false
        check(result == false)
    }
    println("$passed JVM host contracts passed")
}
