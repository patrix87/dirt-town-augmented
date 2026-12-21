// walk_view.cpp - the camera at the walker's eyes.
#include "stereo/walk_view.h"
#include <algorithm>

namespace dtvr::stereo {

GameCamera WalkView::camera(const GameCamera &game, const std::optional<Pose> &walker, double playerTilt) {
    constexpr float kNear = 0.1f;       // metres; the game's 0.3 would cut open what the player stands at
    constexpr double kMostPitch = 1.4;  // radians, 80 degrees up or down
    walker_ = walker;
    if (!walker) {
        pitch_ = 0.0;
        return game;
    }
    pitch_ = looksUp_ ? std::clamp(pitch_ + playerTilt, -kMostPitch, kMostPitch) : 0.0;
    GameCamera eyes = game;
    eyes.pitch = static_cast<float>(pitch_);
    eyes.roll = 0.0f;
    eyes.nearM = kNear;
    const Vector3 place = walker->place + rotate(turnOf(eyes), kEyes + offset_);
    eyes.position = {place.x, place.y, place.z, game.position[3]};
    return eyes;
}

}  // namespace dtvr::stereo
