// eye_camera.cpp - from the game's camera and an eye of the headset to the camera and matrices of that eye.
#include "stereo/eye_camera.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <numbers>

namespace dtvr::stereo {
namespace {

constexpr double kMaxPitch = 1.55;  // radians; straight up or down the game's yaw means nothing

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

// The vertical field of view, in degrees, with which a camera without roll sees all of the eye's view: the game leaves
// out what its camera does not see.
float cullingFov(const EyeView &eye, const Rotation &cameraFromEye, double aspect) {
    constexpr double kMargin = 1.05;
    constexpr double kWidestDegrees = 170.0;
    constexpr double kDegrees = 180.0 / std::numbers::pi;  // per radian
    const double widest = std::tan(kWidestDegrees * 0.5 / kDegrees);
    double tangent = 0.0;
    for (const double side : {eye.left, eye.right}) {
        for (const double edge : {eye.up, eye.down}) {
            const Vector3 corner = rotate(cameraFromEye, {side, edge, -1.0});
            const double ahead = std::max(-corner.z, 1.0 / widest);
            tangent = std::max({tangent, std::fabs(corner.y) / ahead, std::fabs(corner.x) / ahead / aspect});
        }
    }
    return static_cast<float>(2.0 * std::atan(std::min(tangent * kMargin, widest)) * kDegrees);
}

}  // namespace

TrackingOrigin originAt(const EyeView &leftEye, const EyeView &rightEye) {
    const Vector3 ahead = rotate(leftEye.orientation, kForward) + rotate(rightEye.orientation, kForward);
    return {.position = (leftEye.position + rightEye.position) * 0.5, .heading = std::atan2(-ahead.x, -ahead.z)};
}

EyeCamera eyeCamera(const GameCamera &game, const TrackingOrigin &origin, const EyeView &eye, double aspect) {
    const Rotation worldFromGame = aboutUp(-static_cast<double>(game.yaw)) * aboutRight(game.pitch);
    const Rotation worldFromRoom = worldFromGame * aboutUp(-origin.heading);
    const Rotation worldFromEye = worldFromRoom * eye.orientation;
    const Vector3 offset = rotate(worldFromRoom, eye.position - origin.position);
    const Vector3 ahead = rotate(worldFromEye, kForward);

    EyeCamera result{.camera = game, .view = eye, .worldFromEye = worldFromEye};
    GameCamera &camera = result.camera;
    camera.position[0] += offset.x;
    camera.position[1] += offset.y;
    camera.position[2] += offset.z;
    camera.yaw = static_cast<float>(std::atan2(ahead.x, -ahead.z));
    camera.pitch = static_cast<float>(std::clamp(std::asin(std::clamp(ahead.y, -1.0, 1.0)), -kMaxPitch, kMaxPitch));
    const Rotation worldFromCamera = aboutUp(-static_cast<double>(camera.yaw)) * aboutRight(camera.pitch);
    camera.fovDegrees = cullingFov(eye, inverse(worldFromCamera) * worldFromEye, aspect);

    return result;
}

ViewMatrices eyeMatrices(const EyeCamera &eye, const DepthRange &depth) {
    ViewMatrices matrices;
    matrices.view = rotationMatrix(inverse(eye.worldFromEye));
    matrices.viewProjection = multiply(projectionMatrix(eye.view, depth), matrices.view);
    matrices.inverse = multiply(rotationMatrix(eye.worldFromEye), inverseProjection(eye.view, depth));
    return matrices;
}

}  // namespace dtvr::stereo
