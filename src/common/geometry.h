// geometry.h - vectors, rotations and 4x4 matrices. Right-handed axes: x right, y up, -z forward, as in OpenXR and in
// the game's world. Angles in radians.
#pragma once
#include <array>
#include <cmath>
#include <cstddef>

namespace dtvr {

struct Vector3 {
    double x = 0.0;
    double y = 0.0;
    double z = 0.0;
};

inline Vector3 operator+(const Vector3 &lhs, const Vector3 &rhs) {
    return {lhs.x + rhs.x, lhs.y + rhs.y, lhs.z + rhs.z};
}

inline Vector3 operator-(const Vector3 &lhs, const Vector3 &rhs) {
    return {lhs.x - rhs.x, lhs.y - rhs.y, lhs.z - rhs.z};
}

inline Vector3 operator*(const Vector3 &vector, double factor) {
    return {vector.x * factor, vector.y * factor, vector.z * factor};
}

inline double dot(const Vector3 &lhs, const Vector3 &rhs) {
    return lhs.x * rhs.x + lhs.y * rhs.y + lhs.z * rhs.z;
}

inline Vector3 cross(const Vector3 &lhs, const Vector3 &rhs) {
    return {lhs.y * rhs.z - lhs.z * rhs.y, lhs.z * rhs.x - lhs.x * rhs.z, lhs.x * rhs.y - lhs.y * rhs.x};
}

// A rotation, as a unit quaternion.
struct Rotation {
    double x = 0.0;
    double y = 0.0;
    double z = 0.0;
    double w = 1.0;
};

// First rhs, then lhs.
inline Rotation operator*(const Rotation &lhs, const Rotation &rhs) {
    return {lhs.w * rhs.x + lhs.x * rhs.w + lhs.y * rhs.z - lhs.z * rhs.y,
            lhs.w * rhs.y - lhs.x * rhs.z + lhs.y * rhs.w + lhs.z * rhs.x,
            lhs.w * rhs.z + lhs.x * rhs.y - lhs.y * rhs.x + lhs.z * rhs.w,
            lhs.w * rhs.w - lhs.x * rhs.x - lhs.y * rhs.y - lhs.z * rhs.z};
}

inline Rotation inverse(const Rotation &rotation) {
    return {-rotation.x, -rotation.y, -rotation.z, rotation.w};
}

inline Vector3 rotate(const Rotation &rotation, const Vector3 &vector) {
    const Vector3 axis{rotation.x, rotation.y, rotation.z};
    const Vector3 twice = cross(axis, vector) * 2.0;
    return vector + twice * rotation.w + cross(axis, twice);
}

// Positive to the left, seen from above.
inline Rotation aboutUp(double angle) {
    return {0.0, std::sin(angle * 0.5), 0.0, std::cos(angle * 0.5)};
}

// Positive upwards.
inline Rotation aboutRight(double angle) {
    return {std::sin(angle * 0.5), 0.0, 0.0, std::cos(angle * 0.5)};
}

// Positive to the left: the left side goes down.
inline Rotation aboutBack(double angle) {
    return {0.0, 0.0, std::sin(angle * 0.5), std::cos(angle * 0.5)};
}

// The middle of two rotations: their quaternions added, on the same side, and made whole again.
inline Rotation middleOf(const Rotation &one, const Rotation &other) {
    const double side = one.x * other.x + one.y * other.y + one.z * other.z + one.w * other.w < 0.0 ? -1.0 : 1.0;
    const Rotation sum{one.x + side * other.x, one.y + side * other.y, one.z + side * other.z, one.w + side * other.w};
    const double length = std::sqrt(sum.x * sum.x + sum.y * sum.y + sum.z * sum.z + sum.w * sum.w);
    constexpr double kLeastLength = 1e-9;  // two opposite rotations have no middle: no headset's eyes are
    if (length < kLeastLength) {
        return one;
    }
    return {sum.x / length, sum.y / length, sum.z / length, sum.w / length};
}

constexpr Vector3 kForward{0.0, 0.0, -1.0};

// The rotation that takes the axes to these three unit vectors, square to each other. The largest of its four parts
// comes from the diagonal and gives the others: worked out of the diagonal too, a part near 0 would be off by the root
// of the numbers' rounding, which is 0.06 degrees for the game's.
inline Rotation rotationToAxes(const Vector3 &right, const Vector3 &above, const Vector3 &back) {
    const double fourW = 1.0 + right.x + above.y + back.z;  // these are four times the square of each part
    const double fourX = 1.0 + right.x - above.y - back.z;
    const double fourY = 1.0 - right.x + above.y - back.z;
    const double fourZ = 1.0 - right.x - above.y + back.z;
    if (fourW >= fourX && fourW >= fourY && fourW >= fourZ) {
        const double twice = std::sqrt(fourW);
        const double share = 0.5 / twice;
        return {(above.z - back.y) * share, (back.x - right.z) * share, (right.y - above.x) * share, twice * 0.5};
    }
    if (fourX >= fourY && fourX >= fourZ) {
        const double twice = std::sqrt(fourX);
        const double share = 0.5 / twice;
        return {twice * 0.5, (right.y + above.x) * share, (back.x + right.z) * share, (above.z - back.y) * share};
    }
    if (fourY >= fourZ) {
        const double twice = std::sqrt(fourY);
        const double share = 0.5 / twice;
        return {(right.y + above.x) * share, twice * 0.5, (above.z + back.y) * share, (back.x - right.z) * share};
    }
    const double twice = std::sqrt(fourZ);
    const double share = 0.5 / twice;
    return {(back.x + right.z) * share, (above.z + back.y) * share, twice * 0.5, (right.y - above.x) * share};
}

// Where something is, and how it is turned.
struct Pose {
    Vector3 place;
    Rotation turn;
};

// Column by column, as the game keeps them: element (row, column) is at column * 4 + row.
using Matrix4 = std::array<float, 16>;

inline Matrix4 multiply(const Matrix4 &lhs, const Matrix4 &rhs) {
    constexpr std::size_t kSize = 4;
    Matrix4 product{};
    for (std::size_t column = 0; column < kSize; column++) {
        for (std::size_t row = 0; row < kSize; row++) {
            float sum = 0.0f;
            for (std::size_t k = 0; k < kSize; k++) {
                sum += lhs.at(k * kSize + row) * rhs.at(column * kSize + k);
            }
            product.at(column * kSize + row) = sum;
        }
    }
    return product;
}

inline Matrix4 rotationMatrix(const Rotation &rotation) {
    const Vector3 right = rotate(rotation, {1.0, 0.0, 0.0});
    const Vector3 above = rotate(rotation, {0.0, 1.0, 0.0});
    const Vector3 back = rotate(rotation, {0.0, 0.0, 1.0});
    const auto narrow = [](double value) {
        return static_cast<float>(value);
    };
    return {narrow(right.x),
            narrow(right.y),
            narrow(right.z),
            0.0f,
            narrow(above.x),
            narrow(above.y),
            narrow(above.z),
            0.0f,
            narrow(back.x),
            narrow(back.y),
            narrow(back.z),
            0.0f,
            0.0f,
            0.0f,
            0.0f,
            1.0f};
}

}  // namespace dtvr
