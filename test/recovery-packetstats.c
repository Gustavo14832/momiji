// SPDX-License-Identifier: LicenseRef-AGPL-3.0-only-OpenSSL
#include <chiaki/packetstats.h>
#include <assert.h>
#include <stdio.h>

static void expect(ChiakiPacketStats *stats, uint64_t received, uint64_t lost)
{
    uint64_t r, l;
    chiaki_packet_stats_get(stats, false, &r, &l);
    assert(r == received && l == lost);
}

static void *send_duplicates(void *opaque)
{
    ChiakiPacketStats *stats = opaque;
    for(unsigned seq = 1; seq <= 2048; ++seq)
        chiaki_packet_stats_push_seq(stats, (uint16_t)seq);
    return NULL;
}

int main(void)
{
    ChiakiPacketStats stats;
    assert(chiaki_packet_stats_init(&stats) == CHIAKI_ERR_SUCCESS);
    expect(&stats, 0, 0);
    chiaki_packet_stats_push_seq(&stats, 65532);
    expect(&stats, 1, 0);
    chiaki_packet_stats_push_seq(&stats, 65535);
    expect(&stats, 2, 2);
    chiaki_packet_stats_push_seq(&stats, 65534);
    expect(&stats, 3, 1);
    chiaki_packet_stats_push_seq(&stats, 65534);
    expect(&stats, 3, 1);
    chiaki_packet_stats_push_seq(&stats, 0);
    expect(&stats, 4, 1);
    chiaki_packet_stats_push_generation(&stats, 5, 2);
    expect(&stats, 9, 3);
    uint64_t received, lost;
    chiaki_packet_stats_get(&stats, true, &received, &lost);
    assert(received == 9 && lost == 3);
    expect(&stats, 0, 0);
    chiaki_packet_stats_push_seq(&stats, 65533);
    expect(&stats, 0, 0); // Late packet belongs to the closed window.
    chiaki_packet_stats_push_seq(&stats, 32768);
    expect(&stats, 0, 0); // Ambiguous half-range jump.
    ChiakiThread senders[3];
    for(unsigned i = 0; i < 3; ++i)
        assert(chiaki_thread_create(&senders[i], send_duplicates, &stats) == CHIAKI_ERR_SUCCESS);
    for(unsigned i = 0; i < 3; ++i)
        assert(chiaki_thread_join(&senders[i], NULL) == CHIAKI_ERR_SUCCESS);
    expect(&stats, 2048, 0);
    for(unsigned seq = 2049; seq < 70000; ++seq)
        chiaki_packet_stats_push_seq(&stats, (uint16_t)seq);
    expect(&stats, 69999, 0); // Bitmap retirement over a full sequence cycle.
    chiaki_packet_stats_reset(&stats);
    expect(&stats, 0, 0);
    chiaki_packet_stats_fini(&stats);
    puts("Packet statistics passed, including wraparound, duplicate senders and reset windows");
    return 0;
}
