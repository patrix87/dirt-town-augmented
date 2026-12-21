// eye_mover.cpp - an offset that moves slowly while a key is held.
#include "stereo/eye_mover.h"
#include <algorithm>
#include <limits>
#include <utility>

namespace dtvr::stereo {

EyeMover::Change EyeMover::move(Vector3 &offset, ActionsDown down, double now) {
    constexpr double kSpeed = 0.10;     // metres per second; 0.15 was too fast to place it well
    constexpr double kFarthest = 0.6;   // metres, each way: still in the cab
    constexpr double kLongFrame = 0.1;  // seconds
    const double step = kSpeed * std::clamp(now - std::exchange(before_, now), 0.0, kLongFrame);
    constexpr double kHeld = 1.0;          // seconds; a press is for recentering
    if (!down.has(KeyAction::recenter)) {  // held for a second: the eyes back at their place
        resetFrom_.reset();
    } else if (!resetFrom_) {
        resetFrom_ = now;
    }
    if (resetFrom_ && now - *resetFrom_ >= kHeld) {
        resetFrom_ = std::numeric_limits<double>::infinity();  // once for each time it is held
        offset = {};
        moving_ = false;
        return Change::reset;
    }
    const auto way = [down](KeyAction more, KeyAction less) {
        return (down.has(more) ? 1.0 : 0.0) - (down.has(less) ? 1.0 : 0.0);
    };
    const Vector3 direction{way(KeyAction::eyesRight, KeyAction::eyesLeft), way(KeyAction::eyesUp, KeyAction::eyesDown),
                            way(KeyAction::eyesBack, KeyAction::eyesAhead)};
    if (dot(direction, direction) == 0.0) {
        return std::exchange(moving_, false) ? Change::done : Change::none;
    }
    const Vector3 moved = offset + direction * step;
    offset = {std::clamp(moved.x, -kFarthest, kFarthest), std::clamp(moved.y, -kFarthest, kFarthest),
              std::clamp(moved.z, -kFarthest, kFarthest)};
    moving_ = true;
    return Change::moving;
}

}  // namespace dtvr::stereo
