// head_angles.h - where a head looks, as angles a person can read.
#pragma once
#include <algorithm>
#include <cmath>
#include <numbers>

namespace dtvr {

// Degrees. Yaw is positive to the left, pitch positive upwards, roll positive towards the left shoulder.
struct HeadAngles {
    double yaw = 0.0;
    double pitch = 0.0;
    double roll = 0.0;
};

// From a unit quaternion in OpenXR's axes (x right, y up, -z forward), turning head space into room space.
inline HeadAngles headAngles(double x, double y, double z, double w) {
    constexpr double kDegrees = 180.0 / std::numbers::pi;  // per radian
    return {
        .yaw = std::atan2(2.0 * (w * y + x * z), 1.0 - 2.0 * (x * x + y * y)) * kDegrees,
        .pitch = std::asin(std::clamp(2.0 * (w * x - y * z), -1.0, 1.0)) * kDegrees,
        .roll = std::atan2(2.0 * (w * z + x * y), 1.0 - 2.0 * (x * x + z * z)) * kDegrees,
    };
}

}  // namespace dtvr
