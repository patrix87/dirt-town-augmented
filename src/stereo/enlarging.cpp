// enlarging.cpp - the sizes, the count of shifts and the textures' mip bias for a picture that DLSS or FSR enlarges.
#include "stereo/enlarging.h"
#include <algorithm>
#include <cmath>
#include "stereo/eye_motion.h"

namespace dtvr::stereo {

std::optional<PictureSize> drawnSize(const PictureSize &best, const PictureSize &shown) {
    const auto even = [](std::uint32_t side) {
        return side + side % 2;
    };
    const PictureSize drawn{.width = even(best.width), .height = even(best.height)};
    if (best.width == 0 || best.height == 0 || drawn.width >= shown.width || drawn.height >= shown.height) {
        return std::nullopt;
    }
    return drawn;
}

std::optional<PictureSize> fsrBestSize(UpscaleMode mode, const PictureSize &shown) {
    constexpr double kQuality = 1.5;
    constexpr double kBalanced = 1.7;
    constexpr double kPerformance = 2.0;
    double ratio = 0.0;
    switch (mode) {
        case UpscaleMode::quality:
            ratio = kQuality;
            break;
        case UpscaleMode::balanced:
            ratio = kBalanced;
            break;
        case UpscaleMode::performance:
            ratio = kPerformance;
            break;
        default:
            return std::nullopt;
    }
    const auto side = [ratio](std::uint32_t shownSide) {
        return static_cast<std::uint32_t>(static_cast<double>(shownSide) / ratio);
    };
    return PictureSize{.width = side(shown.width), .height = side(shown.height)};
}

std::size_t shiftCount(const PictureSize &drawn, const PictureSize &shown) {
    constexpr double kForEachPixel = 8.0;  // NVIDIA's guide to DLSS: the base count of phases
    const double pixelsDrawn = static_cast<double>(drawn.width) * drawn.height;
    const double pixelsShown = static_cast<double>(shown.width) * shown.height;
    if (pixelsDrawn <= 0.0 || pixelsShown <= pixelsDrawn) {
        return kShifts;
    }
    constexpr double kMost = 1024.0;  // more than any enlarging of DLSS needs: 72 for a third of each side
    const double count = std::min(std::ceil(kForEachPixel * pixelsShown / pixelsDrawn), kMost);
    return std::max(static_cast<std::size_t>(count), kShifts);
}

float textureBias(const PictureSize &drawn, const PictureSize &shown) {
    if (drawn.width == 0 || shown.width <= drawn.width) {
        return 0.0f;
    }
    return static_cast<float>(std::log2(static_cast<double>(drawn.width) / static_cast<double>(shown.width)));
}

}  // namespace dtvr::stereo
