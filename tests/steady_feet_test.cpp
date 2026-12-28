// steady_feet_test.cpp - the place under the view going with the player's feet without the shaking of the ground.
#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <functional>
#include <vector>
#include "common/geometry.h"
#include "common/steady_feet.h"
#include "stereo/game_camera.h"
#include "stereo/walk_view.h"
#include "test.h"

using dtvr::SteadyFeet;
using dtvr::Vector3;

namespace {

constexpr std::array<double, 4> kRates{72.0, 90.0, 120.0, 144.0};  // frames a second
constexpr double kWalk = 1.5;                                      // metres a second
constexpr double kClose = 1e-3;                                    // metres
constexpr double kExact = 1e-9;                                    // metres
constexpr double kLittle = 0.12;                                   // of the ground's jolts, what is left in the view

constexpr double kTime = 0.25;  // seconds, the player's setting

// Feet followed over the player's time.
SteadyFeet steadyFeet(double time = kTime) {
    SteadyFeet steady;
    steady.setTime(time);
    return steady;
}

struct Step {
    Vector3 feet;
    Vector3 shown;
};

// Every frame of a way walked: where the feet are at each moment, metres by seconds.
std::vector<Step> walk(const std::function<Vector3(double)> &way, double rate, double seconds, double time = kTime) {
    SteadyFeet steady = steadyFeet(time);
    std::vector<Step> steps;
    const int frames = static_cast<int>(seconds * rate);
    for (int i = 0; i < frames; i++) {
        const Vector3 feet = way(i / rate);
        steps.push_back({.feet = feet, .shown = steady.update(feet, i > 0 ? 1.0 / rate : 0.0)});
    }
    return steps;
}

// The hardest jolt of one axis: the most the speed changes from one frame to the next, metres a second.
double jolt(const std::vector<Step> &steps, double rate, Vector3 Step::*place, double Vector3::*axis) {
    double most = 0.0;
    for (std::size_t i = 2; i < steps.size(); i++) {
        const auto placeAt = [&](std::size_t frame) {
            return steps.at(frame).*place.*axis;
        };
        most = std::max(most, std::fabs(placeAt(i) - 2.0 * placeAt(i - 1) + placeAt(i - 2)) * rate);
    }
    return most;
}

}  // namespace

TEST(a_kerb_becomes_a_rise_that_never_passes_it) {
    constexpr double kKerb = 0.2;  // metres
    constexpr double kAt = 0.5;    // seconds
    for (const double rate : kRates) {
        const auto way = [](double time) {
            return Vector3{kWalk * time, time < kAt ? 0.0 : kKerb, 0.0};
        };
        const std::vector<Step> steps = walk(way, rate, 2.0);
        double before = 0.0;
        for (const Step &step : steps) {
            CHECK(step.shown.y >= before - kExact && step.shown.y <= kKerb + kExact);  // it only rises
            before = step.shown.y;
        }
        CHECK_NEAR(steps.back().shown.y, kKerb, kClose);
        CHECK(jolt(steps, rate, &Step::shown, &Vector3::y) < kLittle * jolt(steps, rate, &Step::feet, &Vector3::y));
    }
}

TEST(rough_ground_does_not_shake_the_view) {
    constexpr double kBlock = 0.25;  // metres, along the way
    constexpr double kRough = 0.04;  // metres, up and down
    for (const double rate : kRates) {
        const auto way = [](double time) {
            const double along = kWalk * time;
            const bool high = static_cast<int>(along / kBlock) % 2 == 1;
            return Vector3{along, high ? kRough : 0.0, 0.0};
        };
        const std::vector<Step> steps = walk(way, rate, 4.0);
        CHECK(jolt(steps, rate, &Step::shown, &Vector3::y) < kLittle * jolt(steps, rate, &Step::feet, &Vector3::y));
        // It settles at the ground's middle height, within a few millimetres.
        constexpr double kFewMm = 0.008;
        for (std::size_t i = steps.size() / 2; i < steps.size(); i++) {
            CHECK_NEAR(steps.at(i).shown.y, kRough / 2.0, kFewMm);
        }
    }
}

TEST(a_climb_is_followed_and_steps_are_a_slope) {
    constexpr double kSpeed = 1.0;    // metres a second, up: a slope of 34 degrees at a walk
    constexpr double kStair = 0.2;    // metres
    constexpr double kTrails = 0.25;  // metres at most
    for (const double rate : kRates) {
        const auto slope = [](double time) {
            return Vector3{kWalk * time, kSpeed * time, 0.0};
        };
        const auto stairs = [](double time) {
            return Vector3{kWalk * time, kStair * std::floor(kSpeed * time / kStair), 0.0};
        };
        const std::vector<Step> steady = walk(slope, rate, 4.0);
        CHECK(steady.back().shown.y < steady.back().feet.y);
        CHECK(steady.back().shown.y > steady.back().feet.y - kTrails);
        const std::vector<Step> climbed = walk(stairs, rate, 4.0);
        CHECK(jolt(climbed, rate, &Step::shown, &Vector3::y) < kLittle * jolt(climbed, rate, &Step::feet, &Vector3::y));
        CHECK(climbed.back().shown.y > climbed.back().feet.y - kTrails - kStair);
    }
}

TEST(a_steady_walk_does_not_trail_and_a_stop_settles) {
    constexpr double kStop = 1.0;     // seconds
    constexpr double kSlight = 0.04;  // metres past the feet, for a moment
    for (const double rate : kRates) {
        const auto way = [](double time) {
            return Vector3{0.0, 0.0, -kWalk * (time < kStop ? time : kStop)};
        };
        const std::vector<Step> steps = walk(way, rate, 2.0);
        const std::size_t walking = static_cast<std::size_t>(rate * kStop) - 1;
        CHECK_NEAR(steps.at(walking).shown.z, steps.at(walking).feet.z, kClose);
        for (const Step &step : steps) {
            CHECK_NEAR(step.shown.z, step.feet.z, 2.0 * kSlight);
            CHECK(step.shown.z > -kWalk * kStop - kSlight);
        }
        CHECK_NEAR(steps.back().shown.z, steps.back().feet.z, kClose);
    }
}

TEST(steps_aside_are_evened_out) {
    constexpr double kUneven = 0.01;  // metres: every other frame long, then short
    constexpr double kLess = 0.6;     // of the feet's jolts
    for (const double rate : kRates) {
        const auto way = [rate](double time) {
            const int frame = static_cast<int>(std::lround(time * rate));
            return Vector3{kWalk * time + (frame % 2 == 0 ? kUneven : 0.0), 0.0, 0.0};
        };
        const std::vector<Step> steps = walk(way, rate, 2.0);
        CHECK(jolt(steps, rate, &Step::shown, &Vector3::x) < kLess * jolt(steps, rate, &Step::feet, &Vector3::x));
        CHECK_NEAR(steps.back().shown.x, steps.back().feet.x, kUneven);
    }
}

TEST(a_fall_keeps_the_view_near_and_lands_softly) {
    constexpr double kGravity = 9.81;  // metres a second squared
    constexpr double kHigh = 4.0;      // metres
    constexpr double kDip = 0.04;      // metres, as knees give after such a fall
    constexpr double kAbove = 0.7;     // metres, on the way down
    for (const double rate : kRates) {
        const auto way = [](double time) {
            return Vector3{0.0, std::max(kHigh - 0.5 * kGravity * time * time, 0.0), 0.0};
        };
        const std::vector<Step> steps = walk(way, rate, 3.0);
        for (const Step &step : steps) {
            CHECK(step.shown.y > step.feet.y - kDip);
            CHECK(step.shown.y < step.feet.y + kAbove);
        }
        CHECK_NEAR(steps.back().shown.y, 0.0, kClose);
    }
}

TEST(a_teleport_a_pause_and_a_slow_frame) {
    constexpr double kFrame = 1.0 / 90.0;
    constexpr double kSlow = 0.2;   // seconds, a hitch the view goes through
    constexpr double kPause = 5.0;  // seconds
    constexpr double kKerb = 0.3;   // metres
    constexpr Vector3 kFar{30.0, 4.0, -12.0};
    SteadyFeet steady = steadyFeet();
    CHECK(steady.update({}, kFrame).y == 0.0);
    CHECK(steady.update({0.0, kKerb, 0.0}, kFrame).y < kLittle * kKerb);
    const Vector3 there = steady.update(kFar, kFrame);
    CHECK(there.x == kFar.x && there.y == kFar.y && there.z == kFar.z);
    // A step under a metre in one frame is the ground's, and the eyes stay above it.
    constexpr double kStep = 1.1;
    CHECK(steady.update(kFar + Vector3{0.0, kStep, 0.0}, kFrame).y + dtvr::stereo::WalkView::kEyes.y >
          kFar.y + kStep + 0.5);
    CHECK_NEAR(steady.update(kFar, kPause).y, kFar.y, kExact);
    // The slow frame goes as far as the short ones in the same time.
    constexpr Vector3 kRaised{0.0, 0.01, 0.0};
    SteadyFeet slow = steadyFeet();
    SteadyFeet quick = steadyFeet();
    for (SteadyFeet *feet : {&slow, &quick}) {
        static_cast<void>(feet->update({}, 0.0));
        static_cast<void>(feet->update(kRaised, kFrame));
    }
    double shown = 0.0;
    constexpr int kParts = 20;
    for (int i = 0; i < kParts; i++) {
        shown = quick.update(kRaised, kSlow / kParts).y;
    }
    CHECK_NEAR(slow.update(kRaised, kSlow).y, shown, 1e-5);
    // The same moment twice: the view stays.
    const double still = slow.update(kRaised, kFrame).y;
    CHECK_NEAR(slow.update({0.0, 0.05, 0.0}, 0.0).y, still, kExact);
}

TEST(walk_view_steadies_the_eyes_and_keeps_the_figure) {
    constexpr double kFrame = 1.0 / 90.0;
    constexpr double kKerb = 0.2;
    const double eyes = dtvr::stereo::WalkView::kEyes.y;
    dtvr::stereo::WalkView view;
    view.setSmoothing(kTime, 0.0);
    const dtvr::stereo::GameCamera game{};
    const auto feetAt = [](double height) {
        return dtvr::Pose{.place = {0.0, height, 0.0}, .turn = {}};
    };
    CHECK_NEAR(view.camera(game, feetAt(0.0), 0.0, std::nullopt, kFrame).position[1], eyes, kExact);
    const double raised = view.camera(game, feetAt(kKerb), 0.0, std::nullopt, kFrame).position[1];
    CHECK(raised < eyes + kLittle * kKerb);
    CHECK(view.walker().value_or(dtvr::Pose{}).place.y == kKerb);  // what the figure left out and the next search go by
    // Into a machine and out again somewhere near: the eyes are at once where the feet are.
    static_cast<void>(view.camera(game, std::nullopt, 0.0, std::nullopt, kFrame));
    CHECK_NEAR(view.camera(game, feetAt(0.0), 0.0, std::nullopt, kFrame).position[1], eyes, kExact);
}

// At the heaviest too the view comes down over a fall and stops, without a swing under the feet and back.
TEST(the_heaviest_smoothing_does_not_swing) {
    constexpr double kGravity = 9.81;  // metres a second squared
    constexpr double kHigh = 4.0;      // metres
    constexpr double kDip = 0.02;      // metres
    constexpr double kHeaviest = 1.5;  // seconds
    for (const double rate : kRates) {
        const auto way = [](double time) {
            return Vector3{0.0, std::max(kHigh - 0.5 * kGravity * time * time, 0.0), 0.0};
        };
        for (const Step &step : walk(way, rate, 6.0, kHeaviest)) {
            CHECK(step.shown.y > step.feet.y - kDip);
        }
    }
}

// The key held, the eyes go down by half the walker's height in a fraction of a second, evenly, and up again.
TEST(the_walker_crouches_while_the_key_is_held) {
    using dtvr::stereo::WalkView;
    constexpr double kFrame = 1.0 / 90.0;
    constexpr int kHalfSecond = 45;     // frames
    constexpr double kNearly = 0.04;    // metres
    constexpr double kMostStep = 0.04;  // metres a frame
    WalkView view;
    const dtvr::Pose feet{};
    const auto height = [&] {
        return view.camera(dtvr::stereo::GameCamera{}, feet, 0.0, std::nullopt, kFrame).position[1];
    };
    double before = height();
    CHECK_NEAR(before, WalkView::kEyes.y, kExact);
    for (const bool down : {true, false}) {
        view.crouch(down);
        for (int i = 0; i < kHalfSecond; i++) {
            const double now = height();
            CHECK(down ? now <= before + kExact : now >= before - kExact);
            CHECK(std::fabs(now - before) < kMostStep);
            before = now;
        }
        CHECK_NEAR(before, WalkView::kEyes.y - (down ? WalkView::kCrouched : 0.0), kNearly);
    }
    // On the bike the key does nothing.
    view.crouch(true);
    CHECK_NEAR(view.ride({}, {}).position[1], WalkView::kRiderEyes[dtvr::PlayMode::vr].y, kExact);
}
