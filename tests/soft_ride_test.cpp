// soft_ride_test.cpp - a vehicle's turning, tilt and bounce softened for who sits in it, and the cab's looking around.
#include <algorithm>
#include <array>
#include <cmath>
#include <numbers>
#include "common/soft_ride.h"
#include "test.h"

using dtvr::RideMotion;
using dtvr::RideTimes;
using dtvr::SoftRide;

namespace {

constexpr std::array<double, 4> kRates{72.0, 90.0, 120.0, 144.0};  // frames a second
constexpr double kDegree = std::numbers::pi / 180.0;
constexpr double kTime = 0.2;  // seconds
constexpr RideTimes kAll{.height = kTime, .heading = kTime, .pitch = kTime, .roll = kTime};

}  // namespace

// A dozer that turns at a steady speed: the view trails it by its time, as it trails the player's own turning.
TEST(a_machines_turn_is_trailed_by_its_time) {
    constexpr double kSpeed = 30.0 * kDegree;  // radians a second
    constexpr double kLittle = 1e-3;
    constexpr double kLong = 3.0;  // seconds
    for (const double rate : kRates) {
        SoftRide ride;
        double behind = 0.0;
        for (int i = 0; i < static_cast<int>(kLong * rate); i++) {
            const RideMotion machine{.heading = kSpeed * i / rate};
            behind = machine.heading - ride.update(machine, 1.0 / rate, kAll).heading;
        }
        CHECK_NEAR(behind / (kSpeed * kTime), 1.0, kLittle);
    }
}

// Rough ground: the tilt and the height shake much less, and the eyes stay near their place in the cab.
TEST(a_machines_shaking_is_softened_and_the_eyes_stay_in_the_cab) {
    constexpr double kLong = 3.0;      // seconds
    constexpr double kSettled = 2.0;   // from then on it is looked at
    constexpr double kShake = 0.04;    // metres and radians
    constexpr double kShakes = 4.0;    // a second
    constexpr double kLeft = 0.35;     // of the shaking, at most
    constexpr double kClimbing = 2.0;  // metres a second
    for (const double rate : kRates) {
        SoftRide ride;
        double tilted = 0.0;
        double bounced = 0.0;
        for (int i = 0; i < static_cast<int>(kLong * rate); i++) {
            const double time = i / rate;
            const double shake = kShake * std::sin(2.0 * std::numbers::pi * kShakes * time);
            const RideMotion machine{.height = kClimbing * time + shake, .pitch = shake, .roll = -shake};
            const RideMotion shown = ride.update(machine, 1.0 / rate, kAll);
            CHECK(std::fabs(shown.height - machine.height) < SoftRide::kMostOff);
            if (time > kSettled) {
                tilted = std::max({tilted, std::fabs(shown.pitch), std::fabs(shown.roll)});
                bounced = std::max(bounced, std::fabs(shown.height - kClimbing * time));
            }
        }
        CHECK(tilted < kLeft * kShake);
        CHECK(bounced < kShake);  // the climb is not trailed, and the shake is less
    }
}

TEST(a_drop_never_takes_the_eyes_out_of_the_cab) {
    constexpr double kFrame = 1.0 / 90.0;
    constexpr double kDrop = 1.0;  // metres, in one frame
    constexpr int kFrames = 200;
    SoftRide ride;
    static_cast<void>(ride.update({.height = kDrop}, kFrame, kAll));
    double off = 0.0;
    for (int i = 0; i < kFrames; i++) {
        off = ride.update({}, kFrame, kAll).height;
        CHECK(std::fabs(off) < SoftRide::kMostOff);
    }
    CHECK_NEAR(off, 0.0, 1e-3);
}

TEST(without_damping_the_ride_is_the_machines) {
    constexpr double kFrame = 1.0 / 90.0;
    SoftRide ride;
    static_cast<void>(ride.update({}, kFrame, {}));
    const RideMotion machine{.height = 0.3, .heading = 0.1, .pitch = -0.1, .roll = 0.2};
    const RideMotion shown = ride.update(machine, kFrame, {});
    CHECK(shown.height == machine.height && shown.heading == machine.heading);
    CHECK(shown.pitch == machine.pitch && shown.roll == machine.roll);
}
