// walk_view.cpp - the camera at the walker's eyes.
#include "stereo/walk_view.h"
#include <algorithm>

namespace dtvr::stereo {

GameCamera WalkView::camera(const GameCamera &game, const std::optional<Pose> &walker, bool playerTilts) {
    constexpr float kNear = 0.1f;       // metres; the game's 0.3 would cut open what the player stands at
    constexpr float kMostPitch = 1.4f;  // radians, 80 degrees up or down
    walker_ = walker;
    if (!walker) {
        gamePitch_.reset();
        pitch_ = 0.0f;
        return game;
    }
    if (gamePitch_ && playerTilts) {
        pitch_ = std::clamp(pitch_ + (game.pitch - *gamePitch_), -kMostPitch, kMostPitch);
    }
    gamePitch_ = game.pitch;
    GameCamera eyes = game;
    eyes.pitch = looksUp_ ? pitch_ : 0.0f;
    eyes.roll = 0.0f;
    eyes.nearM = kNear;
    const Vector3 place = walker->place + rotate(turnOf(eyes), kEyes + offset_);
    eyes.position = {place.x, place.y, place.z, game.position[3]};
    return eyes;
}

}  // namespace dtvr::stereo
