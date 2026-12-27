// mirror_crop.cpp - the window's shape cut out of an eye's picture.
#include "stereo/mirror_crop.h"
#include <algorithm>
#include <cmath>
#include <numbers>

namespace dtvr::stereo {
namespace {

// Where along a side of size pixels a part of length pixels begins, to be centred on centre and stay inside.
std::uint32_t start(double centre, double length, double size) {
    return static_cast<std::uint32_t>(std::lround(std::clamp(centre - length / 2.0, 0.0, size - length)));
}

}  // namespace

PictureRect mirrorCrop(std::uint32_t width, std::uint32_t height, std::uint32_t windowWidth, std::uint32_t windowHeight,
                       const EyeView &eye) {
    const PictureRect whole{.x = 0, .y = 0, .width = width, .height = height};
    if (width == 0 || height == 0 || windowWidth == 0 || windowHeight == 0 || eye.right <= eye.left ||
        eye.up <= eye.down) {
        return whole;
    }
    const double pictureShape = static_cast<double>(width) / height;
    const double windowShape = static_cast<double>(windowWidth) / windowHeight;
    const double cropWidth = windowShape > pictureShape ? width : height * windowShape;
    const double cropHeight = windowShape > pictureShape ? width / windowShape : height;
    // Straight ahead is where the tangent is 0: left is negative, and down.
    const double centreX = width * -eye.left / (eye.right - eye.left);
    const double centreY = height * eye.up / (eye.up - eye.down);
    return {.x = start(centreX, cropWidth, width),
            .y = start(centreY, cropHeight, height),
            .width = static_cast<std::uint32_t>(std::lround(cropWidth)),
            .height = static_cast<std::uint32_t>(std::lround(cropHeight))};
}

PictureRect wholeInside(std::uint32_t width, std::uint32_t height, const PictureRect &window) {
    if (width == 0 || height == 0 || window.width == 0 || window.height == 0) {
        return window;
    }
    const double scale =
        std::min(static_cast<double>(window.width) / width, static_cast<double>(window.height) / height);
    const auto shownWidth = std::max(static_cast<std::uint32_t>(std::lround(width * scale)), 1U);
    const auto shownHeight = std::max(static_cast<std::uint32_t>(std::lround(height * scale)), 1U);
    return {.x = window.x + (window.width - shownWidth) / 2,
            .y = window.y + (window.height - shownHeight) / 2,
            .width = shownWidth,
            .height = shownHeight};
}

std::array<PictureRect, 2> windowHalves(std::uint32_t x, std::uint32_t y, std::uint32_t width, std::uint32_t height) {
    const std::uint32_t left = width / 2;
    return {PictureRect{.x = x, .y = y, .width = left, .height = height},
            PictureRect{.x = x + left, .y = y, .width = width - left, .height = height}};
}

StreamerBand streamerBand(std::uint32_t width, std::uint32_t height, double windowShape, double fovDegrees) {
    const PictureRect whole{.x = 0, .y = 0, .width = width, .height = height};
    if (width == 0 || height == 0 || windowShape <= 0.0) {
        return {.fovDegrees = fovDegrees, .shown = whole};
    }
    constexpr double kHalfDegrees = 360.0 / std::numbers::pi;  // of a whole angle, per radian of its half
    constexpr double kWidestDegrees = 170.0;
    const double shape = static_cast<double>(width) / height;
    const double taller = std::max(windowShape / shape, 1.0);  // the image than the band
    const double upright = std::tan(fovDegrees / kHalfDegrees) * taller;
    const auto side = [](double pixels, std::uint32_t most) {
        return std::clamp(static_cast<std::uint32_t>(std::lround(pixels)), 1U, most);
    };
    const std::uint32_t across = side(height / taller * windowShape, width);
    const std::uint32_t tall = side(height / taller, height);
    return {.fovDegrees = std::min(std::atan(upright) * kHalfDegrees, kWidestDegrees),
            .shown = {.x = (width - across) / 2, .y = (height - tall) / 2, .width = across, .height = tall}};
}

PictureRect withMargin(const PictureRect &part, std::uint32_t width, std::uint32_t height) {
    constexpr std::uint32_t kShare = 32;
    const std::uint32_t margin = std::min(width, height) / kShare;
    const std::uint32_t x = part.x - std::min(margin, part.x);
    const std::uint32_t y = part.y - std::min(margin, part.y);
    return {.x = x,
            .y = y,
            .width = std::min(part.x + part.width + margin, width) - x,
            .height = std::min(part.y + part.height + margin, height) - y};
}

}  // namespace dtvr::stereo
