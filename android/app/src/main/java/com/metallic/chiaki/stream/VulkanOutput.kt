// SPDX-License-Identifier: LicenseRef-AGPL-3.0-only-OpenSSL
package com.metallic.chiaki.stream

import android.os.Build
import android.view.Surface
import android.view.SurfaceHolder
import android.view.SurfaceView
import androidx.annotation.Keep
import com.metallic.chiaki.lib.ConnectVideoProfile
import com.metallic.chiaki.session.StreamSession

/** Owns both sides of the image reader until the decoder has detached. All calls run on the UI thread. */
@Keep
internal class VulkanOutput(private val view: SurfaceView, private val session: StreamSession,
    private val profile: ConnectVideoProfile) : SurfaceHolder.Callback {
    private external fun create(output: Surface, width: Int, height: Int, fps: Int, mode: Int, jitter: Int, hz: Float): Long
    private external fun input(handle: Long): Surface?
    private external fun failed(handle: Long): Boolean
    private external fun stats(handle: Long): String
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
        handle != 0L -> stats(handle)
        bound -> view.context.getString(com.metallic.chiaki.R.string.away_vulkan_fallback)
        else -> null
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
