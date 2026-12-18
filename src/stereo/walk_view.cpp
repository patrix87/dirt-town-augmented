// walk_view.cpp - the camera at the walker's eyes.
#include "stereo/walk_view.h"

namespace dtvr::stereo {

GameCamera WalkView::camera(const GameCamera &game, const std::optional<Pose> &walker) {
    constexpr float kNear = 0.1f;  // metres; the game's 0.3 would cut open what the player stands at
    walker_ = walker;
    if (!walker) {
        return game;
    }
    GameCamera eyes = game;
    eyes.pitch = 0.0f;
    eyes.roll = 0.0f;
    eyes.nearM = kNear;
    const Vector3 place = walker->place + rotate(turnOf(eyes), kEyes + offset_);
    eyes.position = {place.x, place.y, place.z, game.position[3]};
    return eyes;
}

}  // namespace dtvr::stereo
