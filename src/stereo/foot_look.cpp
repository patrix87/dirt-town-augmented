// foot_look.cpp - the mouse's and the stick's turning of the view, at the game's own speed.
#include "stereo/foot_look.h"
#include <algorithm>
#include <cmath>
#include <numbers>
#include "common/soft_turn.h"

namespace dtvr::stereo {

void FootLook::learn(double mouseRight, double mouseDown, double gameYaw) {
    constexpr double kLearnCounts = 5.0;  // a sideways move of at least this many counts in a frame
    constexpr double kSideways = 0.25;    // of the move: at most this much of it up or down
    constexpr double kLeast = 1e-5;       // radians a count: below or above these, not a turn of the mouse's
    constexpr double kMost = 0.05;
    constexpr double kLearning = 0.2;  // of the difference, each frame it learns
    const double moved = yaw_ ? std::remainder(gameYaw - *yaw_, 2.0 * std::numbers::pi) : 0.0;
    const double turned = std::fabs(moved) <= SoftTurn::kJump ? moved : 0.0;
    yaw_ = gameYaw;
    if (std::fabs(mouseRight) >= kLearnCounts && std::fabs(mouseDown) <= std::fabs(mouseRight) * kSideways) {
        const double sample = std::fabs(turned) / std::fabs(mouseRight);
        if (sample > kLeast && sample < kMost) {
            perCount_ += (sample - perCount_) * kLearning;
        }
    }
}

double FootLook::turn(double counts, double stick, double seconds) const {
    constexpr double kStickSpeed = 2.0;    // radians a second, the stick all the way: 115 degrees
    constexpr double kStickDead = 0.15;    // of the stick's way: a stick at rest is not quite at 0
    constexpr double kLongestFrame = 0.1;  // seconds: a stall does not swing the view
    const double pushed = std::fabs(stick) > kStickDead ? stick : 0.0;
    return counts * perCount_ + pushed * kStickSpeed * std::clamp(seconds, 0.0, kLongestFrame);
}

}  // namespace dtvr::stereo
