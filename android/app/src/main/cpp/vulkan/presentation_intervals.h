// SPDX-License-Identifier: GPL-3.0-only
#pragma once

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <numeric>

namespace vkr {

// One window per swapchain. Called under the renderer's cadence mutex.
struct PresentationIntervals {
    // At 60 Hz this retains about 20 s, enough to resolve a 0.1% tail.
    std::array<int64_t, 1200> values {};
    size_t count = 0;
    size_t next = 0;
    int64_t lastNs = 0;

    void presented(int64_t actualNs) {
        if (actualNs <= lastNs) return;
        if (lastNs > 0) {
            values[next] = actualNs - lastNs;
            next = (next + 1) % values.size();
            count = std::min(count + 1, values.size());
        }
        lastNs = actualNs;
    }
};

struct PresentationSummary {
    double meanNs = 0, jitterNs = 0, low1Fps = 0, low01Fps = 0;
    int64_t p50Ns = 0, p95Ns = 0, p99Ns = 0, p999Ns = 0, maxNs = 0;
};

// Sort the display overlay's private snapshot, outside the render thread lock.
// A tail metric stays zero until there are enough observations to estimate it.
inline PresentationSummary summarizePresentation(PresentationIntervals& snapshot) {
    PresentationSummary result;
    const size_t count = snapshot.count;
    if (count == 0) return result;
    auto begin = snapshot.values.begin();
    auto end = begin + count;
    std::sort(begin, end);
    result.meanNs = std::accumulate(begin, end, 0.0) / count;
    double squares = 0;
    for (auto it = begin; it != end; ++it) {
        double difference = *it - result.meanNs;
        squares += difference * difference;
    }
    result.jitterNs = std::sqrt(squares / count);
    auto percentile = [&](size_t perThousand) {
        return begin[(count * perThousand + 999) / 1000 - 1];
    };
    auto lowFps = [&](size_t denominator) {
        size_t tail = (count + denominator - 1) / denominator;
        return 1e9 * tail / std::accumulate(end - tail, end, 0.0);
    };
    result.p50Ns = percentile(500);
    result.p95Ns = percentile(950);
    result.p99Ns = percentile(990);
    result.maxNs = *(end - 1);
    if (count >= 100) result.low1Fps = lowFps(100);
    if (count >= 1000) {
        result.p999Ns = percentile(999);
        result.low01Fps = lowFps(1000);
    }
    return result;
}

} // namespace vkr
