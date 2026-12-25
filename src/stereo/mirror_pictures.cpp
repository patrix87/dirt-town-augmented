// mirror_pictures.cpp - which mirror the game draws in a pass, and its picture changed.
#include "stereo/mirror_pictures.h"
#include <array>
#include <string_view>
#include <utility>
#include "mod/log.h"

namespace dtvr::stereo {

void MirrorPictures::sceneBlock(std::span<const float> block, std::size_t eye) {
    if (block.size() != kGlassBlockFloats || eye >= glasses_.size()) {
        return;  // most blocks: one comparison
    }
    if (const std::optional<MirrorGlasses> glasses = readGlassBlock(block)) {
        glasses_.at(eye) = glasses;
        glassNow_ = true;
    }
}

void MirrorPictures::frameStarted() {
    drawn_ = std::exchange(glassNow_, false);
}

void MirrorPictures::passStarted() {
    pass_.reset();
    drawing_.reset();
}

std::size_t MirrorPictures::apply(std::span<float> block, const std::optional<ViewMatrices> &view, bool forPixels,
                                  std::size_t eye, const MirrorTurns &turns) {
    // Each view block of another camera: the mirror drawn from here on (the pixels' block repeats the vertices').
    if (view && drawing_ != view->viewProjection) {
        drawing_ = view->viewProjection;
        pass_.reset();
        begin(*view, eye, turns);
    }
    return pass_ ? pass_->apply(block, forPixels) : 0;
}

// A view block of another camera in the pass: the mirror drawn from here on, by its glass in the eye's last scene.
void MirrorPictures::begin(const ViewMatrices &view, std::size_t eye, const MirrorTurns &turns) {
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
            constexpr std::array<std::size_t, 3> kLastRow{3, 7, 11};  // x, y and z of the way the picture looks
            const Matrix4 &looks = view.viewProjection;
            log::info("mirrors: the game draws a picture out of no glass it drew last, looking along {:.2f}, {:.2f}, "
                      "{:.2f}; left as it is",
                      looks.at(kLastRow[0]), looks.at(kLastRow[1]), looks.at(kLastRow[2]));
        }
        return;
    }
    const MirrorGlass glass = glassNow(*found, view.viewProjection);
    const MirrorPlace place = placeOf(glass, turns.right, turns.eyeFromSeat);
    const MirrorTurn turn = turns.placed ? turns.byPlace.at(static_cast<std::size_t>(place)) : MirrorTurn{};
    const std::optional<MirrorChange> change =
        mirrorChange(view.viewProjection, glass, turn, turns.right, turns.widening);
    if (change) {
        pass_.emplace(view, *change);
    }
    if (turns.placed && !std::exchange(logged_.at(static_cast<std::size_t>(place)), true)) {
        constexpr std::array<std::string_view, kMirrorPlaces> kPlaces{"left", "middle", "right"};
        const double distance = -dot(glass.centre, glass.normal);
        log::info("mirrors: the picture of mirror {}, the {} one, {:.2f} m to the right of the eye, is {}: the glass "
                  "{:.2f} m from the eye, turned {:.1f} degrees right and {:.1f} up",
                  mirror.value_or(0) + 1, kPlaces.at(static_cast<std::size_t>(place)), dot(glass.centre, turns.right),
                  change ? "changed" : "left as the game drew it", distance, turn.right, turn.up);
    }
}

}  // namespace dtvr::stereo
