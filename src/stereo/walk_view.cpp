// walk_view.cpp - the camera at the walker's eyes.
#include "stereo/walk_view.h"
#include <algorithm>

namespace dtvr::stereo {

GameCamera WalkView::camera(const GameCamera &game, const std::optional<Pose> &walker, double playerTilt,
                            const std::optional<TurnFrame> &evenly, double seconds) {
    walker_ = walker;
    rides_ = false;
    if (!walker) {
        level();
        feet_.reset();
        return game;
    }
    GameCamera eyes = look(game, playerTilt, evenly, seconds);
    // The eyes stay above the walker, turned with the heading only: turned with the tilt too, they swung forward and
    // back around the feet as the player looked up and down (product owner's test, 2026-12-22).
    const Vector3 place =
        feet_.update(walker->place, seconds) + rotate(aboutUp(-static_cast<double>(eyes.yaw)), kEyes + offset_);
    eyes.position = {place.x, place.y, place.z, game.position[3]};
    return eyes;
}

GameCamera WalkView::ride(const GameCamera &game, const Pose &rider, double playerTilt,
                          const std::optional<TurnFrame> &evenly, double seconds) {
    walker_ = rider;
    rides_ = true;
    feet_.reset();
    GameCamera eyes = look(game, playerTilt, evenly, seconds);
    const Vector3 place = rider.place + rotate(rider.turn, kRiderEyes + offset_);
    eyes.position = {place.x, place.y, place.z, game.position[3]};
    return eyes;
}

// Where the eyes look: level, to the side as the game's camera, up and down as the player tilts them.
GameCamera WalkView::look(const GameCamera &game, double playerTilt, const std::optional<TurnFrame> &evenly,
                          double seconds) {
    constexpr float kNear = 0.1f;       // metres; the game's 0.3 would cut open what the player stands at
    constexpr double kMostPitch = 1.4;  // radians, 80 degrees up or down
    pitch_ = looksUp_ ? std::clamp(pitch_ + playerTilt, -kMostPitch, kMostPitch) : 0.0;
    GameCamera eyes = game;
    const ViewTurn even = even_.update({.heading = game.yaw, .elevation = pitch_}, evenly);
    const ViewTurn shown{.heading = heading_.update(even.heading, seconds, turning_),
                         .elevation = elevation_.update(even.elevation, seconds, turning_)};
    behind_ = {.heading = game.yaw - shown.heading, .elevation = pitch_ - shown.elevation};
    eyes.yaw = static_cast<float>(shown.heading);
    eyes.pitch = static_cast<float>(shown.elevation);
    eyes.roll = 0.0f;
    eyes.nearM = kNear;
    return eyes;
}

}  // namespace dtvr::stereo
