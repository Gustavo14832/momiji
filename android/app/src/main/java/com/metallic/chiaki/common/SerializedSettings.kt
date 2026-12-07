// SPDX-License-Identifier: LicenseRef-AGPL-3.0-only-OpenSSL

package com.metallic.chiaki.common

import android.app.Activity
import android.content.ActivityNotFoundException
import android.content.ClipData
import android.content.Intent
import android.net.Uri
import android.util.Base64
import androidx.appcompat.app.AlertDialog
import androidx.core.content.FileProvider
import androidx.room.*
import com.google.android.material.dialog.MaterialAlertDialogBuilder
import com.metallic.chiaki.R
import com.metallic.chiaki.lib.Target
import com.squareup.moshi.*
import io.reactivex.Completable
import io.reactivex.Single
import io.reactivex.android.schedulers.AndroidSchedulers
import io.reactivex.disposables.CompositeDisposable
import io.reactivex.disposables.Disposable
import io.reactivex.disposables.Disposables
import io.reactivex.rxkotlin.Singles
import io.reactivex.rxkotlin.addTo
import io.reactivex.schedulers.Schedulers
import okio.Buffer
import java.io.File
import java.io.IOException

@JsonClass(generateAdapter = true)
class SerializedRegisteredHost(
	@Json(name = "target") val target: Target,
	@Json(name = "ap_ssid") val apSsid: String?,
	@Json(name = "ap_bssid") val apBssid: String?,
	@Json(name = "ap_key") val apKey: String?,
	@Json(name = "ap_name") val apName: String?,
	@Json(name = "server_mac") val serverMac: MacAddress,
	@Json(name = "server_nickname") val serverNickname: String?,
	@Json(name = "rp_regist_key") val rpRegistKey: ByteArray,
	@Json(name = "rp_key_type") val rpKeyType: Int,
	@Json(name = "rp_key") val rpKey: ByteArray
){
	constructor(registeredHost: RegisteredHost) : this(
		registeredHost.target,
		registeredHost.apSsid,
		registeredHost.apBssid,
		registeredHost.apKey,
		registeredHost.apName,
		registeredHost.serverMac,
		registeredHost.serverNickname,
		registeredHost.rpRegistKey,
		registeredHost.rpKeyType,
		registeredHost.rpKey
	)
}

@JsonClass(generateAdapter = true)
class SerializedManualHost(
	@Json(name = "host") val host: String,
	@Json(name = "server_mac") val serverMac: MacAddress?
)

@JsonClass(generateAdapter = true)
data class SerializedSettings(
	@Json(name = "registered_hosts") val registeredHosts: List<SerializedRegisteredHost>,
	@Json(name = "manual_hosts") val manualHosts: List<SerializedManualHost>
)
{
	companion object
	{
		fun fromDatabase(db: AppDatabase) = Singles.zip(
			db.registeredHostDao().getAll().firstOrError(),
			db.manualHostDao().getAll().firstOrError()
		) { registeredHosts, manualHosts ->
			SerializedSettings(
				registeredHosts.map { SerializedRegisteredHost(it) },
				manualHosts.map {  manualHost ->
					SerializedManualHost(
						manualHost.host,
						manualHost.registeredHost?.let { registeredHostId ->
							registeredHosts.firstOrNull { it.id == registeredHostId }
						}?.serverMac
					)
				})
		}
	}
}

private class ByteArrayJsonAdapter
{
	@ToJson fun toJson(byteArray: ByteArray) = Base64.encodeToString(byteArray, Base64.NO_WRAP)
	@FromJson fun fromJson(string: String) = checkedRegistrationKey(Base64.decode(string, Base64.DEFAULT))
}

private fun moshi() =
	Moshi.Builder()
	.add(MacAddressJsonAdapter())
	.add(ByteArrayJsonAdapter())
	.build()

private fun Moshi.serializedSettingsAdapter() =
	adapter(SerializedSettings::class.java)
	.serializeNulls()

fun exportAllSettings(db: AppDatabase) = SerializedSettings.fromDatabase(db)
	.subscribeOn(Schedulers.io())
	.map {
		val buffer = Buffer()
		val writer = JsonWriter.of(buffer)
		val adapter = moshi().serializedSettingsAdapter()
		writer.indent = "  "
		writer.
			beginObject()
			.name("format").value(SETTINGS_FORMAT)
			.name("version").value(SETTINGS_VERSION)
		writer.name("settings")
		adapter.toJson(writer, it)
		writer.endObject()
		buffer.readUtf8()
	}

private fun Activity.canShowSettingsDialog() = !isFinishing && !isDestroyed

private fun showSettingsError(activity: Activity, message: Int) {
    if(activity.canShowSettingsDialog())
        MaterialAlertDialogBuilder(activity)
            .setMessage(message)
            .setPositiveButton(android.R.string.ok, null)
            .show()
}

fun exportAndShareAllSettings(activity: Activity): Disposable {
    val db = getDatabase(activity)
    return exportAllSettings(db).map { json ->
        val dir = File(activity.cacheDir, "export_settings")
        if(!dir.isDirectory && !dir.mkdirs() && !dir.isDirectory) throw IOException()
        // Each chooser grants access to its own immutable snapshot.
        val file = File.createTempFile("chiaki-settings-", ".json", dir)
        try {
            file.writeText(json, Charsets.UTF_8)
        } catch(error: IOException) {
            file.delete()
            throw error
        }
        file
    }.observeOn(AndroidSchedulers.mainThread()).subscribe({ file ->
        if(!activity.canShowSettingsDialog()) {
            file.delete()
            return@subscribe
        }
        try {
            val uri = FileProvider.getUriForFile(activity, fileProviderAuthority, file, "chiaki-settings.json")
            val share = Intent(Intent.ACTION_SEND).apply {
                addFlags(Intent.FLAG_GRANT_READ_URI_PERMISSION)
                type = "application/json"
                putExtra(Intent.EXTRA_STREAM, uri)
                clipData = ClipData.newRawUri("", uri)
            }
            activity.startActivity(Intent.createChooser(share, activity.getString(R.string.action_export_settings)))
        } catch(error: ActivityNotFoundException) {
            file.delete()
            showSettingsError(activity, R.string.settings_share_unavailable)
        } catch(error: SecurityException) {
            file.delete()
            showSettingsError(activity, R.string.settings_share_unavailable)
        } catch(error: IllegalArgumentException) {
            file.delete()
            showSettingsError(activity, R.string.settings_export_error)
        }
    }, { showSettingsError(activity, R.string.settings_export_error) })
}

private fun AlertDialog.closeWith(owner: CompositeDisposable) {
    val dismiss = Disposables.fromAction { if(isShowing) dismiss() }
    setOnDismissListener { owner.delete(dismiss) }
    owner.add(dismiss)
}

fun importSettingsFromUri(activity: Activity, uri: Uri, disposable: CompositeDisposable) {
    fun canShow() = !disposable.isDisposed && activity.canShowSettingsDialog()
    fun failure(message: Int) {
        if(canShow()) MaterialAlertDialogBuilder(activity)
            .setMessage(activity.getString(R.string.alert_message_import_failed, activity.getString(message)))
            .setPositiveButton(R.string.action_import_failed_ack, null)
            .show().closeWith(disposable)
    }
    val db = getDatabase(activity)
    Single.fromCallable {
        val adapter = moshi().serializedSettingsAdapter()
        val stream = activity.contentResolver.openInputStream(uri) ?: throw IOException()
        readSettingsDocument(stream, adapter)
    }.subscribeOn(Schedulers.io()).observeOn(AndroidSchedulers.mainThread())
        .subscribe({ settings ->
            if(!canShow()) return@subscribe
            val registered = settings.registeredHosts.joinToString("") { "\n - ${it.serverNickname ?: "?"} / ${it.serverMac}" }
            val unregistered = activity.getString(R.string.display_host_not_registered)
            val manual = settings.manualHosts.joinToString("") { "\n - ${it.host} / ${it.serverMac ?: unregistered}" }
            MaterialAlertDialogBuilder(activity)
                .setTitle(R.string.alert_title_import)
                .setMessage(activity.getString(R.string.alert_message_import, registered.ifEmpty { "-" }, manual.ifEmpty { "-" }))
                .setNegativeButton(R.string.action_import_cancel, null)
                .setPositiveButton(R.string.action_import_import) { _, _ ->
                    if(canShow()) db.importDao().importCompletable(settings)
                        .subscribeOn(Schedulers.io()).observeOn(AndroidSchedulers.mainThread())
                        .subscribe({}, { failure(R.string.settings_import_error_save) })
                        .addTo(disposable)
                }
                .show().closeWith(disposable)
        }, { error ->
            failure(when(error) {
                is UnsupportedSettingsVersion -> R.string.settings_import_error_version
                is JsonDataException, is JsonEncodingException, is java.io.EOFException,
                is IllegalArgumentException -> R.string.settings_import_error_format
                else -> R.string.settings_import_error_read
            })
        }).addTo(disposable)
}

@Dao
abstract class ImportDao
{
	@Insert
	abstract fun insertRegisteredHosts(hosts: List<RegisteredHost>)

	@Insert
	abstract fun insertManualHosts(hosts: List<ManualHost>)

	class IdWithMac(val id: Long, val mac: MacAddress)

	@Query("SELECT id, server_mac AS mac FROM registered_host WHERE server_mac IN (:macs)")
	abstract fun registeredHostsByMac(macs: List<MacAddress>): List<IdWithMac>

	// Room only wraps open methods in a transaction, and needs a name that isn't a Java keyword for that
	@Transaction
	open fun importSettings(settings: SerializedSettings)
	{
		insertRegisteredHosts(
			settings.registeredHosts.map {
				RegisteredHost(
					target = it.target,
					apSsid = it.apSsid,
					apBssid = it.apBssid,
					apKey = it.apKey,
					apName = it.apName,
					serverMac = it.serverMac,
					serverNickname = it.serverNickname,
					rpRegistKey = it.rpRegistKey,
					rpKeyType = it.rpKeyType,
					rpKey = it.rpKey
				)
		})

		val macs = settings.manualHosts.mapNotNull { it.serverMac }.distinct()
		val idMacs = macs.chunked(999).flatMap { registeredHostsByMac(it) }

		insertManualHosts(
			settings.manualHosts.map {
				ManualHost(
					host = it.host,
					registeredHost = idMacs.firstOrNull { regHost -> regHost.mac == it.serverMac }?.id
				)
		})
	}
}

private fun ImportDao.importCompletable(settings: SerializedSettings) = Completable.fromCallable { importSettings(settings) }
