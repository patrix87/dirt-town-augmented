// eye_camera.cpp - from the game's camera and an eye of the headset to the camera and matrices of that eye.
#include "stereo/eye_camera.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <limits>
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

constexpr double kMargin = 1.05;          // a camera sees more than the picture made of it by this
constexpr double kWidestDegrees = 170.0;  // upright: the widest view the game can draw

// The vertical field of view, in degrees, with which the game's even view covers all of the eye's uneven one: the game
// leaves out what its camera does not see.
float cullingFov(const EyeView &eye, double aspect) {
    constexpr double kDegrees = 180.0 / std::numbers::pi;  // per radian
    const double upright = std::max(std::fabs(eye.up), std::fabs(eye.down));
    const double sideways = std::max(std::fabs(eye.left), std::fabs(eye.right));
    return static_cast<float>(2.0 * std::atan(std::max(upright, sideways / aspect) * kMargin) * kDegrees);
}

// A place moved by an offset, in front of a matrix: the translation's own matrix, by columns.
Matrix4 translation(const Vector3 &offset) {
    return {1.0f,
            0.0f,
            0.0f,
            0.0f,
            0.0f,
            1.0f,
            0.0f,
            0.0f,
            0.0f,
            0.0f,
            1.0f,
            0.0f,
            static_cast<float>(offset.x),
            static_cast<float>(offset.y),
            static_cast<float>(offset.z),
            1.0f};
}

// How far a camera must see to each side and upwards, as tangents, for every corner of an eye's picture, from the
// camera's axes (the eye's ways turned into them). Ways at or behind the camera's side cannot be seen: infinity.
struct Reach {
    double across = 0.0;
    double upright = 0.0;
};

Reach reachOf(const EyeCamera &eye, const Rotation &cameraFromWorld) {
    Reach reach;
    for (const double side : {eye.view.left, eye.view.right}) {
        for (const double height : {eye.view.down, eye.view.up}) {
            const Vector3 way = rotate(cameraFromWorld, rotate(eye.worldFromEye, {side, height, -1.0}));
            if (way.z >= 0.0) {
                return {.across = std::numeric_limits<double>::infinity(),
                        .upright = std::numeric_limits<double>::infinity()};
            }
            reach.across = std::max(reach.across, std::fabs(way.x / way.z));
            reach.upright = std::max(reach.upright, std::fabs(way.y / way.z));
        }
    }
    return reach;
}

}  // namespace

Vector3 eyePlace(const EyeCamera &eye) {
    return placeOf(eye.camera) + eye.drawnFrom;
}

GameCamera headCamera(const EyeCamera &left, const EyeCamera &right) {
    const Vector3 middle = (eyePlace(left) + eyePlace(right)) * 0.5;
    GameCamera head = left.camera;
    head.position = {middle.x, middle.y, middle.z, 0.0};
    turnTo(head, middleOf(left.worldFromEye, right.worldFromEye));
    return head;
}

EyePair pairCamera(const EyeCamera &left, const EyeCamera &right, double aspect) {
    constexpr double kDegrees = 180.0 / std::numbers::pi;  // per radian
    EyePair pair{.camera = headCamera(left, right), .eyes = {left, right}};
    const Vector3 middle = placeOf(pair.camera);
    // The camera's turn as the game makes it, its pitch held short of straight up or down.
    const Rotation cameraFromWorld = inverse(turnOf(pair.camera));
    const Reach leftReach = reachOf(left, cameraFromWorld);
    const Reach rightReach = reachOf(right, cameraFromWorld);
    const double widest = std::tan(kWidestDegrees * 0.5 / kDegrees);
    const double needed =
        std::max({leftReach.upright, rightReach.upright, leftReach.across / aspect, rightReach.across / aspect}) *
        kMargin;
    pair.covers = needed <= widest;
    const double upright = std::min(needed, widest);
    const double across = upright * aspect;
    // Each eye inside the camera's view: behind it by as much as its place to the side and up needs.
    for (const EyeCamera *eye : {&left, &right}) {
        const Vector3 offset = rotate(cameraFromWorld, eyePlace(*eye) - middle);
        pair.pulledBackM = std::max(pair.pulledBackM,
                                    offset.z + std::max(std::fabs(offset.x) / across, std::fabs(offset.y) / upright));
    }
    const Vector3 place = middle + rotate(turnOf(pair.camera), {0.0, 0.0, pair.pulledBackM});
    pair.camera.position = {place.x, place.y, place.z, 0.0};
    pair.camera.fovDegrees = static_cast<float>(2.0 * std::atan(upright) * kDegrees);
    for (EyeCamera &eye : pair.eyes) {
        eye.drawnFrom = eyePlace(eye) - place;
        eye.camera = pair.camera;
    }
    return pair;
}

bool oneCameraCovers(const EyeView &leftEye, const EyeView &rightEye, double aspect) {
    // From a level head that looks ahead: the turn the renderer's camera can have is held short of straight up and
    // down, where the pair's camera needs more for a moment.
    const Rotation levelled = inverse(middleOf(leftEye.orientation, rightEye.orientation));
    const TrackingOrigin origin{.position = (leftEye.position + rightEye.position) * 0.5, .heading = 0.0};
    const auto level = [&](EyeView eye) {
        eye.position = origin.position + rotate(levelled, eye.position - origin.position);
        eye.orientation = levelled * eye.orientation;
        return eyeCamera(GameCamera{}, origin, eye, aspect);
    };
    return pairCamera(level(leftEye), level(rightEye), aspect).covers;
}

TrackingOrigin originAt(const EyeView &leftEye, const EyeView &rightEye) {
    const Vector3 ahead = rotate(leftEye.orientation, kForward) + rotate(rightEye.orientation, kForward);
    return {.position = (leftEye.position + rightEye.position) * 0.5, .heading = std::atan2(-ahead.x, -ahead.z)};
}

EyeCamera eyeCamera(const GameCamera &game, const TrackingOrigin &origin, const EyeView &eye, double aspect) {
    const Rotation worldFromRoom = turnOf(game) * aboutUp(-origin.heading);
    const Rotation worldFromEye = worldFromRoom * eye.orientation;
    const Vector3 offset = rotate(worldFromRoom, eye.position - origin.position);

    EyeCamera result{.camera = game, .view = eye, .worldFromEye = worldFromEye, .drawnFrom = {}};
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

EyeCamera flatEye(const GameCamera &camera, double aspect) {
    constexpr double kRadians = std::numbers::pi / 180.0;  // per degree
    const double upward = std::tan(static_cast<double>(camera.fovDegrees) * kRadians * 0.5);
    const double across = upward * aspect;
    return {
        .camera = camera,
        .view = {.position = {}, .orientation = {}, .left = -across, .right = across, .up = upward, .down = -upward},
        .worldFromEye = turnOf(camera),
        .drawnFrom = {}};
}

EyeView headView(const EyeView &leftEye, const EyeView &rightEye, double fovDegrees, const PictureShapes &shapes) {
    constexpr double kHalfRadians = std::numbers::pi / 360.0;  // of half an angle, per degree of the whole
    const double wanted = std::tan(fovDegrees * kHalfRadians);
    const double most = std::tan(kWidestDegrees * kHalfRadians) / kMargin;
    const double upward = std::min(wanted, most / std::max(shapes.shape / shapes.aspect, 1.0));
    const double across = upward * shapes.shape;
    return {.position = (leftEye.position + rightEye.position) * 0.5,
            .orientation = middleOf(leftEye.orientation, rightEye.orientation),
            .left = -across,
            .right = across,
            .up = upward,
            .down = -upward};
}

AimRay cameraRay(const GameCamera &camera) {
    return {.origin = placeOf(camera), .direction = rotate(turnOf(camera), kForward)};
}

double pictureScale(const GameCamera &game, const EyeView &eye) {
    constexpr double kRadians = std::numbers::pi / 180.0;  // per degree
    const double gameHeight = 2.0 * std::tan(game.fovDegrees * kRadians * 0.5);
    return std::min(gameHeight / (eye.up - eye.down), 1.0);
}

ViewMatrices eyeMatrices(const EyeCamera &eye, const DepthRange &depth) {
    ViewMatrices matrices;
    matrices.view = multiply(rotationMatrix(inverse(eye.worldFromEye)), translation(eye.drawnFrom * -1.0));
    matrices.viewProjection = multiply(projectionMatrix(eye.view, depth), matrices.view);
    matrices.inverse = multiply(translation(eye.drawnFrom),
                                multiply(rotationMatrix(eye.worldFromEye), inverseProjection(eye.view, depth)));
    return matrices;
}

}  // namespace dtvr::stereo
