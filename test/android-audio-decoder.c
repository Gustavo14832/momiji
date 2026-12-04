// SPDX-License-Identifier: LicenseRef-AGPL-3.0-only-OpenSSL

// Device-side MediaCodec check. Does not open an audio output or a PSN session.
#include "audio-decoder.h"
#include <stdatomic.h>
#include <stdio.h>
#include <unistd.h>

typedef struct {
	atomic_uint channels;
	atomic_uint rate;
	atomic_size_t samples;
	atomic_bool invalid;
} Capture;

static void settings(uint32_t channels, uint32_t rate, void *user)
{
	Capture *capture = user;
	atomic_store(&capture->channels, channels);
	atomic_store(&capture->rate, rate);
}

static void pcm(int16_t *buffer, size_t count, void *user)
{
	Capture *capture = user;
	uint32_t channels = atomic_load(&capture->channels);
	if(!buffer || channels == 0 || count % channels != 0)
		atomic_store(&capture->invalid, true);
	atomic_fetch_add(&capture->samples, count);
}

int main(void)
{
	AndroidChiakiAudioDecoder decoder;
	if(android_chiaki_audio_decoder_init(&decoder, NULL) != CHIAKI_ERR_SUCCESS)
		return 1;
	Capture capture = { 0 };
	android_chiaki_audio_decoder_set_cb(&decoder, settings, pcm, &capture);
	ChiakiAudioSink sink;
	android_chiaki_audio_decoder_get_sink(&decoder, &sink);
	int result = 0;
	const ChiakiAudioHeader headers[] = {
		{ .channels = 1, .bits = 16, .rate = 48000, .frame_size = 960 },
		{ .channels = 2, .bits = 16, .rate = 48000, .frame_size = 960 },
		{ .channels = 2, .bits = 16, .rate = 24000, .frame_size = 480 },
	};
	for(size_t h = 0; h < sizeof(headers)/sizeof(headers[0]); ++h)
	{
		ChiakiAudioHeader header = headers[h];
		sink.header_cb(&header, sink.user);
		size_t before = atomic_load(&capture.samples);
		// A single 20 ms full-band Opus silence frame in each access unit.
		uint8_t silence[] = { 0xf8, 0xff, 0xfe };
		for(unsigned i = 0; i < 20; ++i)
		{
			sink.frame_cb(silence, sizeof(silence), sink.user);
			usleep(20000);
		}
		// Twenty 20 ms units contain 400 ms at the rate actually reported by
		// the codec. A conformant decoder can output 48 kHz for a 24 kHz header.
		size_t expected = 0, samples = 0;
		for(unsigned i = 0; i < 100; ++i)
		{
			expected = (size_t)atomic_load(&capture.rate) * 400 / 1000 * header.channels;
			samples = atomic_load(&capture.samples) - before;
			if(expected && samples >= expected)
				break;
			usleep(10000);
		}
		printf("header=%u Hz, output=%u Hz, channels=%u, samples=%zu (expected %zu)\n",
			header.rate, atomic_load(&capture.rate), header.channels, samples, expected);
		if(expected == 0 || samples != expected || atomic_load(&capture.channels) != header.channels ||
			atomic_load(&capture.invalid))
			result = 1;
	}
	android_chiaki_audio_decoder_fini(&decoder);
	return result;
}
