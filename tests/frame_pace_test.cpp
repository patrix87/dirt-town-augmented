// frame_pace_test.cpp - the pace of the game's frames while the headset does not set it (src/common/frame_pace.h): the
// Frame Rate Limit's deadlines at a steady pace, after a late frame, at a change of the limit and without one; the
// performance view's budget on the desktop; and the setting in its file.
#include "test.h"
#include <cstdint>
#include <optional>
#include <string>
#include "common/frame_pace.h"
#include "common/live_settings.h"
#include "common/settings.h"

namespace {

using dtvr::FramePace;

constexpr std::int64_t kMillisecondNs = 1'000'000;
constexpr std::int64_t kStartNs = 7'000'000'000;  // any clock's origin
constexpr int kLimit = 60;                        // frames a second
constexpr std::int64_t kPeriodNs = 16'666'666;    // a frame at 60 a second
constexpr int kFrames = 100;
constexpr double kMsPerSecond = 1000.0;

}  // namespace

TEST(frame_period_is_a_second_shared_by_the_frames) {
    CHECK(dtvr::framePeriodNs(kLimit) == kPeriodNs);
    CHECK(dtvr::framePeriodNs(1) == 1'000'000'000);
    CHECK(dtvr::framePeriodNs(0) == 0);
    CHECK(dtvr::framePeriodNs(-5) == 0);
}

TEST(frames_that_end_early_wait_for_their_deadline_one_period_apart) {
    FramePace pace;
    CHECK(!pace.frameEnds(kStartNs, kPeriodNs));  // the first frame with a limit: anew from now
    std::int64_t now = kStartNs;
    for (int frame = 1; frame <= kFrames; frame++) {
        now += 3 * kMillisecondNs + frame % 4 * kMillisecondNs;  // each frame's work, 3 to 6 ms
        const std::optional<std::int64_t> deadline = pace.frameEnds(now, kPeriodNs);
        CHECK(deadline == kStartNs + frame * kPeriodNs);
        now = deadline.value_or(now);  // the wait
    }
}

TEST(a_frame_late_by_less_than_a_period_waits_not_and_the_next_one_keeps_the_pace) {
    FramePace pace;
    static_cast<void>(pace.frameEnds(kStartNs, kPeriodNs));
    // Late by 10 ms, less than a period: no wait, and the deadline after is the pace's, so the rate holds.
    const std::int64_t late = kStartNs + kPeriodNs + 10 * kMillisecondNs;
    CHECK(!pace.frameEnds(late, kPeriodNs));
    const std::int64_t quick = late + 2 * kMillisecondNs;
    CHECK(pace.frameEnds(quick, kPeriodNs) == kStartNs + 2 * kPeriodNs);
}

TEST(a_frame_late_by_more_than_a_period_starts_the_pace_anew_without_a_burst) {
    FramePace pace;
    static_cast<void>(pace.frameEnds(kStartNs, kPeriodNs));
    // A hitch of 100 ms: no wait, and the frames after it are a period apart from it, not quicker to catch up.
    const std::int64_t hitch = kStartNs + 100 * kMillisecondNs;
    CHECK(!pace.frameEnds(hitch, kPeriodNs));
    const std::int64_t next = hitch + kMillisecondNs;
    CHECK(pace.frameEnds(next, kPeriodNs) == hitch + kPeriodNs);
    CHECK(pace.frameEnds(hitch + kPeriodNs + kMillisecondNs, kPeriodNs) == hitch + 2 * kPeriodNs);
}

TEST(a_new_limit_paces_from_the_last_deadline_and_no_limit_waits_not) {
    FramePace pace;
    static_cast<void>(pace.frameEnds(kStartNs, kPeriodNs));
    const std::int64_t halfNs = dtvr::framePeriodNs(kLimit / 2);  // 30 a second
    CHECK(pace.frameEnds(kStartNs + kMillisecondNs, halfNs) == kStartNs + halfNs);
    // No limit: never a wait, and the pace forgotten; a limit again starts anew.
    const std::int64_t later = kStartNs + halfNs + kMillisecondNs;
    CHECK(!pace.frameEnds(later, 0));
    CHECK(!pace.frameEnds(later + kMillisecondNs, 0));
    CHECK(!pace.frameEnds(later + 2 * kMillisecondNs, kPeriodNs));
    CHECK(pace.frameEnds(later + 3 * kMillisecondNs, kPeriodNs) == later + 2 * kMillisecondNs + kPeriodNs);
}

TEST(the_desktop_budget_is_the_longer_of_a_refresh_and_a_frame_at_the_limit) {
    constexpr double kMonitorMs = kMsPerSecond / 144.0;
    CHECK(dtvr::desktopBudgetMs(kMonitorMs, 0) == kMonitorMs);
    CHECK(dtvr::desktopBudgetMs(kMonitorMs, kLimit) == kMsPerSecond / kLimit);
    CHECK(dtvr::desktopBudgetMs(kMonitorMs, 240) == kMonitorMs);
}

TEST(the_frame_rate_limit_survives_its_file_and_applies_at_once) {
    const dtvr::Settings defaults;
    CHECK(defaults.frameRateLimit == dtvr::kMonitorFrameRate);
    dtvr::Settings chosen;
    chosen.frameRateLimit = kLimit;
    const dtvr::Settings read = dtvr::parseSettings(dtvr::formatSettings(chosen));
    CHECK(read.frameRateLimit == kLimit);
    const dtvr::Settings running = dtvr::runningSettings(defaults, chosen);
    CHECK(running.frameRateLimit == kLimit);
    CHECK(dtvr::formatSettings(defaults).find("frame_rate_limit = monitor\n") != std::string::npos);
    CHECK(dtvr::parseSettings("frame_rate_limit = 72\nframe_rate_limit = monitor\n").frameRateLimit ==
          dtvr::kMonitorFrameRate);
    // No limit stays none, by either name, as every file of 1.0.0 has it.
    for (const char *const none : {"frame_rate_limit = 0\n", "frame_rate_limit = off\n"}) {
        const dtvr::Settings without = dtvr::parseSettings(none);
        CHECK(without.frameRateLimit == 0);
        CHECK(dtvr::formatSettings(without).find("frame_rate_limit = off\n") != std::string::npos);
    }
    // Out of bounds: held within them; not a number: the default.
    CHECK(dtvr::parseSettings("frame_rate_limit = 5\n").frameRateLimit == dtvr::kLeastFrameRateLimit);
    CHECK(dtvr::parseSettings("frame_rate_limit = 99999\n").frameRateLimit == dtvr::kMostFrameRateLimit);
    CHECK(dtvr::parseSettings("frame_rate_limit = fast\n").frameRateLimit == dtvr::kMonitorFrameRate);
    CHECK(dtvr::parseSettings("frame_rate_limit = 72\nframe_rate_limit = off\n").frameRateLimit == 0);
}

TEST(the_limit_is_the_monitors_rate_a_number_or_none) {
    constexpr int kMonitorHz = 144;
    CHECK(dtvr::mostFrames(dtvr::kMonitorFrameRate, kMonitorHz) == kMonitorHz);
    CHECK(dtvr::mostFrames(kLimit, kMonitorHz) == kLimit);
    CHECK(dtvr::mostFrames(0, kMonitorHz) == 0);
    // A rate that is not known, or the 1 Hz some drivers say then: no limit.
    CHECK(dtvr::mostFrames(dtvr::kMonitorFrameRate, 0) == 0);
    CHECK(dtvr::mostFrames(dtvr::kMonitorFrameRate, 1) == 0);
}
