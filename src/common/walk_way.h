// walk_way.h - which way the walker goes when the player pushes forward: where the head looks.
// The game turns the two walk controls into a direction of the world with its camera's yaw; the mod turns the two
// controls by the head's turn from that camera first, so the direction is the head's, and the game's camera and what
// the mouse turns stay as they are.
#pragma once
#include <cmath>
#include <optional>
#include "common/aim_ray.h"
#include "common/geometry.h"

namespace dtvr {

// What the player pushes to walk, as the game reads it: 1 is all the way ahead, and all the way to the right, of the
// game's camera; no unit. A keyboard gives 1 on both for a diagonal, so the pair may be longer than 1.
struct WalkPush {
    float ahead = 0.0f;
    float right = 0.0f;
};

// How far the head is turned from the game's camera, seen from above: radians, positive to the right, between -pi and
// pi. sight: where the head looks, in the world's axes, of any length; cameraYaw: the game's camera's, radians,
// positive to the right, 0 along -z. Nothing when the head looks straight up or down, or a number is not one.
inline std::optional<double> headTurn(const Vector3 &sight, double cameraYaw) {
    if (!std::isfinite(cameraYaw)) {
        return std::nullopt;
    }
    return headingOf(rotate(aboutUp(cameraYaw), sight));
}

// The push that makes the game walk as if its camera were turned by turn (as headTurn()): the same push, seen from
// the camera. Its length stays. The game makes the walk's direction in the world as ahead times (sin yaw, -cos yaw)
// plus right times (cos yaw, sin yaw), in x and z, so this is that direction for yaw plus turn.
inline WalkPush turnedPush(const WalkPush &pushed, double turn) {
    const double sine = std::sin(turn);
    const double cosine = std::cos(turn);
    return {.ahead = static_cast<float>(pushed.ahead * cosine - pushed.right * sine),
            .right = static_cast<float>(pushed.ahead * sine + pushed.right * cosine)};
}

}  // namespace dtvr
