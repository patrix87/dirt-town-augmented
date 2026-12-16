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

constexpr Vector3 kForward{0.0, 0.0, -1.0};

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
