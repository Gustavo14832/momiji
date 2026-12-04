// SPDX-License-Identifier: LicenseRef-AGPL-3.0-only-OpenSSL
#include <chiaki/packetstats.h>
#include <string.h>

CHIAKI_EXPORT ChiakiErrorCode chiaki_packet_stats_init(ChiakiPacketStats *stats)
{
    memset(stats, 0, sizeof(*stats));
    return chiaki_mutex_init(&stats->mutex, false);
}

CHIAKI_EXPORT void chiaki_packet_stats_fini(ChiakiPacketStats *stats)
{
    chiaki_mutex_fini(&stats->mutex);
}

static void reset_stats(ChiakiPacketStats *stats)
{
    stats->gen_received = 0;
    stats->gen_lost = 0;
    stats->seq_min = stats->seq_max;
    stats->seq_received = 0;
    stats->seq_expected = 0;
    memset(stats->seq_seen, 0, sizeof(stats->seq_seen));
}

CHIAKI_EXPORT void chiaki_packet_stats_reset(ChiakiPacketStats *stats)
{
    chiaki_mutex_lock(&stats->mutex);
    reset_stats(stats);
    chiaki_mutex_unlock(&stats->mutex);
}

CHIAKI_EXPORT void chiaki_packet_stats_push_generation(ChiakiPacketStats *stats, uint64_t received, uint64_t lost)
{
    chiaki_mutex_lock(&stats->mutex);
    stats->gen_received += received;
    stats->gen_lost += lost;
    chiaki_mutex_unlock(&stats->mutex);
}

CHIAKI_EXPORT void chiaki_packet_stats_push_seq(ChiakiPacketStats *stats, ChiakiSeqNum16 seq_num)
{
    chiaki_mutex_lock(&stats->mutex);
    if(!stats->seq_initialized)
    {
        stats->seq_initialized = true;
        stats->seq_min = (ChiakiSeqNum16)(seq_num - 1);
        stats->seq_max = stats->seq_min;
    }
    const uint16_t forward = (uint16_t)(seq_num - stats->seq_max);
    if(forward && forward < 32768u)
    {
        // Retire the old bitmap at a full sequence cycle, rather than confusing
        // a new packet with an old duplicate. Normal measurement windows are short.
        if(stats->seq_expected + forward >= 32768u)
        {
            stats->gen_received += stats->seq_received;
            stats->gen_lost += stats->seq_expected - stats->seq_received;
            stats->seq_min = stats->seq_max;
            stats->seq_expected = stats->seq_received = 0;
            memset(stats->seq_seen, 0, sizeof(stats->seq_seen));
        }
        stats->seq_expected += forward;
        stats->seq_max = seq_num;
    }
    const uint16_t offset = (uint16_t)(seq_num - stats->seq_min);
    if(offset && offset <= stats->seq_expected)
    {
        const unsigned index = seq_num / 8u;
        const uint8_t mask = (uint8_t)(1u << (seq_num % 8u));
        if(!(stats->seq_seen[index] & mask))
        {
            stats->seq_seen[index] |= mask;
            ++stats->seq_received;
        }
    }
    chiaki_mutex_unlock(&stats->mutex);
}

CHIAKI_EXPORT void chiaki_packet_stats_get(ChiakiPacketStats *stats, bool reset, uint64_t *received, uint64_t *lost)
{
    chiaki_mutex_lock(&stats->mutex);
    *received = stats->gen_received + stats->seq_received;
    *lost = stats->gen_lost + stats->seq_expected - stats->seq_received;
    if(reset)
        reset_stats(stats);
    chiaki_mutex_unlock(&stats->mutex);
}
