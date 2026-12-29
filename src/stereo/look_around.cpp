// look_around.cpp - from the game's camera in a cab to the direction the player looks in.
#include "stereo/look_around.h"
#include <algorithm>
#include <cmath>
#include <numbers>

namespace dtvr::stereo {

void LookAround::update(const GameCamera &game, const GameCamera &seat, LookInput &input, double now,
                        const std::optional<TurnFrame> &evenly) {
    constexpr double kHighest = 1.4;  // radians
    constexpr double kTurn = 2.0 * std::numbers::pi;
    const Vector3 ahead = rotate(inverse(turnOf(seat)) * turnOf(game), kForward);
    const double headYaw = std::atan2(ahead.x, -ahead.z);
    const double headPitch = std::asin(std::clamp(ahead.y, -1.0, 1.0));
    const double moved = headYaw_ ? std::remainder(headYaw - *headYaw_, kTurn) : 0.0;
    const bool follows = headYaw_ && std::fabs(moved) <= SoftTurn::kJump;
    const double turned = follows ? moved : 0.0;
    const double tilted = follows ? headPitch - headPitch_ : 0.0;
    headYaw_ = headYaw;
    headPitch_ = headPitch;
    const LookInput::Looking looking = input.update(headPitch, tilted, now);
    if (looking.turns) {
        yaw_ = std::remainder(yaw_ + turned, kTurn);
    }
    if (looking.tilts) {
        pitch_ = std::clamp(pitch_ + tilted, -kHighest, kHighest);
    }
    // The last frame's tilt is in it too, and was not followed yet.
    pitch_ -= looking.takeBack == 0.0 ? 0.0 : looking.takeBack - tilted;
    const ViewTurn even = even_.update({.heading = yaw_, .elevation = pitch_}, evenly);
    shown_ = {.heading = softYaw_.update(even.heading, seconds_, damping_),
              .elevation = softPitch_.update(even.elevation, seconds_, damping_)};
}

GameCamera LookAround::turned(const GameCamera &camera) const {
    GameCamera looking = camera;
    turnTo(looking, turnOf(camera) * aboutUp(-shown_.heading) * aboutRight(shown_.elevation));
    return looking;
}

}  // namespace dtvr::stereo
