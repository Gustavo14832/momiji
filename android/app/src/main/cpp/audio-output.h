// SPDX-License-Identifier: LicenseRef-AGPL-3.0-only-OpenSSL

#ifndef CHIAKI_JNI_AUDIO_OUTPUT_H
#define CHIAKI_JNI_AUDIO_OUTPUT_H

#include <chiaki/log.h>
#include <stdint.h>
#include <stdbool.h>

#ifdef __cplusplus
extern "C" {
#endif

/** Request an effect-compatible audio session where AAudio supports it. */
void *android_chiaki_audio_output_new(ChiakiLog *log, bool enable_external_effects);
/** Returns a live, started AAudio session ID, or zero if effects are unavailable. */
int32_t android_chiaki_audio_output_effect_session_id(void *audio_output);
/** Mute audibly while continuing to drain decoded PCM (no replay of stale audio). */
void android_chiaki_audio_output_set_muted(bool muted, void *audio_output);
void android_chiaki_audio_output_free(void *audio_output);
void android_chiaki_audio_output_settings(uint32_t channels, uint32_t rate, void *audio_output);
/**
 * @param device_id AudioDeviceInfo id to play on, 0 for the system's choice
 */
void android_chiaki_audio_output_set_device(int32_t device_id, void *audio_output);
void android_chiaki_audio_output_frame(int16_t *buf, size_t samples_count, void *audio_output);
/** How much audio the buffer held at its lowest over the last few seconds, in ms */
int32_t android_chiaki_audio_output_buffered_ms(void *audio_output);

#ifdef __cplusplus
}
#endif

#endif //CHIAKI_JNI_AUDIO_OUTPUT_H
