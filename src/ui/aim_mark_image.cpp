// aim_mark_image.cpp - the dot and its ring, with soft edges a pixel wide.
#include "ui/aim_mark_image.h"
#include <algorithm>
#include <cmath>

namespace dtvr::ui {

AimMarkImage aimMarkImage() {
    constexpr double kDot = 5.0;   // pixels: the white dot's radius
    constexpr double kRing = 8.0;  // pixels: the dark ring's outer radius
    constexpr double kRingAlpha = 0.8;
    constexpr double kFull = 255.0;
    constexpr double kMiddle = kAimMarkPixels / 2.0;
    AimMarkImage image{};
    for (std::size_t row = 0; row < kAimMarkPixels; row++) {
        for (std::size_t column = 0; column < kAimMarkPixels; column++) {
            const double distance =
                std::hypot(static_cast<double>(column) + 0.5 - kMiddle, static_cast<double>(row) + 0.5 - kMiddle);
            const double white = std::clamp(kDot - distance + 0.5, 0.0, 1.0);
            const double cover = std::clamp(kRing - distance + 0.5, 0.0, 1.0) * kRingAlpha;
            const double alpha = white + (1.0 - white) * cover;
            const std::size_t pixel = (row * kAimMarkPixels + column) * 4;
            const auto colour = static_cast<std::uint8_t>(std::lround(white * kFull));
            image.at(pixel) = colour;
            image.at(pixel + 1) = colour;
            image.at(pixel + 2) = colour;
            image.at(pixel + 3) = static_cast<std::uint8_t>(std::lround(alpha * kFull));
        }
    }
    return image;
}

}  // namespace dtvr::ui
