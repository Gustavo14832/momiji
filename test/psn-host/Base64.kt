package android.util

object Base64 {
    const val DEFAULT = 0
    fun decode(value: String, flags: Int): ByteArray {
        require(flags == DEFAULT)
        return java.util.Base64.getDecoder().decode(value)
    }
}
