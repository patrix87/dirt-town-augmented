// mirror_crop.cpp - the window's shape cut out of an eye's picture.
#include "stereo/mirror_crop.h"
#include <algorithm>
#include <cmath>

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

}  // namespace dtvr::stereo
