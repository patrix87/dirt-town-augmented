// common_test.cpp - the pure helpers of src/common: log lines and SDL version numbers.
#include "test.h"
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
