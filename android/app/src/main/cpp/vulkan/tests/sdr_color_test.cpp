// SPDX-License-Identifier: GPL-3.0-only
#include "sdr_color.h"

#include <cassert>
#include <cstdio>
#include <initializer_list>

using namespace vkr;

int main() {
    constexpr VideoColor reference {ColorMatrix::Bt709, false};
    auto check = [&](int space, ColorMatrix matrix, bool full) {
        auto color = sampledColor(space, false, reference);
        assert(color.matrix == matrix && color.fullRange == full);
    };
    check(ADATASPACE_BT709, ColorMatrix::Bt709, false);
    check(ADATASPACE_BT601_625, ColorMatrix::Bt601, false);
    check(ADATASPACE_BT601_525, ColorMatrix::Bt601, false);
    check(ADATASPACE_JFIF, ColorMatrix::Bt601, true);
    check(STANDARD_BT709 | TRANSFER_SMPTE_170M | RANGE_FULL, ColorMatrix::Bt709, true);
    // Same matrix, different range, then absence of metadata on the next image.
    check(STANDARD_BT709 | TRANSFER_SMPTE_170M | RANGE_LIMITED, ColorMatrix::Bt709, false);
    for (int invalid : {int(ADATASPACE_UNKNOWN), int(ADATASPACE_BT2020_PQ), int(ADATASPACE_BT2020_HLG),
                        int(STANDARD_BT601_625 | TRANSFER_LINEAR | RANGE_FULL),
                        int(STANDARD_BT601_525_UNADJUSTED | TRANSFER_SMPTE_170M | RANGE_FULL),
                        int(STANDARD_BT601_625_UNADJUSTED | TRANSFER_SMPTE_170M | RANGE_FULL),
                        int(STANDARD_BT601_625 | RANGE_FULL), int(STANDARD_BT601_625 | TRANSFER_SMPTE_170M),
                        int(STANDARD_BT709 | TRANSFER_SRGB | RANGE_EXTENDED)}) {
        check(invalid, reference.matrix, reference.fullRange);
    }
    const VideoColor custom {ColorMatrix::Bt601, true};
    auto fallback = sampledColor(ADATASPACE_UNKNOWN, false, custom);
    assert(fallback.matrix == custom.matrix && fallback.fullRange);
    auto hdr = sampledColor(ADATASPACE_JFIF, true, reference);
    assert(hdr.matrix == ColorMatrix::Bt2020 && !hdr.fullRange);
    std::puts("SDR dataspace tests passed");
}
