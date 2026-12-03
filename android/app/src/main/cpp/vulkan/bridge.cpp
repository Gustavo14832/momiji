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
    config.colorspace = 1; // SDR BT.709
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

extern "C" JNIEXPORT jstring JNICALL
Java_com_metallic_chiaki_stream_VulkanOutput_stats(JNIEnv* env, jobject, jlong handle) {
    return env->NewStringUTF(reinterpret_cast<VulkanRenderer*>(handle)->cadenceText().c_str());
}

extern "C" JNIEXPORT void JNICALL
Java_com_metallic_chiaki_stream_VulkanOutput_destroy(JNIEnv*, jobject, jlong handle) {
    delete reinterpret_cast<VulkanRenderer*>(handle);
}
