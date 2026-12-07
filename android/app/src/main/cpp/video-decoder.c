// SPDX-License-Identifier: LicenseRef-AGPL-3.0-only-OpenSSL

#include "video-decoder.h"

#include <jni.h>

#include <android/native_window_jni.h>
#include <media/NdkMediaCodec.h>
#include <media/NdkMediaFormat.h>

#include <chiaki/time.h>

#include <stdint.h>
#include <string.h>
#include <dlfcn.h>
#include <sys/system_properties.h>
#include <unistd.h>
#include <sys/resource.h>
#include <errno.h>

#define INPUT_BUFFER_TIMEOUT_MS 10
// Decode latency is logged once per this many frames
#define LATENCY_LOG_FRAMES 600
// About half a second at 60 fps, for the statistics overlay
#define LATENCY_STATS_FRAMES 30

static void *android_chiaki_video_decoder_output_thread_func(void *user);

ChiakiErrorCode
android_chiaki_video_decoder_init(AndroidChiakiVideoDecoder *decoder,
                                  ChiakiLog *log, int32_t target_width,
                                  int32_t target_height, ChiakiCodec codec) {
  decoder->log = log;
  decoder->codec = NULL;
  decoder->timestamp_cur = 0;
  memset(&decoder->output_timing, 0, sizeof(decoder->output_timing));
  decoder->target_width = target_width;
  decoder->target_height = target_height;
  decoder->target_codec = codec;
  decoder->shutdown_output = false;
  memset(decoder->queued_us, 0, sizeof(decoder->queued_us));
  memset(decoder->queued_pts, 0, sizeof(decoder->queued_pts));
  decoder->latency_sum_us = 0;
  decoder->latency_max_us = 0;
  decoder->stats_sum_us = 0;
  decoder->stats_max_us = 0;
  decoder->stats_count = 0;
  decoder->frames_rendered = 0;
  decoder->output_width = 0;
  decoder->output_height = 0;
  decoder->window = NULL;
  decoder->stats_latency_avg_us = 0;
  decoder->stats_latency_max_us = 0;
  decoder->latency_count = 0;
  decoder->last_sample_us = 0;
  decoder->gap_max_stats_us = 0;
  decoder->gap_max_log_us = 0;
  ChiakiErrorCode err = chiaki_mutex_init(&decoder->codec_mutex, false);
  if (err != CHIAKI_ERR_SUCCESS) return err;
  err = chiaki_mutex_init(&decoder->stats_mutex, false);
  if (err != CHIAKI_ERR_SUCCESS) chiaki_mutex_fini(&decoder->codec_mutex);
  return err;
}

static void kill_decoder(AndroidChiakiVideoDecoder *decoder) {
  chiaki_mutex_lock(&decoder->codec_mutex);
  if (!decoder->codec) {
    chiaki_mutex_unlock(&decoder->codec_mutex);
    return;
  }
  __atomic_store_n(&decoder->shutdown_output, true, __ATOMIC_RELEASE);
  // Output uses a bounded wait. Join before stop/delete, so it cannot touch a
  // stopped codec. Input checks the shutdown flag under the same mutex.
  chiaki_mutex_unlock(&decoder->codec_mutex);
  chiaki_thread_join(&decoder->output_thread, NULL);
  chiaki_mutex_lock(&decoder->codec_mutex);
  AMediaCodec_stop(decoder->codec);
  AMediaCodec_delete(decoder->codec);
  decoder->codec = NULL;
  chiaki_mutex_lock(&decoder->stats_mutex);
  decoder->output_width = decoder->output_height = 0;
  memset(&decoder->output_timing, 0, sizeof(decoder->output_timing));
  memset(decoder->queued_us, 0, sizeof(decoder->queued_us));
  memset(decoder->queued_pts, 0, sizeof(decoder->queued_pts));
  chiaki_mutex_unlock(&decoder->stats_mutex);
  decoder->latency_sum_us = decoder->latency_max_us = decoder->latency_count = 0;
  decoder->stats_sum_us = decoder->stats_max_us = decoder->stats_count = 0;
  __atomic_store_n(&decoder->stats_latency_avg_us, 0, __ATOMIC_RELAXED);
  __atomic_store_n(&decoder->stats_latency_max_us, 0, __ATOMIC_RELAXED);
  __atomic_store_n(&decoder->shutdown_output, false, __ATOMIC_RELEASE);
  chiaki_mutex_unlock(&decoder->codec_mutex);
}

void android_chiaki_video_decoder_fini(AndroidChiakiVideoDecoder *decoder) {
  kill_decoder(decoder);
  if (decoder->window) {
    ANativeWindow_release(decoder->window);
    decoder->window = NULL;
  }
  chiaki_mutex_fini(&decoder->stats_mutex);
  chiaki_mutex_fini(&decoder->codec_mutex);
}

// Resolve API 28 symbols dynamically so minSdk 24 still works.
static bool is_amlogic_decoder(AndroidChiakiVideoDecoder *decoder) {
  typedef media_status_t (*get_name_fn)(AMediaCodec *, char **);
  typedef void (*release_name_fn)(AMediaCodec *, char *);
  get_name_fn get_name = (get_name_fn)dlsym(RTLD_DEFAULT, "AMediaCodec_getName");
  release_name_fn release_name = (release_name_fn)dlsym(RTLD_DEFAULT, "AMediaCodec_releaseName");
  char *name = NULL;
  bool amlogic = false;
  if (get_name && release_name && get_name(decoder->codec, &name) == AMEDIA_OK && name) {
    CHIAKI_LOGI(decoder->log, "MediaCodec component: %s", name);
    amlogic = strstr(name, "amlogic") != NULL || strstr(name, "Amlogic") != NULL;
    release_name(decoder->codec, name);
    return amlogic;
  }
  // Fallback for builds where the component name is not exposed.
  char device[PROP_VALUE_MAX] = {0};
  char soc[PROP_VALUE_MAX] = {0};
  __system_property_get("ro.product.device", device);
  __system_property_get("ro.soc.manufacturer", soc);
  return strcmp(device, "twilight") == 0 || strstr(soc, "Amlogic") != NULL ||
         strstr(soc, "amlogic") != NULL;
}

static AMediaFormat *create_format(AndroidChiakiVideoDecoder *decoder,
                                   const char *mime, bool low_latency,
                                   bool size_hint) {
  AMediaFormat *format = AMediaFormat_new();
  if (!format) return NULL;
  AMediaFormat_setString(format, AMEDIAFORMAT_KEY_MIME, mime);
  AMediaFormat_setInt32(format, AMEDIAFORMAT_KEY_WIDTH, decoder->target_width);
  AMediaFormat_setInt32(format, AMEDIAFORMAT_KEY_HEIGHT,
                        decoder->target_height);
  // Keep the keyframe-size hint even in the compatible HEVC mode.
  // Some codecs reject this optional hint, so retain a bare-format fallback.
  if (size_hint)
    AMediaFormat_setInt32(format, AMEDIAFORMAT_KEY_MAX_INPUT_SIZE,
                          decoder->target_width * decoder->target_height);
  if (!low_latency)
    return format;
  // Output each frame as soon as it is decoded instead of holding it until
  // the next one arrives (Android 11+, KEY_LOW_LATENCY). On Rockchip this
  // saves a whole frame, 19 -> 5 ms at 1080p60.
  AMediaFormat_setInt32(format, "low-latency", 1);
  // Realtime priority (KEY_PRIORITY)
  AMediaFormat_setInt32(format, "priority", 0);
  // Vendor specific low latency switches for decoders that predate
  // KEY_LOW_LATENCY; decoders ignore the ones they don't know
  AMediaFormat_setInt32(format, "vendor.qti-ext-dec-picture-order.enable", 1);
  AMediaFormat_setInt32(format, "vendor.qti-ext-dec-low-latency.enable", 1);
  AMediaFormat_setInt32(format, "vendor.rtc-ext-dec-low-latency.enable", 1);
  AMediaFormat_setInt32(format, "vendor.low-latency.enable", 1);
  return format;
}

ChiakiErrorCode android_chiaki_video_decoder_set_surface(
    AndroidChiakiVideoDecoder *decoder, JNIEnv *env, jobject surface) {
  ChiakiErrorCode result = CHIAKI_ERR_SUCCESS;
  chiaki_mutex_lock(&decoder->codec_mutex);

  if (!surface) {
    chiaki_mutex_unlock(&decoder->codec_mutex);
    kill_decoder(decoder);
    chiaki_mutex_lock(&decoder->codec_mutex);
    if (decoder->window) {
      ANativeWindow_release(decoder->window);
      decoder->window = NULL;
    }
    goto beach;
  }

  ANativeWindow *new_window = ANativeWindow_fromSurface(env, surface);
  if (!new_window) {
    result = CHIAKI_ERR_UNKNOWN;
    goto beach;
  }

  if (decoder->codec) {
    if (new_window == decoder->window) {
      ANativeWindow_release(new_window);
      goto beach;
    }
    media_status_t status = AMediaCodec_setOutputSurface(decoder->codec, new_window);
    if (status == AMEDIA_OK) {
      ANativeWindow_release(decoder->window);
      decoder->window = new_window;
    } else {
      CHIAKI_LOGW(decoder->log, "Decoder refused surface swap: %d", (int)status);
      ANativeWindow_release(new_window);
      result = CHIAKI_ERR_UNKNOWN;
    }
    goto beach;
  }

  decoder->window = new_window;

  const char *mime =
      chiaki_codec_is_h265(decoder->target_codec) ? "video/hevc" : "video/avc";
  CHIAKI_LOGI(decoder->log, "Initializing decoder with mime %s", mime);

  // Amlogic HEVC can accept the low-latency keys yet only display ~1 FPS.
  // Never use them by default on that component. AVC is unchanged.
  // Other components try full options, then size hint only, then bare format.
  media_status_t r = AMEDIA_ERROR_UNKNOWN;
  for (int attempt = 0; attempt < 3; attempt++) {
    decoder->codec = AMediaCodec_createDecoderByType(mime);
    if (!decoder->codec) {
      CHIAKI_LOGE(decoder->log, "Failed to create AMediaCodec for mime type %s",
                  mime);
      goto error_surface;
    }

    bool amlogic_hevc = chiaki_codec_is_h265(decoder->target_codec) &&
                        is_amlogic_decoder(decoder);
    if (amlogic_hevc && attempt == 0) {
      CHIAKI_LOGI(decoder->log, "Amlogic HEVC: skipping low-latency vendor options");
      attempt = 1;
    }
    bool low_latency = attempt == 0;
    AMediaFormat *format = create_format(decoder, mime, low_latency, attempt < 2);
    if (!format) {
      AMediaCodec_delete(decoder->codec);
      decoder->codec = NULL;
      result = CHIAKI_ERR_MEMORY;
      goto error_surface;
    }
    r = AMediaCodec_configure(decoder->codec, format, decoder->window, NULL, 0);
    if (r == AMEDIA_OK)
      r = AMediaCodec_start(decoder->codec);
    AMediaFormat_delete(format);
    if (r == AMEDIA_OK) {
      CHIAKI_LOGI(decoder->log, "Video decoder started%s",
                  low_latency ? " in low latency mode" : "");
      break;
    }

    CHIAKI_LOGE(decoder->log,
                "Configuring the video decoder%s failed: %d",
                low_latency ? " in low latency mode" : "", (int)r);
    AMediaCodec_delete(decoder->codec);
    decoder->codec = NULL;
  }
  if (r != AMEDIA_OK)
    goto error_surface;

  ChiakiErrorCode err = chiaki_thread_create(
      &decoder->output_thread, android_chiaki_video_decoder_output_thread_func,
      decoder);
  if (err != CHIAKI_ERR_SUCCESS) {
    CHIAKI_LOGE(decoder->log, "Failed to create output thread for AMediaCodec");
    goto error_codec;
  }

  goto beach;

error_codec:
  AMediaCodec_stop(decoder->codec);
  AMediaCodec_delete(decoder->codec);
  decoder->codec = NULL;

error_surface:
  if (result == CHIAKI_ERR_SUCCESS) result = CHIAKI_ERR_UNKNOWN;
  if (decoder->window) ANativeWindow_release(decoder->window);
  decoder->window = NULL;

beach:
  chiaki_mutex_unlock(&decoder->codec_mutex);
  return result;
}

/**
 * Whether the sample only holds parameter sets (VPS/SPS/PPS) and no picture, like
 * the stream header that is sent before the first frame.
 */
static bool is_codec_config(const uint8_t *buf, size_t buf_size, bool h265) {
  bool any = false;
  for (size_t i = 0; i + 3 < buf_size; i++) {
    // Annex B start code, 00 00 01 (also the end of 00 00 00 01)
    if (buf[i] != 0 || buf[i + 1] != 0 || buf[i + 2] != 1)
      continue;
    uint8_t header = buf[i + 3];
    bool parameter_set;
    if (h265) {
      uint8_t type = (header >> 1) & 0x3f;
      parameter_set = type >= 32 && type <= 34;
    } else {
      uint8_t type = header & 0x1f;
      parameter_set = type == 7 || type == 8;
    }
    if (!parameter_set)
      return false;
    any = true;
    i += 3;
  }
  return any;
}

static void raise_gap_max(uint32_t *gap_max, uint32_t gap) {
  if (gap > __atomic_load_n(gap_max, __ATOMIC_RELAXED))
    __atomic_store_n(gap_max, gap, __ATOMIC_RELAXED);
}

bool android_chiaki_video_decoder_video_sample(uint8_t *buf, size_t buf_size,
                                               int32_t frames_lost,
                                               bool frame_recovered,
                                               void *user) {
  (void)frames_lost;     // unused
  (void)frame_recovered; // unused
  bool r = true;
  AndroidChiakiVideoDecoder *decoder = user;

  uint64_t now = chiaki_time_now_monotonic_us();
  if (decoder->last_sample_us) {
    uint64_t gap = now - decoder->last_sample_us;
    uint32_t gap_us = gap > UINT32_MAX ? UINT32_MAX : (uint32_t)gap;
    raise_gap_max(&decoder->gap_max_stats_us, gap_us);
    raise_gap_max(&decoder->gap_max_log_us, gap_us);
  }
  decoder->last_sample_us = now;
  chiaki_mutex_lock(&decoder->codec_mutex);

  if (!decoder->codec || __atomic_load_n(&decoder->shutdown_output, __ATOMIC_ACQUIRE)) {
    r = false;
    CHIAKI_LOGE(decoder->log,
                "Received video data, but decoder is not initialized or is stopping!");
    goto beach;
  }

  // Decoders in low latency mode may wait forever for the picture of a sample
  // that has none, unless it is marked as configuration
  uint32_t flags = is_codec_config(buf, buf_size,
                                   chiaki_codec_is_h265(decoder->target_codec))
                       ? AMEDIACODEC_BUFFER_FLAG_CODEC_CONFIG
                       : 0;

  while (buf_size > 0) {
    ssize_t codec_buf_index = AMediaCodec_dequeueInputBuffer(
        decoder->codec, INPUT_BUFFER_TIMEOUT_MS * 1000);
    if (codec_buf_index < 0) {
      CHIAKI_LOGE(decoder->log, "Failed to get input buffer");
      r = false;
      goto beach;
    }

    size_t codec_buf_size;
    uint8_t *codec_buf = AMediaCodec_getInputBuffer(
        decoder->codec, (size_t)codec_buf_index, &codec_buf_size);
    if (!codec_buf || codec_buf_size == 0) {
      CHIAKI_LOGE(decoder->log, "Decoder returned an invalid input buffer");
      AMediaCodec_queueInputBuffer(decoder->codec, (size_t)codec_buf_index, 0, 0,
                                   decoder->timestamp_cur++, AMEDIACODEC_BUFFER_FLAG_CODEC_CONFIG);
      r = false;
      goto beach;
    }
    size_t codec_sample_size = buf_size;
    if (codec_sample_size > codec_buf_size) {
      // Do not submit fragments as complete pictures. That corrupts reference
      // frames on some hardware decoders. Report rejection to the receiver.
      CHIAKI_LOGE(decoder->log, "Access unit too large for decoder input (%zu > %zu)",
                  codec_sample_size, codec_buf_size);
      AMediaCodec_queueInputBuffer(decoder->codec, (size_t)codec_buf_index, 0, 0,
                                   decoder->timestamp_cur++, AMEDIACODEC_BUFFER_FLAG_CODEC_CONFIG);
      r = false;
      goto beach;
    }
    memcpy(codec_buf, buf, codec_sample_size);
    const size_t slot = decoder->timestamp_cur % ANDROID_CHIAKI_VIDEO_DECODER_LATENCY_SLOTS;
    chiaki_mutex_lock(&decoder->stats_mutex);
    decoder->queued_pts[slot] = decoder->timestamp_cur;
    decoder->queued_us[slot] = chiaki_time_now_monotonic_us();
    chiaki_mutex_unlock(&decoder->stats_mutex);
    media_status_t status = AMediaCodec_queueInputBuffer(
        decoder->codec, (size_t)codec_buf_index, 0, codec_sample_size,
        decoder->timestamp_cur++,
        flags); // timestamp just raised by 1 for maximum realtime
    if (status != AMEDIA_OK) {
      chiaki_mutex_lock(&decoder->stats_mutex);
      decoder->queued_us[slot] = 0;
      chiaki_mutex_unlock(&decoder->stats_mutex);
      CHIAKI_LOGE(decoder->log, "AMediaCodec_queueInputBuffer() failed: %d",
                  (int)status);
      r = false;
      goto beach;
    }
    buf += codec_sample_size;
    buf_size -= codec_sample_size;
  }

beach:
  chiaki_mutex_unlock(&decoder->codec_mutex);
  return r;
}

static void track_latency(AndroidChiakiVideoDecoder *decoder,
                          uint64_t timestamp, uint64_t output_us) {
  const size_t slot = timestamp % ANDROID_CHIAKI_VIDEO_DECODER_LATENCY_SLOTS;
  chiaki_mutex_lock(&decoder->stats_mutex);
  uint64_t queued = decoder->queued_pts[slot] == timestamp ? decoder->queued_us[slot] : 0;
  if (queued) decoder->queued_us[slot] = 0;
  if (queued && output_us >= queued)
    momiji_timing_push(&decoder->output_timing, output_us - queued, output_us);
  chiaki_mutex_unlock(&decoder->stats_mutex);
  if (!queued || output_us < queued) return;
  uint64_t latency = output_us - queued;

  decoder->stats_sum_us += latency;
  if (latency > decoder->stats_max_us)
    decoder->stats_max_us = latency;
  if (++decoder->stats_count >= LATENCY_STATS_FRAMES) {
    __atomic_store_n(&decoder->stats_latency_avg_us,
                     (uint32_t)(decoder->stats_sum_us / decoder->stats_count),
                     __ATOMIC_RELAXED);
    __atomic_store_n(&decoder->stats_latency_max_us,
                     (uint32_t)decoder->stats_max_us, __ATOMIC_RELAXED);
    decoder->stats_sum_us = 0;
    decoder->stats_max_us = 0;
    decoder->stats_count = 0;
  }

  decoder->latency_sum_us += latency;
  if (latency > decoder->latency_max_us)
    decoder->latency_max_us = latency;
  if (++decoder->latency_count < LATENCY_LOG_FRAMES)
    return;
  uint32_t gap_us =
      __atomic_exchange_n(&decoder->gap_max_log_us, 0, __ATOMIC_RELAXED);
  CHIAKI_LOGI(decoder->log,
              "Decode latency: average %.1f ms, max %.1f ms; frames arrived "
              "up to %.1f ms apart",
              decoder->latency_sum_us / 1000.0 / decoder->latency_count,
              decoder->latency_max_us / 1000.0, gap_us / 1000.0);
  decoder->latency_sum_us = 0;
  decoder->latency_max_us = 0;
  decoder->latency_count = 0;
}

static void update_output_dimensions(AndroidChiakiVideoDecoder *decoder, AMediaFormat *format) {
  int32_t width = 0, height = 0;
  if (format && AMediaFormat_getInt32(format, AMEDIAFORMAT_KEY_WIDTH, &width) &&
      AMediaFormat_getInt32(format, AMEDIAFORMAT_KEY_HEIGHT, &height) &&
      width > 0 && height > 0) {
    // API 28 added the NDK rectangle getter. Older codecs can expose four integers.
    typedef bool (*get_rect_fn)(AMediaFormat *, const char *, int32_t *, int32_t *, int32_t *, int32_t *);
    get_rect_fn get_rect = (get_rect_fn)dlsym(RTLD_DEFAULT, "AMediaFormat_getRect");
    int32_t left, top, right, bottom;
    bool cropped = (get_rect && get_rect(format, "crop", &left, &top, &right, &bottom)) ||
        (AMediaFormat_getInt32(format, "crop-left", &left) &&
         AMediaFormat_getInt32(format, "crop-top", &top) &&
         AMediaFormat_getInt32(format, "crop-right", &right) &&
         AMediaFormat_getInt32(format, "crop-bottom", &bottom));
    if (cropped && left >= 0 && top >= 0 && right >= left && bottom >= top &&
        right < width && bottom < height) {
      width = right - left + 1;
      height = bottom - top + 1;
    }
  } else {
    width = height = 0;
  }
  chiaki_mutex_lock(&decoder->stats_mutex);
  decoder->output_width = (uint32_t)width;
  decoder->output_height = (uint32_t)height;
  chiaki_mutex_unlock(&decoder->stats_mutex);
}

static void *android_chiaki_video_decoder_output_thread_func(void *user) {
  AndroidChiakiVideoDecoder *decoder = user;

  // Puts the decoded frames on the screen
  if (chiaki_thread_set_current_nice(-8) != CHIAKI_ERR_SUCCESS)
    CHIAKI_LOGW(decoder->log, "Video decoder failed to raise its output thread's priority");
  errno = 0;
  int actual_nice = getpriority(PRIO_PROCESS, 0);
  if(errno == 0) CHIAKI_LOGI(decoder->log, "Video decoder output thread nice: requested -8, effective %d", actual_nice);

  while (1) {
    if (__atomic_load_n(&decoder->shutdown_output, __ATOMIC_ACQUIRE)) break;
    // Some NDK error paths return a positive value without filling BufferInfo.
    AMediaCodecBufferInfo info = { .offset = 0, .size = -1, .presentationTimeUs = -1, .flags = 0 };
    ssize_t status = AMediaCodec_dequeueOutputBuffer(decoder->codec, &info, 50000);
    if (status >= 0 && info.size >= 0 && info.presentationTimeUs >= 0) {
      uint64_t output_us = chiaki_time_now_monotonic_us();
      media_status_t released = AMediaCodec_releaseOutputBuffer(decoder->codec, (size_t)status,
                                      info.size != 0);
      if (released == AMEDIA_OK && info.size != 0) {
        __atomic_add_fetch(&decoder->frames_rendered, 1, __ATOMIC_RELAXED);
        track_latency(decoder, (uint64_t)info.presentationTimeUs, output_us);
      }
      if (info.flags & AMEDIACODEC_BUFFER_FLAG_END_OF_STREAM) {
        CHIAKI_LOGI(decoder->log, "AMediaCodec reported EOS");
        break;
      }
    } else if (status == AMEDIACODEC_INFO_OUTPUT_FORMAT_CHANGED) {
      AMediaFormat *format = AMediaCodec_getOutputFormat(decoder->codec);
      update_output_dimensions(decoder, format);
      if (format) {
        CHIAKI_LOGI(decoder->log, "Decoder output format: %s", AMediaFormat_toString(format));
        AMediaFormat_delete(format);
      }
    } else if (status != AMEDIACODEC_INFO_TRY_AGAIN_LATER &&
               status != AMEDIACODEC_INFO_OUTPUT_BUFFERS_CHANGED) {
      // Avoid busy loops on persistent codec errors; normal frames never sleep here.
      if (__atomic_load_n(&decoder->shutdown_output, __ATOMIC_ACQUIRE)) break;
      CHIAKI_LOGW(decoder->log, "Unexpected video output result: %lld", (long long)status);
      usleep(50000);
    }
  }

  CHIAKI_LOGI(decoder->log, "Video Decoder Output Thread exiting");

  return NULL;
}