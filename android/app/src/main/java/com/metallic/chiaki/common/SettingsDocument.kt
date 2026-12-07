// SPDX-License-Identifier: LicenseRef-AGPL-3.0-only-OpenSSL
package com.metallic.chiaki.common

import com.squareup.moshi.JsonAdapter
import com.squareup.moshi.JsonDataException
import com.squareup.moshi.JsonReader
import okio.buffer
import okio.source
import java.io.InputStream

internal const val SETTINGS_FORMAT = "chiaki-settings"
internal const val SETTINGS_VERSION = 2
internal class UnsupportedSettingsVersion : Exception()

internal fun <T : Any> readSettingsDocument(input: InputStream, adapter: JsonAdapter<T>): T =
    input.source().buffer().use { source ->
        val reader = JsonReader.of(source)
        var format: String? = null
        var version: Int? = null
        var data: Any? = null
        var sawSettings = false
        reader.beginObject()
        while (reader.hasNext()) {
            when (reader.nextName()) {
                "format" -> {
                    if (format != null) throw JsonDataException("Duplicate format")
                    format = reader.nextString()
                }
                "version" -> {
                    if (version != null) throw JsonDataException("Duplicate version")
                    version = reader.nextInt()
                }
                "settings" -> {
                    if (sawSettings) throw JsonDataException("Duplicate settings")
                    sawSettings = true
                    data = reader.readJsonValue()
                }
                else -> reader.skipValue()
            }
        }
        reader.endObject()
        if (reader.peek() != JsonReader.Token.END_DOCUMENT || format != SETTINGS_FORMAT || version == null || data == null)
            throw JsonDataException("Invalid settings document")
        if (version != SETTINGS_VERSION) throw UnsupportedSettingsVersion()
        adapter.fromJsonValue(data) ?: throw JsonDataException("Missing settings")
    }

// Both rp_regist_key and rp_key are fixed-size protocol fields in chiaki/regist.h.
internal fun checkedRegistrationKey(bytes: ByteArray): ByteArray {
    if (bytes.size != 16) throw JsonDataException("Invalid registration key length")
    return bytes
}
