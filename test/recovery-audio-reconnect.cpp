// SPDX-License-Identifier: LicenseRef-AGPL-3.0-only-OpenSSL
#include "audio-reconnect.hpp"
#include <cstdio>

int main()
{
	auto effects = next_audio_reconnect(AudioReconnect::Normal, true);
	if(effects != AudioReconnect::RetryEffects)
		return 1;
	// A retried session can either acquire its effects ID or fall back to ordinary audio.
	if(next_audio_reconnect(effects, true) != AudioReconnect::Compatibility ||
		next_audio_reconnect(effects, false) != AudioReconnect::Compatibility ||
		next_audio_reconnect(AudioReconnect::Normal, false) != AudioReconnect::Compatibility ||
		next_audio_reconnect(AudioReconnect::Compatibility, false) != AudioReconnect::Exhausted ||
		next_audio_reconnect(AudioReconnect::Exhausted, false) != AudioReconnect::Exhausted)
		return 1;
	std::puts("PASS effect retry, fallback, and bounded recovery");
}
