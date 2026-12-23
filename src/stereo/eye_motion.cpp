// eye_motion.cpp - the shift of each frame and the matrix of a pixel's motion, worked out in doubles: the motion is a
// small difference of two places.
#include "stereo/eye_motion.h"
#include <algorithm>
#include <array>
#include <cmath>

namespace dtvr::stereo {
namespace {

constexpr std::size_t kSize = 4;

// Column by column, as Matrix4.
using Matrix = std::array<double, kSize * kSize>;

Matrix multiply(const Matrix &lhs, const Matrix &rhs) {
    Matrix product{};
    for (std::size_t column = 0; column < kSize; column++) {
        for (std::size_t row = 0; row < kSize; row++) {
            double sum = 0.0;
            for (std::size_t k = 0; k < kSize; k++) {
                sum += lhs.at(k * kSize + row) * rhs.at(column * kSize + k);
            }
            product.at(column * kSize + row) = sum;
        }
    }
    return product;
}

// A turn, then a move.
Matrix moveMatrix(const Rotation &turn, const Vector3 &move) {
    const Vector3 right = rotate(turn, {1.0, 0.0, 0.0});
    const Vector3 above = rotate(turn, {0.0, 1.0, 0.0});
    const Vector3 back = rotate(turn, {0.0, 0.0, 1.0});
    return {right.x, right.y, right.z, 0.0, above.x, above.y, above.z, 0.0,
            back.x,  back.y,  back.z,  0.0, move.x,  move.y,  move.z,  1.0};
}

// From a place before the eye to its picture, as src/stereo/eye_camera.cpp makes it for the game's shaders.
Matrix projection(const EyeFrame &eye) {
    const double width = eye.view.right - eye.view.left;
    const double height = eye.view.up - eye.view.down;
    return {2.0 / width,
            0.0,
            0.0,
            0.0,
            0.0,
            2.0 / height,
            0.0,
            0.0,
            (eye.view.right + eye.view.left) / width,
            (eye.view.up + eye.view.down) / height,
            eye.depth.scale,
            -1.0,
            0.0,
            0.0,
            eye.depth.offset,
            0.0};
}

// And back: from a place in the picture and its depth to the place before the eye.
Matrix inverseProjection(const EyeFrame &eye) {
    return {(eye.view.right - eye.view.left) * 0.5,
            0.0,
            0.0,
            0.0,
            0.0,
            (eye.view.up - eye.view.down) * 0.5,
            0.0,
            0.0,
            0.0,
            0.0,
            0.0,
            1.0 / eye.depth.offset,
            (eye.view.right + eye.view.left) * 0.5,
            (eye.view.up + eye.view.down) * 0.5,
            -1.0,
            eye.depth.scale / eye.depth.offset};
}

// The whole way: out of this frame's picture to a place from this frame's eye, in the world's axes; from there to the
// same point's place from the last frame's eye, by `turn` and then `move`; and into that eye's picture.
Matrix4 throughWorld(const EyeFrame &now, const EyeFrame &then, const Rotation &turn, const Vector3 &move) {
    const Matrix fromPicture = multiply(moveMatrix(now.worldFromEye, {}), inverseProjection(now));
    const Matrix intoPicture = multiply(projection(then), moveMatrix(inverse(then.worldFromEye), {}));
    const Matrix all = multiply(intoPicture, multiply(moveMatrix(turn, move), fromPicture));
    Matrix4 narrow{};
    for (std::size_t i = 0; i < all.size(); i++) {
        narrow.at(i) = static_cast<float>(all.at(i));
    }
    return narrow;
}

// The Halton sequence: the digits of the index in this base, mirrored behind the point. From 0 to 1.
double halton(std::uint64_t index, std::uint64_t base) {
    double value = 0.0;
    double share = 1.0;
    while (index != 0) {
        share /= static_cast<double>(base);
        value += share * static_cast<double>(index % base);
        index /= base;
    }
    return value;
}

}  // namespace

PixelShift shiftOf(std::uint64_t frame, std::size_t count) {
    constexpr double kMiddle = 0.5;
    const std::uint64_t index =
        frame % std::max<std::uint64_t>(count, 1) + 1;  // the sequence's first value, at 0, is a corner of the pixel
    return {.x = halton(index, 2) - kMiddle, .y = halton(index, 3) - kMiddle};
}

EyeView shifted(const EyeView &eye, const PixelShift &shift, std::uint32_t width, std::uint32_t height) {
    if (width == 0 || height == 0) {
        return eye;
    }
    // What is seen moves to the right when the view's edges move to the left, and down when they move up.
    const double aside = shift.x * (eye.right - eye.left) / width;
    const double upwards = shift.y * (eye.up - eye.down) / height;
    EyeView moved = eye;
    moved.left -= aside;
    moved.right -= aside;
    moved.up += upwards;
    moved.down += upwards;
    return moved;
}

ViewMatrices shiftedMatrices(const ViewMatrices &matrices, const PixelShift &shift, std::uint32_t width,
                             std::uint32_t height) {
    if (width == 0 || height == 0) {
        return matrices;
    }
    constexpr std::size_t kSide = 4;
    constexpr std::size_t kWColumn = 3;  // clip space's w, in a column-major matrix
    const auto across = static_cast<float>(2.0 * shift.x / width);
    const auto down = static_cast<float>(-2.0 * shift.y / height);
    Matrix4 move{};
    Matrix4 back{};
    for (std::size_t i = 0; i < kSide; i++) {
        move.at(i * kSide + i) = 1.0f;
        back.at(i * kSide + i) = 1.0f;
    }
    move.at(kWColumn * kSide) = across;
    move.at(kWColumn * kSide + 1) = down;
    back.at(kWColumn * kSide) = -across;
    back.at(kWColumn * kSide + 1) = -down;
    ViewMatrices result = matrices;
    result.viewProjection = dtvr::multiply(move, matrices.viewProjection);
    result.inverse = dtvr::multiply(matrices.inverse, back);
    return result;
}

Matrix4 motionMatrix(const EyeFrame &now, const EyeFrame &then) {
    return throughWorld(now, then, {}, now.place - then.place);
}

Matrix4 motionMatrix(const EyeFrame &now, const EyeFrame &then, const Pose &carriedNow, const Pose &carriedThen) {
    // A point keeps its place on what carries it: from this frame's eye to that place, and from there to the last
    // frame's eye.
    const Rotation turn = carriedThen.turn * inverse(carriedNow.turn);
    const Vector3 move = rotate(turn, now.place - carriedNow.place) + (carriedThen.place - then.place);
    return throughWorld(now, then, turn, move);
}

double depthAt(const DepthRange &depth, double metres) {
    return depth.offset / metres - depth.scale;
}

bool isCut(const EyeFrame &now, const EyeFrame &then) {
    // A machine at 150 km/h moves 0.6 m in a frame of a headset at 72 Hz; getting into a cab, a new site or a place
    // the player is put back to are further than that.
    constexpr double kFarM = 3.0;
    const Vector3 moved = now.place - then.place;
    // A head turns by a few degrees in a frame, the mouse by more: over a quarter turn, little of the last picture is
    // still in view.
    const double sameWay = dot(rotate(now.worldFromEye, kForward), rotate(then.worldFromEye, kForward));
    return dot(moved, moved) > kFarM * kFarM || sameWay < 0.0;
}

}  // namespace dtvr::stereo
