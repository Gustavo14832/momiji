// SPDX-License-Identifier: GPL-3.0-only
#pragma once

#include <android/data_space.h>
#include <cstdint>

namespace vkr {

enum class ColorMatrix { Bt601, Bt709, Bt2020 };
struct VideoColor {
    ColorMatrix matrix;
    bool fullRange;
};

// The Android standard defines the Y'CbCr coefficients; the transfer describes
// an independent aspect. Do not infer either from a codec, bitrate or resolution.
inline VideoColor sampledColor(int32_t dataSpace, bool hdr, VideoColor fallback) {
    if (hdr) return {ColorMatrix::Bt2020, fallback.fullRange};
    const int transfer = dataSpace & TRANSFER_MASK;
    if (transfer != TRANSFER_SMPTE_170M && transfer != TRANSFER_SRGB &&
        transfer != TRANSFER_GAMMA2_2 && transfer != TRANSFER_GAMMA2_6 &&
        transfer != TRANSFER_GAMMA2_8) return fallback;

    const int range = dataSpace & RANGE_MASK;
    if (range != RANGE_FULL && range != RANGE_LIMITED) return fallback;
    switch (dataSpace & STANDARD_MASK) {
        case STANDARD_BT709:
            return {ColorMatrix::Bt709, range == RANGE_FULL};
        case STANDARD_BT601_625:
        case STANDARD_BT601_525:
            return {ColorMatrix::Bt601, range == RANGE_FULL};
        default:
            // The unadjusted 525/625 standards have different coefficients and
            // cannot be represented by Vulkan's YCBCR_601 matrix.
            return fallback;
    }
}

} // namespace vkr
