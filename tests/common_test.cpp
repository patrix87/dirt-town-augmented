// common_test.cpp - the pure helpers of src/common: head angles, log lines, SDL version numbers.
#include "test.h"
#include "common/head_angles.h"
#include "common/log_line.h"
#include "common/sdl_version.h"

TEST(log_line_has_aligned_seconds) {
    constexpr double kAnHourIn = 3723.4567;
    CHECK(dtvr::logLine(0.0, "loaded") == "[    0.000] loaded");
    CHECK(dtvr::logLine(kAnHourIn, "an hour in") == "[ 3723.457] an hour in");
}

TEST(sdl_version_from_packed_number) {
    CHECK(dtvr::sdlVersionText(3004022) == "3.4.22");
    CHECK(dtvr::sdlVersionText(3010000) == "3.10.0");
}

TEST(head_angles_from_quaternions) {
    constexpr double kHalfTurnSine = 0.70710678;  // sin and cos of 45 degrees: a turn of 90 degrees
    constexpr double kTolerance = 0.01;
    CHECK_NEAR(dtvr::headAngles(0.0, 0.0, 0.0, 1.0).yaw, 0.0, kTolerance);
    CHECK_NEAR(dtvr::headAngles(0.0, kHalfTurnSine, 0.0, kHalfTurnSine).yaw, 90.0, kTolerance);    // to the left
    CHECK_NEAR(dtvr::headAngles(kHalfTurnSine, 0.0, 0.0, kHalfTurnSine).pitch, 90.0, kTolerance);  // up
    CHECK_NEAR(dtvr::headAngles(0.0, 0.0, kHalfTurnSine, kHalfTurnSine).roll, 90.0, kTolerance);   // left shoulder
}
