// SPDX-License-Identifier: LicenseRef-AGPL-3.0-only-OpenSSL
#include <chiaki/launchspec.h>
#include <chiaki/session.h>
#include <assert.h>
#include <stdio.h>
#include <string.h>

int main(void)
{
    const unsigned rates[] = {15000, 25000, 40000, 50000, 60000, 80000, 100000};
    uint8_t fixture[CHIAKI_HANDSHAKE_KEY_SIZE] = {0};
    ChiakiLaunchSpec spec = {
        .target = CHIAKI_TARGET_PS5_1, .mtu = 1450, .rtt = 20, .handshake_key = fixture,
        .width = 1920, .height = 1080, .max_fps = 60, .codec = CHIAKI_CODEC_H265,
    };
    char body[4096];
    for(size_t i = 0; i < sizeof(rates) / sizeof(rates[0]); ++i)
    {
        spec.bw_kbps_sent = rates[i];
        assert(chiaki_launchspec_format(body, sizeof(body), &spec) > 0);
        char expected[32];
        snprintf(expected, sizeof(expected), "\"bwKbpsSent\":%u,", rates[i]);
        assert(strstr(body, expected) && strstr(body, "\"videoCodec\":\"hevc\""));
        assert(strstr(body, "\"dynamicRange\":\"SDR\"") && strstr(body, "\"maxFps\":60,"));
        assert(strstr(body, "\"width\":1920,\"height\":1080"));
    }
    puts("All seven PS5 bitrate requests serialize as 1080p60 HEVC SDR");
    return 0;
}
