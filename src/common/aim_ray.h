// aim_ray.h - the ray the game's tools on foot aim along, and the player's line of sight in its place.
// The game aims from its camera, along it; the mod sees the player's sight when it draws a frame, and the game aims
// before the next one, when its camera may have moved and turned. So the sight is kept as that camera saw it, and put
// back into the world from where the camera is when the game aims.
#pragma once
#include <cmath>
#include <numbers>
#include <optional>
#include "common/geometry.h"

namespace dtvr {

// In the world's axes, metres. The direction has length 1.
struct AimRay {
    Vector3 origin;
    Vector3 direction;
};

// Where a direction of the world points, seen from above, as the game's camera has its yaw: radians, positive to the
// right, 0 along -z. Nothing for one that is straight up or down, or not a number.
inline std::optional<double> headingOf(const Vector3 &direction) {
    constexpr double kLeastLevel = 1e-3;  // of a length of 1: steeper than 89.9 degrees
    const double level = std::hypot(direction.x, direction.z);
    if (!std::isfinite(level) || !std::isfinite(direction.y) || level < kLeastLevel) {
        return std::nullopt;
    }
    return std::atan2(direction.x, -direction.z);
}

// A ray of the world as a camera sees it: from the camera's place, in axes turned with its heading and level, so x is
// to the camera's right, y up and -z where it looks, seen from above. Metres; heading as headingOf().
inline AimRay seenFrom(const Vector3 &camera, double heading, const AimRay &world) {
    const Rotation cameraFromWorld = aboutUp(heading);
    return {.origin = rotate(cameraFromWorld, world.origin - camera),
            .direction = rotate(cameraFromWorld, world.direction)};
}

// The other way round: a ray as a camera sees it, in the world.
inline AimRay inWorld(const Vector3 &camera, double heading, const AimRay &seen) {
    const Rotation worldFromCamera = aboutUp(-heading);
    return {.origin = camera + rotate(worldFromCamera, seen.origin),
            .direction = rotate(worldFromCamera, seen.direction)};
}

// The ray to aim along in the place of the game's own: the player's sight, as the game's camera saw it (seenFrom),
// from where that camera is and looks now, which is the game's own ray. Nothing when the game's ray is straight up or
// down or not a number, or the sight is not one: the game then keeps its own.
inline std::optional<AimRay> sightNow(const AimRay &game, const AimRay &seen) {
    constexpr double kUnitTolerance = 1e-3;
    const std::optional<double> heading = headingOf(game.direction);
    const double length = std::sqrt(dot(seen.direction, seen.direction));
    const bool isPlace = std::isfinite(game.origin.x) && std::isfinite(game.origin.y) && std::isfinite(game.origin.z) &&
                         std::isfinite(seen.origin.x) && std::isfinite(seen.origin.y) && std::isfinite(seen.origin.z);
    if (!heading || !isPlace || !std::isfinite(length) || std::fabs(length - 1.0) > kUnitTolerance) {
        return std::nullopt;
    }
    return inWorld(game.origin, *heading, seen);
}

// Whether two rays aim so far apart that the player could see it: their origins more than 2 mm, or their directions,
// of length 1, more than 0.05 degrees, 2.6 mm at 3 m. A tenth of the spot that shows the aim, whose radius is 21 mm.
inline bool apart(const AimRay &one, const AimRay &other) {
    constexpr double kApartM = 0.002;
    constexpr double kApartRadians = 0.05 * std::numbers::pi / 180.0;
    const Vector3 between = one.origin - other.origin;
    const Vector3 turned = one.direction - other.direction;  // as long as the angle, for one this small
    return dot(between, between) > kApartM * kApartM || dot(turned, turned) > kApartRadians * kApartRadians;
}

}  // namespace dtvr
