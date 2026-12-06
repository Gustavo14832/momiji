// SPDX-License-Identifier: GPL-3.0-only
#include <jni.h>
#include <android/native_window_jni.h>
#include "vulkan_renderer.h"

using vkr::VulkanRenderer;

extern "C" JNIEXPORT jlong JNICALL
Java_com_metallic_chiaki_stream_VulkanOutput_create(JNIEnv* env, jobject, jobject surface,
        jint width, jint height, jint fps, jint mode, jint jitter, jfloat hz) {
    ANativeWindow* window = ANativeWindow_fromSurface(env, surface);
    if (!window) return 0;
    vkr::RendererConfig config{};
    config.streamWidth = width;
    config.streamHeight = height;
    config.streamFps = fps;
    config.framePacing = mode;
    config.jitterBuffer = jitter;
    config.colorspace = 1; // SDR fallback when the decoder image lacks usable color metadata.
    config.displayRefreshHz = hz;
    auto renderer = VulkanRenderer::create(window, config);
    ANativeWindow_release(window);
    return reinterpret_cast<jlong>(renderer.release());
}

extern "C" JNIEXPORT jobject JNICALL
Java_com_metallic_chiaki_stream_VulkanOutput_input(JNIEnv* env, jobject, jlong handle) {
    auto renderer = reinterpret_cast<VulkanRenderer*>(handle);
    return loadNdkApi()->ANativeWindow_toSurface(env, renderer->decoderWindow());
}

extern "C" JNIEXPORT jboolean JNICALL
Java_com_metallic_chiaki_stream_VulkanOutput_failed(JNIEnv*, jobject, jlong handle) {
    return reinterpret_cast<VulkanRenderer*>(handle)->needsFallback();
}

extern "C" JNIEXPORT jdoubleArray JNICALL
Java_com_metallic_chiaki_stream_VulkanOutput_stats(JNIEnv* env, jobject, jlong handle) {
    const auto stats = reinterpret_cast<VulkanRenderer*>(handle)->cadenceStats();
    const auto& s = stats.intervals;
    // Ordered fields consumed by VulkanOutput.cadenceText(). Use counts, milliseconds and FPS.
    const jdouble data[] = {
        static_cast<double>(stats.queueDepth), static_cast<double>(stats.pacingSkips),
        static_cast<double>(stats.queueDrops), stats.supported ? static_cast<double>(stats.count) : -1.0,
        stats.sampleAgeNs / 1e6, s.meanNs / 1e6, s.jitterNs / 1e6, s.p50Ns / 1e6, s.p95Ns / 1e6,
        s.p99Ns / 1e6, s.maxNs / 1e6, s.low1Fps, s.p999Ns / 1e6, s.low01Fps
    };
    constexpr jsize length = sizeof(data) / sizeof(data[0]);
    auto result = env->NewDoubleArray(length);
    if (result) env->SetDoubleArrayRegion(result, 0, length, data);
    return result;
}

extern "C" JNIEXPORT void JNICALL
Java_com_metallic_chiaki_stream_VulkanOutput_destroy(JNIEnv*, jobject, jlong handle) {
    delete reinterpret_cast<VulkanRenderer*>(handle);
}
