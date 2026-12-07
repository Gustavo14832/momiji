// SPDX-License-Identifier: LicenseRef-AGPL-3.0-only-OpenSSL
package com.metallic.chiaki.stream

import android.os.Build
import android.view.Surface
import android.view.SurfaceHolder
import android.view.SurfaceView
import androidx.annotation.Keep
import com.metallic.chiaki.R
import com.metallic.chiaki.lib.ConnectVideoProfile
import com.metallic.chiaki.session.StreamSession

/** Owns both sides of the image reader until the decoder has detached. All calls run on the UI thread. */
@Keep
internal class VulkanOutput(private val view: SurfaceView, private val session: StreamSession,
    private val profile: ConnectVideoProfile) : SurfaceHolder.Callback {
    private external fun create(output: Surface, width: Int, height: Int, fps: Int, mode: Int, jitter: Int, hz: Float): Long
    private external fun input(handle: Long): Surface?
    private external fun failed(handle: Long): Boolean
    private external fun stats(handle: Long): DoubleArray
    private external fun destroy(handle: Long)
    private var handle = 0L
    private var decoderSurface: Surface? = null
    private var bound = false
    private val checkRenderer = object : Runnable {
        override fun run() {
            if (handle == 0L) return
            if (failed(handle)) {
                // First try an in-place surface swap; if refused StreamSession restarts.
                val direct = view.holder.surface
                if (direct.isValid) {
                    session.attachToSurface(direct)
                    closeRenderer(detach = false)
                } else closeRenderer()
            } else view.postDelayed(this, 500)
        }
    }
    fun attach() {
        view.holder.addCallback(this)
        if (view.holder.surface.isValid) surfaceCreated(view.holder)
    }
    fun timing(): String? = when {
        handle != 0L -> cadenceText(stats(handle))
        bound -> view.context.getString(R.string.away_vulkan_fallback)
        else -> null
    }
    private fun cadenceText(data: DoubleArray): String {
        val context = view.context
        val queue = context.getString(R.string.vulkan_queue, data[0].toInt(), data[1].toLong(), data[2].toLong())
        val count = data[3].toInt()
        val ageMs = data[4]
        val meanMs = data[5]
        val state = when {
            count < 0 -> context.getString(R.string.vulkan_timing_unavailable)
            ageMs > 2000.0 -> context.getString(R.string.vulkan_timing_stale, ageMs / 1000)
            meanMs <= 0.0 -> context.getString(R.string.vulkan_timing_waiting, count)
            else -> null
        }
        if (state != null) return "$queue\n$state"
        val cadence = context.getString(R.string.vulkan_cadence, 1000 / meanMs, meanMs, data[6], count)
        val percentiles = context.getString(R.string.vulkan_percentiles, data[7], data[8], data[9], data[10])
        val low = context.getString(R.string.vulkan_low, data[11])
        val tail = if (count >= 1000) context.getString(R.string.vulkan_tail, data[12], data[13])
                   else context.getString(R.string.vulkan_tail_waiting)
        return "$queue\n$cadence\n$percentiles\n$low · $tail"
    }

    override fun surfaceCreated(holder: SurfaceHolder) {
        if (bound) return
        bound = true
        // Balanced uses display vsync without requiring Sunshine host presentation timestamps.
        if (Build.VERSION.SDK_INT >= 26) {
            try {
                System.loadLibrary("twilight-vulkan")
                handle = create(holder.surface, profile.width, profile.height, profile.maxFPS, 1, 1,
                    view.display?.refreshRate ?: 60f)
                if (handle != 0L) decoderSurface = input(handle)
            } catch (e: UnsatisfiedLinkError) {
                android.util.Log.w("VulkanOutput", "Vulkan library unavailable", e)
            }
        }
        val surface = decoderSurface
        if (surface != null) {
            session.attachToSurface(surface)
            view.postDelayed(checkRenderer, 500)
        } else {
            if (handle != 0L) destroy(handle)
            handle = 0
            session.attachToSurface(holder.surface)
        }
    }
    override fun surfaceChanged(holder: SurfaceHolder, format: Int, width: Int, height: Int) {}
    override fun surfaceDestroyed(holder: SurfaceHolder) {
        if (bound) closeRenderer()
        bound = false
    }
    private fun closeRenderer(detach: Boolean = true) {
        view.removeCallbacks(checkRenderer)
        if (detach) session.detachSurface(decoderSurface ?: view.holder.surface)
        decoderSurface?.release()
        decoderSurface = null
        if (handle != 0L) destroy(handle)
        handle = 0L
    }
}
