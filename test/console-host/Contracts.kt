import com.metallic.chiaki.common.*
import com.metallic.chiaki.lib.DiscoveryHost
import com.metallic.chiaki.main.ConsoleRowIds

fun main() {
    val manual = ManualDisplayHost(null, ManualHost(42, "example.test"))
    val psn = PsnDisplayHost(null, "living room", byteArrayOf(42), true)
    val discovered = DiscoveredDisplayHost(null, DiscoveryHost("42", "example.test", "PS5", true))
    val original = listOf(manual, psn, discovered)
    val allocator = ConsoleRowIds()
    val ids = allocator.assign(original.map { it.rowKey })
    check(ids.distinct().size == 3 && -1L !in ids)
    val renamed = PsnDisplayHost(null, "new name", byteArrayOf(42), true)
    val edited = ManualDisplayHost(null, ManualHost(42, "other.test"))
    val moved = DiscoveredDisplayHost(null, discovered.discoveredHost.copy(hostAddr = "other.test"))
    check(renamed != psn && edited != manual && moved != discovered)
    check(allocator.assign(listOf(moved, edited, renamed).map { it.rowKey }) == listOf(ids[2], ids[0], ids[1]))
    val unknown = DiscoveredDisplayHost(null, DiscoveryHost(null, "fallback.test", null, true))
    check(unknown.rowKey == "discovery:fallback.test")
    val duplicates = allocator.assign(listOf(psn.rowKey, psn.rowKey, unknown.rowKey))
    check(duplicates[0] == ids[1] && duplicates.distinct().size == 3)
    check(allocator.assign(listOf(unknown.rowKey, psn.rowKey, psn.rowKey)) ==
          listOf(duplicates[2], duplicates[0], duplicates[1]))
    check(allocator.assign(emptyList()).isEmpty())
    check(allocator.assign(listOf(manual.rowKey)).single() !in ids + duplicates)
    println("Console row identity: namespaces, PSN rename, manual edit, discovery address change, fallback, duplicates, reorder and removal passed")
}
