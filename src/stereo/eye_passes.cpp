// eye_passes.cpp - the passes of the eye's picture, by their images' sizes.
#include "stereo/eye_passes.h"
#include <algorithm>
#include <cstddef>
#include "stereo/game_camera.h"

namespace dtvr::stereo {
namespace {

constexpr std::uint32_t kMostHalvings = 6;     // down to a 64th of each side
constexpr std::uint32_t kLeastHalfPixels = 8;  // a halving smaller than this is not told apart

// Within a pixel: a side halved may round either way.
bool nearSide(std::uint32_t side, std::uint32_t halved) {
    return side + 1 >= halved && side <= halved + 1;
}

bool isSceneSized(ImageSize image, ImageSize scene) {
    return nearSide(image.width, scene.width) && nearSide(image.height, scene.height);
}

// How many times the scene's size is halved in an image of the eye's picture; none for any other image.
std::optional<std::uint32_t> halvingsOf(ImageSize image, ImageSize scene) {
    if (scene.width == 0 || scene.height == 0) {
        return std::nullopt;
    }
    for (std::uint32_t halvings = 0; halvings <= kMostHalvings; halvings++) {
        const ImageSize halved{.width = scene.width >> halvings, .height = scene.height >> halvings};
        if (halved.width < kLeastHalfPixels || halved.height < kLeastHalfPixels) {
            return std::nullopt;
        }
        if (isSceneSized(image, halved)) {
            return halvings;
        }
    }
    return std::nullopt;
}

}  // namespace

bool isEyeSized(ImageSize image, ImageSize scene) {
    return halvingsOf(image, scene).has_value();
}

std::optional<ImageSize> resized(ImageSize image, ImageSize scene, ImageSize wanted) {
    const std::optional<std::uint32_t> halvings = halvingsOf(image, scene);
    if (!halvings) {
        return std::nullopt;
    }
    return ImageSize{.width = std::max(wanted.width >> *halvings, 1U),
                     .height = std::max(wanted.height >> *halvings, 1U)};
}

void resizePictures(std::span<float> block, ImageSize scene, ImageSize wanted) {
    constexpr float kMostPixels = 65536.0f;  // a side: more is no picture's
    if (block.size() < kPictureSizesAt + kPictureSizes * 2) {
        return;
    }
    const std::span sizes = block.subspan(kPictureSizesAt, kPictureSizes * 2);
    for (std::size_t i = 0; i < sizes.size(); i += 2) {
        const float width = sizes[i];
        const float height = sizes[i + 1];
        if (!(width >= 1.0f && width < kMostPixels && height >= 1.0f && height < kMostPixels)) {
            continue;
        }
        const ImageSize image{.width = static_cast<std::uint32_t>(width), .height = static_cast<std::uint32_t>(height)};
        if (const std::optional<ImageSize> size = resized(image, scene, wanted)) {
            sizes[i] = static_cast<float>(size->width);
            sizes[i + 1] = static_cast<float>(size->height);
        }
    }
}

PassKind passKind(std::span<const ImageSize> colours, std::optional<ImageSize> depth, ImageSize scene) {
    const bool eyeColour = std::ranges::any_of(colours, [scene](ImageSize image) { return isEyeSized(image, scene); });
    if (eyeColour || (depth && scene.width != 0 && isSceneSized(*depth, scene))) {
        return PassKind::eye;
    }
    return !colours.empty() && depth ? PassKind::mirror : PassKind::shared;
}

}  // namespace dtvr::stereo
