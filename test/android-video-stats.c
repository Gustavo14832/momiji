// SPDX-License-Identifier: LicenseRef-AGPL-3.0-only-OpenSSL
/* Native Android test (API 28+), no display or console required. On arm64 Termux:
   clang --target=aarch64-linux-android28 -std=gnu11 -Iandroid/app/src/main/cpp -Ilib/include \
     test/android-video-stats.c lib/src/log.c lib/src/thread.c lib/src/time.c \
     -lmediandk -landroid -ldl -pthread -o "$TMPDIR/video-stats"
   timeout 10 "$TMPDIR/video-stats"
*/
#include "video-decoder.c"
#include <assert.h>
#include <stdio.h>

static void expect_dimensions(AndroidChiakiVideoDecoder *decoder, AMediaFormat *format,
                              uint32_t width, uint32_t height)
{
    update_output_dimensions(decoder, format);
    assert(decoder->output_width == width && decoder->output_height == height);
}

int main(void)
{
    AndroidChiakiVideoDecoder decoder;
    assert(android_chiaki_video_decoder_init(&decoder, NULL, 1920, 1080, CHIAKI_CODEC_H265)
           == CHIAKI_ERR_SUCCESS);
    AMediaFormat *format = AMediaFormat_new();
    assert(format);
    AMediaFormat_setInt32(format, AMEDIAFORMAT_KEY_WIDTH, 1920);
    expect_dimensions(&decoder, format, 0, 0);
    AMediaFormat_setInt32(format, AMEDIAFORMAT_KEY_HEIGHT, 1088);
    expect_dimensions(&decoder, format, 1920, 1088);
    AMediaFormat_setInt32(format, "crop-left", 0);
    AMediaFormat_setInt32(format, "crop-top", 0);
    AMediaFormat_setInt32(format, "crop-right", 1919);
    AMediaFormat_setInt32(format, "crop-bottom", 1079);
    expect_dimensions(&decoder, format, 1920, 1080);
    AMediaFormat_setRect(format, "crop", 3, 4, 1282, 723);
    expect_dimensions(&decoder, format, 1280, 720);
    AMediaFormat_setRect(format, "crop", 0, 0, 1920, 1088);
    expect_dimensions(&decoder, format, 1920, 1088);
    expect_dimensions(&decoder, NULL, 0, 0);
    AMediaFormat_delete(format);

    // A stalled input thread can hold codec_mutex for a whole buffer wait.
    // Measuring an already dequeued frame must still finish, using its timestamp.
    chiaki_mutex_lock(&decoder.codec_mutex);
    for (unsigned i = 0; i < LATENCY_STATS_FRAMES; ++i) {
        decoder.queued_pts[i] = i;
        decoder.queued_us[i] = 10000;
        track_latency(&decoder, i, 14000);
        track_latency(&decoder, i, 14001); // duplicate output
    }
    chiaki_mutex_unlock(&decoder.codec_mutex);
    assert(decoder.stats_latency_avg_us == 4000 && decoder.stats_latency_max_us == 4000);
    assert(decoder.output_timing.count == LATENCY_STATS_FRAMES);
    assert(momiji_timing_summary(&decoder.output_timing).p95 == 4000);
    decoder.queued_pts[0] = ANDROID_CHIAKI_VIDEO_DECODER_LATENCY_SLOTS;
    decoder.queued_us[0] = 16000;
    track_latency(&decoder, 0, 15500); // old timestamp at a reused slot
    assert(decoder.queued_us[0] == 16000);
    track_latency(&decoder, decoder.queued_pts[0], 15500); // impossible interval
    assert(decoder.stats_count == 0 && decoder.output_timing.count == LATENCY_STATS_FRAMES);

    android_chiaki_video_decoder_fini(&decoder);
    puts("Decoder crop, format changes, latency and input lock checks passed");
    return 0;
}
