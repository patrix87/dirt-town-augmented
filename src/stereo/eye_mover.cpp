// eye_mover.cpp - an offset that moves slowly while a key is held.
#include "stereo/eye_mover.h"
#include <algorithm>
#include <limits>
#include <utility>

namespace dtvr::stereo {

EyeMover::Change EyeMover::move(Vector3 &offset, const bool *keys, double now) {
    constexpr double kSpeed = 0.10;     // metres per second; 0.15 was too fast to place it well
    constexpr double kFarthest = 0.6;   // metres, each way: still in the cab
    constexpr double kLongFrame = 0.1;  // seconds
    const double step = kSpeed * std::clamp(now - std::exchange(before_, now), 0.0, kLongFrame);
    constexpr double kHeld = 1.0;  // seconds; a press is for recentering
    if (!reset_.down(keys)) {
        resetFrom_.reset();
    } else if (!resetFrom_) {
        resetFrom_ = now;
    }
    if (resetFrom_ && now - *resetFrom_ >= kHeld) {
        resetFrom_ = std::numeric_limits<double>::infinity();  // once for each time it is held
        offset = {};
        moving_ = false;
        return Change::done;
    }
    const auto way = [keys](const Hotkey &more, const Hotkey &less) {
        return (more.down(keys) ? 1.0 : 0.0) - (less.down(keys) ? 1.0 : 0.0);
    };
    const Vector3 direction{way(right_, left_), way(up_, down_), way(back_, ahead_)};
    if (dot(direction, direction) == 0.0) {
        return std::exchange(moving_, false) ? Change::done : Change::none;
    }
    const Vector3 moved = offset + direction * step;
    offset = {std::clamp(moved.x, -kFarthest, kFarthest), std::clamp(moved.y, -kFarthest, kFarthest),
              std::clamp(moved.z, -kFarthest, kFarthest)};
    moving_ = true;
    return Change::moving;
}

void EyeMover::useKeys(const ModKeys &keys) {
    const auto hotkey = [&keys](KeyAction action) {
        return Hotkey(static_cast<SDL_Scancode>(keys.of(action)));
    };
    ahead_ = hotkey(KeyAction::eyesAhead);
    back_ = hotkey(KeyAction::eyesBack);
    left_ = hotkey(KeyAction::eyesLeft);
    right_ = hotkey(KeyAction::eyesRight);
    up_ = hotkey(KeyAction::eyesUp);
    down_ = hotkey(KeyAction::eyesDown);
    reset_ = hotkey(KeyAction::recenter);  // held for a second: the eyes back at their place
}

}  // namespace dtvr::stereo
