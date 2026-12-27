// eye_angles.h - how a headset's eyes are turned and how far they see, in degrees: for the log, so that a player's
// report tells an angled display (Pimax, Valve Index) from a flat one. Pure code, for the mod and the tests.
#pragma once
#include <algorithm>
#include <cmath>
#include <numbers>
#include "common/eye_view.h"
#include "common/geometry.h"

namespace dtvr {

struct EyeAngles {
    double turnRight = 0.0;  // where the eye's picture faces, from the head's straight ahead; negative: to the left
    double turnUp = 0.0;
    // To the edges of its picture, from where it faces; left and down are negative.
    double left = 0.0;
    double right = 0.0;
    double up = 0.0;
    double down = 0.0;
};

// head: the head's turn in the room, midway between the eyes'.
inline EyeAngles eyeAngles(const EyeView &eye, const Rotation &head) {
    constexpr double kDegrees = 180.0 / std::numbers::pi;  // per radian
    const Vector3 ahead = rotate(inverse(head), rotate(eye.orientation, kForward));
    return {.turnRight = std::atan2(ahead.x, -ahead.z) * kDegrees,
            .turnUp = std::asin(std::clamp(ahead.y, -1.0, 1.0)) * kDegrees,
            .left = std::atan(eye.left) * kDegrees,
            .right = std::atan(eye.right) * kDegrees,
            .up = std::atan(eye.up) * kDegrees,
            .down = std::atan(eye.down) * kDegrees};
}

// Between the ways the two eyes' pictures face, degrees; 0 for a headset whose displays are side by side in one plane.
inline double angleBetweenEyes(const EyeView &left, const EyeView &right) {
    constexpr double kDegrees = 180.0 / std::numbers::pi;
    const Vector3 one = rotate(left.orientation, kForward);
    const Vector3 other = rotate(right.orientation, kForward);
    const Vector3 across = cross(one, other);
    return std::atan2(std::sqrt(dot(across, across)), dot(one, other)) * kDegrees;  // exact for small angles too
}

}  // namespace dtvr
