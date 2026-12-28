// game_camera.cpp - recognising the game's camera and its view block, and replacing its matrices.
#include "stereo/game_camera.h"
#include <algorithm>
#include <cmath>
#include <numbers>

namespace dtvr::stereo {
namespace {

constexpr std::size_t kMatrixFloats = 16;
constexpr std::size_t kRowFloats = 4;  // shader constants are laid out in rows of four floats

// Places in the game's view block. Found by dirttown-vr-mod and our DirtTownVR fork.
constexpr std::size_t kInverseAt = 16;
constexpr std::size_t kViewAt = 48;

constexpr float kTolerance = 2e-3f;  // of a direction's components

bool near(float lhs, float rhs) {
    return std::fabs(lhs - rhs) <= kTolerance;
}

Matrix4 matrixAt(std::span<const float> block, std::size_t place) {
    Matrix4 matrix{};
    std::ranges::copy(block.subspan(place, kMatrixFloats), matrix.begin());
    return matrix;
}

// A rotation's columns and rows have length 1 and no translation.
bool isRotation(const Matrix4 &matrix) {
    for (std::size_t column = 0; column < kRowFloats - 1; column++) {
        const std::span<const float, kRowFloats> axis(&matrix.at(column * kRowFloats), kRowFloats);
        const float length = std::sqrt(axis[0] * axis[0] + axis[1] * axis[1] + axis[2] * axis[2]);
        if (!near(length, 1.0f) || !near(axis[3], 0.0f)) {
            return false;
        }
    }
    return near(matrix.back(), 1.0f);
}

}  // namespace

Vector3 placeOf(const GameCamera &camera) {
    return {camera.position[0], camera.position[1], camera.position[2]};
}

Pose poseOf(const GameCamera &camera) {
    return {.place = placeOf(camera), .turn = turnOf(camera)};
}

Rotation turnOf(const GameCamera &camera) {
    return aboutUp(-static_cast<double>(camera.yaw)) * aboutRight(camera.pitch) * aboutBack(camera.roll);
}

void turnTo(GameCamera &camera, const Rotation &worldFromCamera) {
    constexpr double kMaxPitch = 1.55;  // radians; straight up or down the game's yaw means nothing
    const Vector3 ahead = rotate(worldFromCamera, kForward);
    const double yaw = std::atan2(ahead.x, -ahead.z);
    const double pitch = std::clamp(std::asin(std::clamp(ahead.y, -1.0, 1.0)), -kMaxPitch, kMaxPitch);
    // How far the camera's right is above that of a level view.
    const Rotation level = aboutUp(-yaw) * aboutRight(pitch);
    const Vector3 right = rotate(worldFromCamera, {1.0, 0.0, 0.0});
    const double roll =
        std::atan2(dot(right, rotate(level, {0.0, 1.0, 0.0})), dot(right, rotate(level, {1.0, 0.0, 0.0})));
    camera.yaw = static_cast<float>(yaw);
    camera.pitch = static_cast<float>(pitch);
    camera.roll = static_cast<float>(roll);
}

bool plausible(const GameCamera &camera) {
    constexpr float kSteepest = std::numbers::pi_v<float> * 0.5f + 0.01f;
    constexpr float kWidestDegrees = 179.0f;
    constexpr float kFarthestNearM = 10.0f;
    constexpr double kWorldM = 1e6;
    const auto inWorld = [](double value) {
        return std::fabs(value) < kWorldM;
    };
    return inWorld(camera.position[0]) && inWorld(camera.position[1]) && inWorld(camera.position[2]) &&
           std::isfinite(camera.yaw) && std::fabs(camera.pitch) <= kSteepest && camera.fovDegrees > 1.0f &&
           camera.fovDegrees < kWidestDegrees && camera.nearM > 0.0f && camera.nearM < kFarthestNearM &&
           camera.farM > camera.nearM;
}

std::optional<ViewMatrices> readViewBlock(std::span<const float> block) {
    if (block.size() != kViewBlockFloats) {
        return std::nullopt;
    }
    const ViewMatrices matrices{
        .viewProjection = matrixAt(block, 0), .inverse = matrixAt(block, kInverseAt), .view = matrixAt(block, kViewAt)};
    if (!isRotation(matrices.view)) {
        return std::nullopt;
    }
    // The last row of a view-projection is the direction the camera looks in: minus the view's third row.
    for (std::size_t column = 0; column < kRowFloats - 1; column++) {
        if (!near(matrices.viewProjection.at(column * kRowFloats + 3), -matrices.view.at(column * kRowFloats + 2))) {
            return std::nullopt;
        }
    }
    return matrices;
}

bool withoutFxaa(std::span<const float> block, std::span<float> out, bool copied) {
    constexpr float kOn = 0.5f;  // the game's shader compares the switch with it
    if (block.size() != kViewBlockFloats || out.size() < block.size() || block[kFxaaSwitchAt] < kOn) {
        return false;
    }
    if (!copied) {
        std::ranges::copy(block, out.begin());
    }
    out[kFxaaSwitchAt] = 0.0f;
    return true;
}

bool countsShadowTexels(std::span<const float> block) {
    constexpr float kNear = 1e-7F;
    return block.size() == kViewBlockFloats && std::fabs(block[kShadowTexelAt] - kShadowTexel) < kNear;
}

bool forTwiceTheTexels(std::span<const float> block, std::span<float> out) {
    constexpr float kTimes = 2.0F;
    if (!countsShadowTexels(block) || out.size() < block.size()) {
        return false;
    }
    if (out.data() != block.data()) {
        std::ranges::copy(block, out.begin());
    }
    out[kShadowTexelAt] /= kTimes;
    out[kCloudTexelsAt] *= kTimes;
    return true;
}

bool isViewOf(const ViewMatrices &matrices, const GameCamera &camera) {
    const Vector3 ahead = rotate(aboutUp(-static_cast<double>(camera.yaw)) * aboutRight(camera.pitch), kForward);
    const auto back = [&matrices](std::size_t column) {
        return matrices.view.at(column * kRowFloats + 2);
    };
    return near(-back(0), static_cast<float>(ahead.x)) && near(-back(1), static_cast<float>(ahead.y)) &&
           near(-back(2), static_cast<float>(ahead.z));
}

DepthRange depthRange(const ViewMatrices &matrices) {
    // With the view's third row b (backwards), the third row of the product is scale * b plus the offset in its last
    // column, and the fourth is -b.
    const Matrix4 &product = matrices.viewProjection;
    double scale = 0.0;
    for (std::size_t column = 0; column < kRowFloats - 1; column++) {
        scale += static_cast<double>(product.at(column * kRowFloats + 2)) *
                 static_cast<double>(matrices.view.at(column * kRowFloats + 2));
    }
    return {.scale = scale, .offset = product.at((kRowFloats - 1) * kRowFloats + 2)};
}

ViewReplacement::ViewReplacement(const ViewMatrices &from, const ViewMatrices &with)
    : from_(from), with_(with), correction_(multiply(with.viewProjection, from.inverse)), depth_(depthRange(from)) {}

// Whether the matrix is the view-projection times an object's place and turn. Such a product keeps the relation between
// depth and distance that the projection has, whatever the object: third row + scale * fourth row = (0, 0, 0, offset).
bool ViewReplacement::isDerived(std::span<const float> matrix) const {
    constexpr double kRelative = 1e-3;
    constexpr double kRounding = 1e-6;  // of the game's floats
    const auto row = [matrix](std::size_t column, std::size_t place) {
        return static_cast<double>(matrix[column * kRowFloats + place]);
    };
    double direction = 0.0;  // how much the distance depends on the place: nothing in a matrix without perspective
    for (std::size_t column = 0; column < kRowFloats - 1; column++) {
        const double ahead = std::fabs(row(column, 3));
        direction += ahead;
        if (std::fabs(row(column, 2) + depth_.scale * row(column, 3)) > kRelative * depth_.offset * ahead + kRounding) {
            return false;
        }
    }
    const double offset = row(kRowFloats - 1, 2) + depth_.scale * row(kRowFloats - 1, 3);
    return direction > kRelative && std::fabs(offset - depth_.offset) <= kRelative * depth_.offset;
}

std::size_t ViewReplacement::apply(std::span<float> block, Picture picture) const {
    return apply(block, block, picture);
}

std::size_t ViewReplacement::apply(std::span<const float> block, std::span<float> out, Picture picture) const {
    // Read in block, written in out: the matrices replaced do not overlap the ones read after them (kViewAt is past a
    // matrix), so reading the game's block is the same as reading the copy.
    const auto holds = [block](std::size_t place, const Matrix4 &matrix) {
        return place + kMatrixFloats <= block.size() && std::ranges::equal(block.subspan(place, kMatrixFloats), matrix);
    };
    bool copied = out.data() == block.data();
    const auto put = [block, out, &copied](std::size_t place, const Matrix4 &matrix) {
        if (!copied) {
            std::ranges::copy(block, out.begin());
            copied = true;
        }
        std::ranges::copy(matrix, out.subspan(place).begin());
    };
    std::size_t replaced = 0;
    std::size_t place = 0;
    while (place + kMatrixFloats <= block.size()) {
        if (holds(place, from_.viewProjection)) {
            put(place, with_.viewProjection);
            // Only here: alone, a plain rotation could also belong to an object.
            if (holds(place + kViewAt, from_.view)) {
                put(place + kViewAt, with_.view);
            }
        } else if (holds(place, from_.inverse)) {
            put(place, with_.inverse);
        } else if (picture == Picture::camera && isDerived(block.subspan(place, kMatrixFloats))) {
            put(place, multiply(correction_, matrixAt(block, place)));
        } else {
            place += kRowFloats;
            continue;
        }
        replaced++;
        place += kMatrixFloats;
    }
    return replaced;
}

std::size_t ViewReplacement::applyForPixels(std::span<float> block, Picture picture) const {
    return applyForPixels(block, block, picture);
}

std::size_t ViewReplacement::applyForPixels(std::span<const float> block, std::span<float> out, Picture picture) const {
    const std::size_t replaced = apply(block, out, picture);
    if (replaced != 0 && block.size() == kViewBlockFloats) {
        std::ranges::copy(from_.viewProjection, out.begin());
    }
    return replaced;
}

}  // namespace dtvr::stereo
