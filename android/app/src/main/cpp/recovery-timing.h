/* SPDX-License-Identifier: LicenseRef-AGPL-3.0-only-OpenSSL */
#ifndef MOMIJI_RECOVERY_TIMING_H
#define MOMIJI_RECOVERY_TIMING_H
#include <stdint.h>
#include <stddef.h>
#include <stdlib.h>
#include <string.h>
#define MOMIJI_TIMING_CAPACITY 256u
/* All accesses to a window must be synchronized by its owner. */
typedef struct {
    uint32_t values[MOMIJI_TIMING_CAPACITY];
    size_t next, count;
    uint64_t last_us;
} MomijiTimingWindow;
typedef struct { uint64_t average, p95, p99, maximum, count, last_us; } MomijiTimingSummary;
static inline void momiji_timing_push(MomijiTimingWindow *w, uint64_t value, uint64_t now) {
    w->values[w->next] = value > UINT32_MAX ? UINT32_MAX : (uint32_t)value;
    w->next = (w->next + 1u) % MOMIJI_TIMING_CAPACITY;
    if(w->count < MOMIJI_TIMING_CAPACITY) ++w->count;
    w->last_us = now;
}
static inline int momiji_timing_compare(const void *a, const void *b) {
    uint32_t x = *(const uint32_t *)a, y = *(const uint32_t *)b;
    return (x > y) - (x < y);
}
static inline MomijiTimingSummary momiji_timing_summary(const MomijiTimingWindow *w) {
    MomijiTimingSummary result = {0};
    if(!w->count) return result;
    uint32_t values[MOMIJI_TIMING_CAPACITY];
    memcpy(values, w->values, w->count * sizeof(*values));
    uint64_t sum = 0;
    for(size_t i = 0; i < w->count; ++i) sum += values[i];
    qsort(values, w->count, sizeof(*values), momiji_timing_compare);
    result.average = sum / w->count;
    result.p95 = values[(95u * w->count + 99u) / 100u - 1u];
    result.p99 = values[(99u * w->count + 99u) / 100u - 1u];
    result.maximum = values[w->count - 1u];
    result.count = w->count;
    result.last_us = w->last_us;
    return result;
}
#endif
