// SPDX-License-Identifier: LicenseRef-AGPL-3.0-only-OpenSSL

package com.metallic.chiaki.session

import android.content.Context
import android.content.Intent
import android.media.audiofx.AudioEffect
import android.os.Build
import android.util.Log

/**
 * Announce the real AAudio playback session to an installed equalizer (e.g. XEQ).
 *
 * This only makes the session available to external effects. It does not prove
 * that an equalizer is installed, enabled, or actually processing the audio.
 * Only call from the main thread; never from an Oboe audio callback.
 */
internal class ExternalAudioEffects(context: Context) {
    private val appContext = context.applicationContext
    private var announcedSessionId = 0

    fun refresh(sessionId: Int) {
        val supported = Build.VERSION.SDK_INT >= Build.VERSION_CODES.P
        val target = if (supported && sessionId > 0) sessionId else 0
        if (announcedSessionId == target) return

        close()
        if (target == 0) return

        // Remember the ID first so shutdown is balanced even if a receiver
        // misbehaves or the broadcast is rejected by the operating system.
        announcedSessionId = target
        val intent = Intent(AudioEffect.ACTION_OPEN_AUDIO_EFFECT_CONTROL_SESSION).apply {
            putExtra(AudioEffect.EXTRA_PACKAGE_NAME, appContext.packageName)
            putExtra(AudioEffect.EXTRA_AUDIO_SESSION, target)
            putExtra(AudioEffect.EXTRA_CONTENT_TYPE, AudioEffect.CONTENT_TYPE_GAME)
        }
        try {
            appContext.sendBroadcast(intent)
        } catch (error: RuntimeException) {
            Log.w("MomijiAudioEffects", "Could not announce audio effects session", error)
            announcedSessionId = 0
        }
    }

    fun close() {
        val previousId = announcedSessionId
        if (previousId <= 0) return
        announcedSessionId = 0
        val intent = Intent(AudioEffect.ACTION_CLOSE_AUDIO_EFFECT_CONTROL_SESSION).apply {
            putExtra(AudioEffect.EXTRA_PACKAGE_NAME, appContext.packageName)
            putExtra(AudioEffect.EXTRA_AUDIO_SESSION, previousId)
        }
        try {
            appContext.sendBroadcast(intent)
        } catch (error: RuntimeException) {
            Log.w("MomijiAudioEffects", "Could not close audio effects session", error)
        }
    }
}
