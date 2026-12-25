// walk_view.cpp - the camera at the walker's eyes.
#include "stereo/walk_view.h"
#include <algorithm>

namespace dtvr::stereo {

GameCamera WalkView::camera(const GameCamera &game, const std::optional<Pose> &walker, double playerTilt,
                            const std::optional<TurnFrame> &evenly) {
    constexpr float kNear = 0.1f;       // metres; the game's 0.3 would cut open what the player stands at
    constexpr double kMostPitch = 1.4;  // radians, 80 degrees up or down
    walker_ = walker;
    if (!walker) {
        level();
        return game;
    }
    pitch_ = looksUp_ ? std::clamp(pitch_ + playerTilt, -kMostPitch, kMostPitch) : 0.0;
    GameCamera eyes = game;
    const ViewTurn shown = even_.update({.heading = game.yaw, .elevation = pitch_}, evenly);
    eyes.yaw = static_cast<float>(shown.heading);
    eyes.pitch = static_cast<float>(shown.elevation);
    eyes.roll = 0.0f;
    eyes.nearM = kNear;
    // The eyes stay above the walker, turned with the heading only: turned with the tilt too, they swung forward and
    // back around the feet as the player looked up and down (product owner's test, 2026-12-22).
    const Vector3 place = walker->place + rotate(aboutUp(-static_cast<double>(eyes.yaw)), kEyes + offset_);
    eyes.position = {place.x, place.y, place.z, game.position[3]};
    return eyes;
}

}  // namespace dtvr::stereo
