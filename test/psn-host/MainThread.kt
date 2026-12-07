package android.os

class Looper {
    companion object {
        private val main = Looper()
        fun getMainLooper() = main
        fun myLooper() = main
    }
}
class Handler(looper: Looper) {
    init { require(looper == Looper.getMainLooper()) }
    companion object {
        private val queue = java.util.ArrayDeque<() -> Unit>()
        fun runPosted() {
            while (queue.isNotEmpty()) queue.removeFirst().invoke()
        }
    }
    fun post(block: () -> Unit) = queue.add(block)
}
