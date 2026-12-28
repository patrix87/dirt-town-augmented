// mirror_pictures.cpp - where the game draws each mirror from, which one it draws in a pass, and its picture changed.
#include "stereo/mirror_pictures.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <numbers>
#include <string_view>
#include <utility>
#include "common/settings.h"
#include "mod/log.h"
#include "stereo/mirror_cone.h"

namespace dtvr::stereo {

void MirrorPictures::frameStarted() {
    drawn_ = std::exchange(drawsNow_, false);
}

void MirrorPictures::runStarts(const MirrorTurns &turns, std::span<const Vector3> eyes) {
    count_ = 0;
    passStarted();
    turns_ = turns;
    eyeCount_ = std::min(eyes.size(), eyes_.size());
    std::ranges::copy(eyes.first(eyeCount_), eyes_.begin());
}

std::optional<Vector3> MirrorPictures::cameraFor(const gamedata::GameGlass &glass) {
    if (count_ == mirrors_.size()) {
        return std::nullopt;  // never: the game draws three at most
    }
    drawsNow_ = true;
    Mirror &mirror = mirrors_.at(count_);
    mirror = {.glass = {.centre = glass.centre, .normal = glass.normal}, .turn = {}, .drawnFrom = {}};
    const MirrorPlace place = placeOf(mirror.glass, turns_.right, turns_.cameraFromSeat);
    // The player's width, and more for the farther outside mirror.
    mirror.width = mirrorWidth(static_cast<float>(glass.wide), turns_.percent);
    if (turns_.placed) {
        mirror.turn = turns_.byPlace.at(static_cast<std::size_t>(place));
        if (fits_.learn(mirror.glass, turns_)) {
            logged_ = {};  // each mirror's width again, now that it may be another
        }
        mirror.width = fits_.widthOf(place, mirror.width);
    }
    const GlassWindow window{.glass = mirror.glass,
                             .across = glass.across,
                             .upwards = glass.upwards,
                             .halfAcross = glass.halfAcross,
                             .halfUpwards = glass.halfUpwards};
    mirror.drawnFrom =
        mirrorCamera(window, mirror.turn, turns_, mirror.width, glass.reachM, std::span(eyes_).first(eyeCount_));
    if (turns_.placed && !std::exchange(logged_.at(static_cast<std::size_t>(place)), true)) {
        // Of the camera's cone across the glass, from edge to edge.
        const Vector3 from = mirror.drawnFrom - mirror.glass.centre;
        const double behind = -dot(from, mirror.glass.normal);
        const double aside = dot(from, glass.across);
        const double angle =
            std::atan2(glass.halfAcross - aside, behind) + std::atan2(glass.halfAcross + aside, behind);
        describe(mirror, place, angle, glass.reachM);
    }
    return mirror.drawnFrom;
}

void MirrorPictures::cameraMade(const Matrix4 &viewProjection) {
    if (count_ < mirrors_.size()) {
        mirrors_.at(count_++).viewProjection = viewProjection;
    }
}

void MirrorPictures::describe(const Mirror &mirror, MirrorPlace place, double angle, double reach) {
    constexpr std::array<std::string_view, kMirrorPlaces> kPlaces{"left", "middle", "right"};
    constexpr double kDegrees = 180.0 / std::numbers::pi;
    log::info("mirrors: the picture of mirror {}, the {} one, {:.2f} m to the right of the eye, is changed: the glass "
              "{:.2f} m from the eye, turned {:.1f} degrees right and {:.1f} up, shown {:.2f} times as wide as flat, "
              "drawn {:.0f} degrees across to {:.0f} m",
              count_ + 1, kPlaces.at(static_cast<std::size_t>(place)), dot(mirror.glass.centre, turns_.right),
              -dot(mirror.glass.centre, mirror.glass.normal), mirror.turn.right, mirror.turn.up, mirror.width,
              angle * kDegrees, reach);
}

void MirrorPictures::passStarted() {
    // Only of a pass with no mirror at all: one played again for the other eye first gets the constants that were there
    // before it, among them the view block of the shadows or of the eye.
    if (unknown_ && !known_ && !std::exchange(unknownLogged_, true)) {
        log::write("mirrors: the game draws a picture from a camera that is none of its mirrors'; left as it is");
    }
    unknown_ = false;
    known_ = false;
    pass_.reset();
    drawing_.reset();
}

std::size_t MirrorPictures::apply(std::span<const float> block, std::span<float> out,
                                  const std::optional<ViewMatrices> &view, bool forPixels, const Vector3 &eye) {
    // Each view block of another camera: the mirror drawn from here on (the pixels' block repeats the vertices').
    if (view && drawing_ != view->viewProjection) {
        drawing_ = view->viewProjection;
        pass_.reset();
        begin(*view, eye);
    }
    return pass_ ? pass_->apply(block, out, forPixels) : 0;
}

// The mirror of this run whose camera has this view-projection: the very matrix, but for the last bits, should the game
// multiply it again.
const MirrorPictures::Mirror *MirrorPictures::mirrorOf(const Matrix4 &viewProjection) const {
    constexpr float kMostOff = 1e-4F;  // of the matrix's largest value
    for (const Mirror &mirror : std::span(mirrors_).first(count_)) {
        float largest = 0.0F;
        float off = 0.0F;
        for (std::size_t i = 0; i < viewProjection.size(); i++) {
            largest = std::max(largest, std::fabs(mirror.viewProjection.at(i)));
            off = std::max(off, std::fabs(viewProjection.at(i) - mirror.viewProjection.at(i)));
        }
        if (off <= largest * kMostOff) {
            return &mirror;
        }
    }
    return nullptr;
}

// A view block of another camera in the pass: the mirror drawn from here on.
void MirrorPictures::begin(const ViewMatrices &view, const Vector3 &eye) {
    const Mirror *const mirror = mirrorOf(view.viewProjection);
    if (mirror == nullptr) {
        unknown_ = unknown_ || count_ != 0;
        return;
    }
    known_ = true;
    if (const std::optional<MirrorChange> change =
            mirrorChange(mirror->glass, mirror->drawnFrom, mirror->turn, turns_, mirror->width, eye)) {
        pass_.emplace(view, *change);
    }
}

}  // namespace dtvr::stereo
