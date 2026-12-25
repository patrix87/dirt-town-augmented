// eye_passes.cpp - the passes of the eye's picture, by their images' sizes.
#include "stereo/eye_passes.h"
#include <algorithm>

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

}  // namespace

bool isEyeSized(ImageSize image, ImageSize scene) {
    if (scene.width == 0 || scene.height == 0) {
        return false;
    }
    for (std::uint32_t halvings = 0; halvings <= kMostHalvings; halvings++) {
        const ImageSize halved{.width = scene.width >> halvings, .height = scene.height >> halvings};
        if (halved.width < kLeastHalfPixels || halved.height < kLeastHalfPixels) {
            return false;
        }
        if (isSceneSized(image, halved)) {
            return true;
        }
    }
    return false;
}

PassKind passKind(std::span<const ImageSize> colours, std::optional<ImageSize> depth, ImageSize scene) {
    const bool eyeColour = std::ranges::any_of(colours, [scene](ImageSize image) { return isEyeSized(image, scene); });
    if (eyeColour || (depth && scene.width != 0 && isSceneSized(*depth, scene))) {
        return PassKind::eye;
    }
    return !colours.empty() && depth ? PassKind::mirror : PassKind::shared;
}

}  // namespace dtvr::stereo
