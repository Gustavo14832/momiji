// SPDX-License-Identifier: LicenseRef-AGPL-3.0-only-OpenSSL
package com.metallic.chiaki.common

import com.squareup.moshi.JsonDataException
import com.squareup.moshi.Moshi
import java.io.ByteArrayInputStream

private class CloseTracked(json: String): ByteArrayInputStream(json.toByteArray()) {
    var closed = false
    override fun close() {
        closed = true
        super.close()
    }
}

fun main() {
    // The envelope accepts a typed Moshi adapter. A map keeps this fixture independent of Room.
    val adapter = Moshi.Builder().build().adapter(Map::class.java)
    val good = """{"format":"chiaki-settings","version":2,"settings":{"manual_hosts":[]}}"""
    var passed = 0
    fun case(name: String, block: () -> Unit) {
        block()
        passed++
        println("PASS $name")
    }
    fun read(json: String): Map<*, *> {
        val source = CloseTracked(json)
        try {
            return readSettingsDocument(source, adapter)
        } finally {
            check(source.closed) { "Input left open" }
        }
    }
    fun reject(json: String) {
        val source = CloseTracked(json)
        check(runCatching { readSettingsDocument(source, adapter) }.isFailure)
        check(source.closed) { "Invalid input left open" }
    }
    case("v2 document") { check(read(good).containsKey("manual_hosts")) }
    case("reordered fields") { check(read("""{"settings":{"manual_hosts":[]},"version":2,"format":"chiaki-settings"}""") == read(good)) }
    case("unknown nested field") { check(read(good.replaceFirst("{","""{"future":{"list":[{"x":"y"}]},""")) == read(good)) }
    case("missing fields") {
        for (field in listOf("format", "version", "settings")) reject(good.replace("\"$field\"", "\"other\""))
    }
    case("unsupported version") { check(runCatching { read(good.replace(":2,", ":3,")) }.exceptionOrNull() is UnsupportedSettingsVersion) }
    case("invalid format") { reject(good.replace("chiaki-settings", "another-schema")) }
    case("reject trailing second document") { reject("$good $good") }
    case("reject trailing garbage") { reject("$good not-json") }
    case("allow trailing whitespace") { check(read("$good\n\t") == read(good)) }
    case("reject null payload") { reject("""{"settings":null,"format":"chiaki-settings","version":2}""") }
    case("reject duplicate envelope fields") {
        for (field in listOf(""""format":"chiaki-settings"""", """"version":2""", """"settings":{}"""))
            reject(good.replaceFirst("{", "{$field,"))
    }
    case("reject non-object payload for map adapter") { reject("""{"settings":[],"format":"chiaki-settings","version":2}""") }
    case("close truncated stream") { reject(good.dropLast(1)) }
    case("native registration key width") {
        check(checkedRegistrationKey(ByteArray(16)).size == 16)
        for (length in listOf(0, 15, 17, 32)) {
            check(runCatching { checkedRegistrationKey(ByteArray(length)) }.exceptionOrNull() is JsonDataException)
        }
    }
    println("$passed settings document host contracts passed")
}
