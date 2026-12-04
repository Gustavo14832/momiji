// SPDX-License-Identifier: LicenseRef-AGPL-3.0-only-OpenSSL
// Device-side check. Sends silence to the current route. A positive ID enables
// a separate app to attach effects; verifying the effect itself requires XEQ.
#include "audio-output.h"
#include <atomic>
#include <cstdio>
#include <cstring>
#include <initializer_list>
#include <unistd.h>

struct Capture
{
	std::atomic<unsigned> streams_started{0};
};

static void record(ChiakiLogLevel level, const char *message, void *user)
{
	if(strncmp(message, "Audio output started:", sizeof("Audio output started:") - 1) == 0)
		++static_cast<Capture *>(user)->streams_started;
	chiaki_log_cb_print(level, message, nullptr);
}

int main()
{
	ChiakiLog log;
	Capture capture;
	chiaki_log_init(&log, CHIAKI_LOG_ERROR | CHIAKI_LOG_WARNING | CHIAKI_LOG_INFO, record, &capture);
	int16_t silence[960 * 2] = {};
	bool missing_effect_session = false;
	for(bool effects : {false, true, false})
	{
		auto stream = android_chiaki_audio_output_new(&log, effects);
		for(uint32_t channels : {1u, 2u})
		{
			android_chiaki_audio_output_settings(channels, 48000, stream);
			for(unsigned i = 0; i < 20; ++i)
			{
				android_chiaki_audio_output_frame(silence, 960 * channels, stream);
				usleep(20000);
			}
			int32_t id = android_chiaki_audio_output_effect_session_id(stream);
			if(effects && id <= 0)
				missing_effect_session = true;
			if(!effects && id != 0)
			{
				android_chiaki_audio_output_free(stream);
				return 1;
			}
		}
		android_chiaki_audio_output_free(stream);
	}
	if(capture.streams_started != 6)
		return 1;
	if(missing_effect_session)
	{
		std::puts("SKIP: ordinary audio started, no effects session allocated on this device");
		return 77;
	}
	std::puts("PASS effects off/on/off on six streams");
}
