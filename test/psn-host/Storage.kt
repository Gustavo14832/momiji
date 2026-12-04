// JVM test boundary for the Android private SharedPreferences API used by PsnAccount.
package android.content

class Context {
    companion object { const val MODE_PRIVATE = 0 }
    val applicationContext get() = this
    private val files = mutableMapOf<String, SharedPreferences>()
    fun getSharedPreferences(name: String, mode: Int): SharedPreferences {
        require(mode == MODE_PRIVATE)
        return files.getOrPut(name) { SharedPreferences() }
    }
}
class SharedPreferences {
    private val values = mutableMapOf<String, Any?>()
    fun getString(key: String, default: String?) = values[key] as String? ?: default
    fun getLong(key: String, default: Long) = values[key] as Long? ?: default
    fun edit() = Editor()
    inner class Editor {
        private val changes = mutableMapOf<String, Any?>()
        private var clearFirst = false
        fun putString(key: String, value: String?) = apply { changes[key] = value }
        fun putLong(key: String, value: Long) = apply { changes[key] = value }
        fun clear() = apply { clearFirst = true }
        fun commit(): Boolean {
            if (clearFirst) values.clear()
            values.putAll(changes)
            return true
        }
    }
}
