// SPDX-License-Identifier: GPL-3.0-only
#include "presentation_intervals.h"
#include <cassert>
#include <cmath>
#include <cstdio>

using namespace vkr;

int main() {
    PresentationIntervals window;
    window.presented(0);
    window.presented(10);
    window.presented(10);  // Duplicated and out-of-order reports.
    window.presented(2);
    assert(window.count == 0 && window.lastNs == 10);
    assert(summarizePresentation(window).meanNs == 0);

    constexpr int64_t normal = 16'683'333; // nominal 60000/1001 Hz
    for (int i = 0; i < 99; ++i) window.presented(window.lastNs + normal);
    auto s = summarizePresentation(window);
    assert(s.meanNs == normal && s.jitterNs == 0 && s.low1Fps == 0);
    window.presented(window.lastNs + normal);
    s = summarizePresentation(window);
    assert(std::abs(s.low1Fps - 60000.0 / 1001.0) < 0.00001 && s.low01Fps == 0);

    // At exactly 1000 intervals P99.9 and the slowest 0.1% have different meanings.
    while (window.count < 999) window.presented(window.lastNs + normal);
    window.presented(window.lastNs + 5 * normal);
    auto snapshot = window;
    s = summarizePresentation(snapshot);
    assert(s.p50Ns == normal && s.p95Ns == normal && s.p99Ns == normal && s.p999Ns == normal);
    assert(s.maxNs == 5 * normal && std::abs(s.low01Fps - 1e9 / (5 * normal)) < 0.00001);
    assert(std::abs(s.low1Fps - 1e10 / (14 * normal)) < 0.00001);
    assert(std::abs(s.meanNs - normal * 1.004) < 0.00001);
    assert(std::abs(s.jitterNs - 4 * normal * std::sqrt(0.001 * 0.999)) < 0.00001);

    // Keep a real pause. Once overwritten, the oldest outlier must leave the bounded window.
    constexpr int64_t pause = 5'000'000'000;
    window.presented(window.lastNs + pause);
    snapshot = window;
    assert(summarizePresentation(snapshot).maxNs == pause);
    for (size_t i = 0; i < window.values.size(); ++i) window.presented(window.lastNs + normal);
    assert(window.count == window.values.size());
    assert(summarizePresentation(window).maxNs == normal);
    std::puts("Presentation interval tests passed");
}
