// SPDX-License-Identifier: LicenseRef-AGPL-3.0-only-OpenSSL
#pragma once

// Per output route. Android may disconnect the replacement stream again.
enum class AudioReconnect { Normal, RetryEffects, Compatibility, Exhausted };

inline AudioReconnect next_audio_reconnect(AudioReconnect current, bool had_effect_session)
{
	switch(current)
	{
	case AudioReconnect::Normal:
		return had_effect_session ? AudioReconnect::RetryEffects : AudioReconnect::Compatibility;
	case AudioReconnect::RetryEffects:
		return AudioReconnect::Compatibility;
	default:
		return AudioReconnect::Exhausted;
	}
}
