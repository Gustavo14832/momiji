// SPDX-License-Identifier: LicenseRef-AGPL-3.0-only-OpenSSL
package com.metallic.chiaki.main

/** RecyclerView IDs for the current snapshot. Repeated network records must still have unique IDs. */
internal class ConsoleRowIds {
    private var nextId = 0L
    private var previous = emptyMap<String, List<Long>>()

    fun assign(keys: List<String>): List<Long> {
        val current = mutableMapOf<String, MutableList<Long>>()
        val ids = keys.map { key ->
            val occurrences = current.getOrPut(key) { mutableListOf() }
            val id = previous[key]?.getOrNull(occurrences.size) ?: nextId++
            occurrences.add(id)
            id
        }
        previous = current
        return ids
    }
}
