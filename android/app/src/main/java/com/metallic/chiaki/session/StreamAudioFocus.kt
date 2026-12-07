// SPDX-License-Identifier: LicenseRef-AGPL-3.0-only-OpenSSL
package com.metallic.chiaki.session

import android.content.Context
import android.media.AudioAttributes
import android.media.AudioFocusRequest
import android.media.AudioManager
import android.os.Build
import android.os.Handler
import android.os.Looper
import android.util.Log
import androidx.annotation.RequiresApi

/**
 * Reconstructed audio focus contract from Momiji TV 1.2.1.
 * All state belongs to the main thread. A generation guards posted/reentrant
 * callbacks; mute remains active until focus is actually granted.
 */
internal class StreamAudioFocus(context: Context, private val setMuted: (Boolean) -> Unit) {
    private val manager = context.applicationContext.getSystemService(Context.AUDIO_SERVICE) as? AudioManager
    private val handler = Handler(Looper.getMainLooper())
    private var generation = 0L
    private var releaseRequest: (() -> Unit)? = null
    private var accepting = false
    private var requesting = false
    private var pendingChange: Int? = null

    private fun checkMain() = check(Looper.myLooper() == Looper.getMainLooper())

    fun request() {
        checkMain()
        if (releaseRequest != null) return
        setMuted(true)
        val service = manager ?: return
        val token = ++generation
        accepting = false
        requesting = true
        pendingChange = null
        val listener = AudioManager.OnAudioFocusChangeListener { change ->
            if (Looper.myLooper() == Looper.getMainLooper()) receive(token, change)
            else handler.post { receive(token, change) }
        }
        val request = try {
            if (Build.VERSION.SDK_INT >= 26) ModernRequest(service, listener, handler)
            else LegacyRequest(service, listener)
        } catch (error: RuntimeException) {
            requesting = false
            Log.w("StreamAudioFocus", "Creating focus request failed", error)
            return
        }
        releaseRequest = { request.release() }
        val result = try {
            request.request()
        } catch (error: RuntimeException) {
            Log.w("StreamAudioFocus", "Audio focus request failed", error)
            AudioManager.AUDIOFOCUS_REQUEST_FAILED
        }
        if (token != generation) {
            // A reentrant stop invalidated the request while Android was handling it.
            runCatching { request.release() }
            return
        }
        requesting = false
        accepting = result == AudioManager.AUDIOFOCUS_REQUEST_GRANTED ||
            result == AudioManager.AUDIOFOCUS_REQUEST_DELAYED
        val pending = pendingChange
        pendingChange = null
        if (!accepting) {
            stop()
            return
        }
        // A loss reported during request must not briefly unmute audio.
        if (pending != null) receive(token, pending)
        else setMuted(result != AudioManager.AUDIOFOCUS_REQUEST_GRANTED)
    }

    private fun receive(token: Long, change: Int) {
        checkMain()
        if (generation != token) return
        if (requesting) {
            pendingChange = change
            return
        }
        if (!accepting) return
        when (change) {
            AudioManager.AUDIOFOCUS_GAIN -> setMuted(false)
            AudioManager.AUDIOFOCUS_LOSS_TRANSIENT,
            AudioManager.AUDIOFOCUS_LOSS_TRANSIENT_CAN_DUCK -> setMuted(true)
            AudioManager.AUDIOFOCUS_LOSS -> stop()
        }
    }

    fun stop() {
        checkMain()
        generation++
        accepting = false
        requesting = false
        pendingChange = null
        setMuted(true)
        val release = releaseRequest
        releaseRequest = null
        try { release?.invoke() }
        catch (error: RuntimeException) { Log.w("StreamAudioFocus", "Abandoning focus failed", error) }
    }

    private interface Request {
        fun request(): Int
        fun release()
    }

    @RequiresApi(26)
    private class ModernRequest(private val manager: AudioManager,
                                listener: AudioManager.OnAudioFocusChangeListener,
                                handler: Handler) : Request {
        private val request = AudioFocusRequest.Builder(AudioManager.AUDIOFOCUS_GAIN)
            .setAudioAttributes(AudioAttributes.Builder()
                .setUsage(AudioAttributes.USAGE_GAME)
                .setContentType(AudioAttributes.CONTENT_TYPE_MUSIC).build())
            .setAcceptsDelayedFocusGain(true)
            .setWillPauseWhenDucked(true)
            .setOnAudioFocusChangeListener(listener, handler)
            .build()
        override fun request() = manager.requestAudioFocus(request)
        override fun release() { manager.abandonAudioFocusRequest(request) }
    }

    @Suppress("DEPRECATION")
    private class LegacyRequest(private val manager: AudioManager,
                                private val listener: AudioManager.OnAudioFocusChangeListener) : Request {
        override fun request() = manager.requestAudioFocus(listener, AudioManager.STREAM_MUSIC,
            AudioManager.AUDIOFOCUS_GAIN)
        override fun release() { manager.abandonAudioFocus(listener) }
    }
}
