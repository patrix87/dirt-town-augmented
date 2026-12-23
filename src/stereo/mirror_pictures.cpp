// mirror_pictures.cpp - which mirror the game draws in a pass, and its picture changed.
#include "stereo/mirror_pictures.h"
#include <utility>
#include "mod/log.h"

namespace dtvr::stereo {

void MirrorPictures::sceneBlock(std::span<const float> block, std::size_t eye) {
    if (block.size() != kGlassBlockFloats || eye >= glasses_.size()) {
        return;  // most blocks: one comparison
    }
    if (const std::optional<MirrorGlasses> glasses = readGlassBlock(block)) {
        glasses_.at(eye) = glasses;
    }
}

void MirrorPictures::passStarted() {
    pass_.reset();
    sought_ = false;
}

std::size_t MirrorPictures::apply(std::span<float> block, const std::optional<ViewMatrices> &view, bool forPixels,
                                  std::size_t eye, const MirrorTurn &turn) {
    if (view && !sought_) {
        sought_ = true;
        begin(*view, eye, turn);
    }
    return pass_ ? pass_->apply(block, forPixels) : 0;
}

// The pass's first view block: the mirror it draws, by its glass in the eye's last scene.
void MirrorPictures::begin(const ViewMatrices &view, std::size_t eye, const MirrorTurn &turn) {
    if (eye >= glasses_.size()) {
        return;
    }
    const std::optional<MirrorGlasses> &seen = glasses_.at(eye);
    if (!seen) {
        return;  // no mirror in sight
    }
    const std::optional<std::size_t> mirror = mirrorOf(view.viewProjection, *seen);
    const std::optional<MirrorGlass> &found = mirror ? seen->at(*mirror) : std::optional<MirrorGlass>();
    if (!found) {
        if (!std::exchange(unknownLogged_, true)) {
            log::info("mirrors: the game draws a picture out of no glass it drew last; left as it is");
        }
        return;
    }
    const MirrorGlass &glass = *found;
    const std::optional<MirrorChange> change = mirrorChange(view.viewProjection, glass, turn);
    if (change) {
        pass_.emplace(view, *change);
    }
    if (!std::exchange(logged_, true)) {
        const double distance = -dot(glass.centre, glass.normal);
        log::info("mirrors: the picture of mirror {} is {}: the glass {:.2f} m from the eye, turned {:.1f} degrees out "
                  "and {:.1f} up",
                  mirror.value_or(0) + 1, change ? "changed" : "left as the game drew it", distance, turn.out, turn.up);
    }
}

}  // namespace dtvr::stereo
