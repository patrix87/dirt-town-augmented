// eye_camera.cpp - from the game's camera and an eye of the headset to the camera and matrices of that eye.
#include "stereo/eye_camera.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <numbers>

namespace dtvr::stereo {
namespace {

Matrix4 projectionMatrix(const EyeView &eye, const DepthRange &depth) {
    const double width = eye.right - eye.left;
    const double height = eye.up - eye.down;
    const auto narrow = [](double value) {
        return static_cast<float>(value);
    };
    return {narrow(2.0 / width),
            0.0f,
            0.0f,
            0.0f,
            0.0f,
            narrow(2.0 / height),
            0.0f,
            0.0f,
            narrow((eye.right + eye.left) / width),
            narrow((eye.up + eye.down) / height),
            narrow(depth.scale),
            -1.0f,
            0.0f,
            0.0f,
            narrow(depth.offset),
            0.0f};
}

// The inverse of projectionMatrix, worked out by hand: exact, and no general inversion is needed.
Matrix4 inverseProjection(const EyeView &eye, const DepthRange &depth) {
    const auto narrow = [](double value) {
        return static_cast<float>(value);
    };
    return {narrow((eye.right - eye.left) * 0.5),
            0.0f,
            0.0f,
            0.0f,
            0.0f,
            narrow((eye.up - eye.down) * 0.5),
            0.0f,
            0.0f,
            0.0f,
            0.0f,
            0.0f,
            narrow(1.0 / depth.offset),
            narrow((eye.right + eye.left) * 0.5),
            narrow((eye.up + eye.down) * 0.5),
            -1.0f,
            narrow(depth.scale / depth.offset)};
}

// The vertical field of view, in degrees, with which the game's even view covers all of the eye's uneven one: the game
// leaves out what its camera does not see.
float cullingFov(const EyeView &eye, double aspect) {
    constexpr double kMargin = 1.05;
    constexpr double kDegrees = 180.0 / std::numbers::pi;  // per radian
    const double upright = std::max(std::fabs(eye.up), std::fabs(eye.down));
    const double sideways = std::max(std::fabs(eye.left), std::fabs(eye.right));
    return static_cast<float>(2.0 * std::atan(std::max(upright, sideways / aspect) * kMargin) * kDegrees);
}

}  // namespace

TrackingOrigin originAt(const EyeView &leftEye, const EyeView &rightEye) {
    const Vector3 ahead = rotate(leftEye.orientation, kForward) + rotate(rightEye.orientation, kForward);
    return {.position = (leftEye.position + rightEye.position) * 0.5, .heading = std::atan2(-ahead.x, -ahead.z)};
}

EyeCamera eyeCamera(const GameCamera &game, const TrackingOrigin &origin, const EyeView &eye, double aspect) {
    const Rotation worldFromRoom = turnOf(game) * aboutUp(-origin.heading);
    const Rotation worldFromEye = worldFromRoom * eye.orientation;
    const Vector3 offset = rotate(worldFromRoom, eye.position - origin.position);

    EyeCamera result{.camera = game, .view = eye, .worldFromEye = worldFromEye};
    GameCamera &camera = result.camera;
    camera.position[0] += offset.x;
    camera.position[1] += offset.y;
    camera.position[2] += offset.z;
    turnTo(camera, worldFromEye);
    camera.fovDegrees = cullingFov(eye, aspect);
    return result;
}

AimRay sightRay(const EyeCamera &dominant, const EyeCamera &other) {
    const Vector3 ahead = rotate(dominant.worldFromEye, kForward) + rotate(other.worldFromEye, kForward);
    const double length = std::sqrt(dot(ahead, ahead));
    // Two pictures that face opposite ways have no middle: no headset's do.
    constexpr double kLeastLength = 1e-6;
    return {.origin = placeOf(dominant.camera),
            .direction = length > kLeastLength ? ahead * (1.0 / length) : rotate(dominant.worldFromEye, kForward)};
}

double pictureScale(const GameCamera &game, const EyeView &eye) {
    constexpr double kRadians = std::numbers::pi / 180.0;  // per degree
    const double gameHeight = 2.0 * std::tan(game.fovDegrees * kRadians * 0.5);
    return std::min(gameHeight / (eye.up - eye.down), 1.0);
}

double outlineWidth(double gameWidth, double pictureScale, double share) {
    // The game looks for a marked thing (a grade stick, a picket) on a ring around each pixel, at 8 places, and draws
    // the outline where it finds it: 4 straight across at twice the width, 4 at the diagonals, at the width with the
    // mod's ring (outline_ring.h). On whole pixels every place lands on a pixel; between pixels, where the texture it
    // reads is filtered, a thin stick is missed, and gets lines beside it instead of an outline. At 1 pixel the pixels
    // next to any stick find it; at 2 or more, sticks thinner than that are missed by the pixels next to them again.
    // The game's own width is 1.3 pixels for every 1000 of the picture's height (2.91 for 2240), for its narrow view:
    // smaller by as much as things are smaller in the eye's wider one (0.35 on a Valve Index), then the player's share.
    // A share of 0 is no outline: with a width of 0 every place of the ring is the pixel itself, which finds nothing.
    constexpr double kLeast = 1.0;  // pixels; below that there would be no outlines
    return share > 0.0 ? std::max(std::round(gameWidth * pictureScale * share), kLeast) : 0.0;
}

ViewMatrices eyeMatrices(const EyeCamera &eye, const DepthRange &depth) {
    ViewMatrices matrices;
    matrices.view = rotationMatrix(inverse(eye.worldFromEye));
    matrices.viewProjection = multiply(projectionMatrix(eye.view, depth), matrices.view);
    matrices.inverse = multiply(rotationMatrix(eye.worldFromEye), inverseProjection(eye.view, depth));
    return matrices;
}

}  // namespace dtvr::stereo
