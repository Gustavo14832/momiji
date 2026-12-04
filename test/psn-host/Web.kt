package android.webkit

class CookieManager {
    companion object {
        private val instance = CookieManager()
        private var callback: ((Boolean) -> Unit)? = null
        var fail = false
        fun getInstance() = instance
        fun finish(removedCookies: Boolean) {
            val completed = checkNotNull(callback)
            callback = null
            completed(removedCookies)
        }
    }
    fun removeAllCookies(done: (Boolean) -> Unit) {
        check(!fail)
        check(callback == null) { "Concurrent cookie cleanup" }
        callback = done
    }
}
class WebStorage {
    companion object {
        private val instance = WebStorage()
        var fail = false
        fun getInstance() = instance
    }
    fun deleteAllData() { check(!fail) }
}
