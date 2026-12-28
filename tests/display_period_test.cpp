// display_period_test.cpp - how often the headset wants a frame (src/common/display_period.h): the period its software
// reports, and the display times' own when the refresh rate was changed in play, with SteamVR's steps of 2026-12-27.
#include "test.h"
#include <cmath>
#include <cstdint>
#include <initializer_list>
#include "common/display_period.h"
#include "common/performance_stats.h"

namespace {

using dtvr::DisplayPeriod;

constexpr double kMsPerSecond = 1000.0;
constexpr double kPeriod144 = kMsPerSecond / 144.0;
constexpr double kPeriod120 = kMsPerSecond / 120.0;
constexpr double kPeriod90 = kMsPerSecond / 90.0;
constexpr double kPeriod80 = kMsPerSecond / 80.0;
constexpr double kPeriod72 = kMsPerSecond / 72.0;
constexpr double kPauseMs = 522.6;  // SteamVR's, at a change of the rate
constexpr double kTolerance = 0.01;
constexpr int kWindow = static_cast<int>(DisplayPeriod::kSteps);
constexpr int kLong = 10 * kWindow;

// A headset whose software reports the period of the rate the session started at.
struct Session {
    // A frame shown stepMs after the one before.
    double step(double stepMs, double reportedMs) {
        constexpr double kNsPerMs = 1e6;
        shownNs += std::llround(stepMs * kNsPerMs);
        used = period.next(shownNs, reportedMs);
        return used;
    }

    // Frames shown so many refreshes apart, over and over, each reported as SteamVR does: as many of the periods it
    // believes in.
    void play(int frames, double trueMs, double believedMs, std::initializer_list<int> refreshes = {1}) {
        for (int i = 0; i < frames; i++) {
            const int count = refreshes.begin()[static_cast<std::size_t>(i) % refreshes.size()];
            step(count * trueMs, count * believedMs);
        }
    }

    DisplayPeriod period;
    std::int64_t shownNs = 50'000'000'000'000;  // any clock's origin
    double used = 0.0;
};

}  // namespace

TEST(display_period_is_the_one_reported_while_the_steps_agree) {
    for (const double period : {kPeriod72, kPeriod80, kPeriod90, kPeriod120, kPeriod144}) {
        Session session;
        CHECK(session.step(0.0, period) == period);  // from the first frame
        for (int i = 0; i < kLong; i++) {
            const int dropped = i % 3;                                   // reported each as one period
            const double stray = i % 2 == 0 ? kTolerance : -kTolerance;  // as SteamVR's times
            CHECK(session.step((dropped + 1) * period + stray, period) == period);
        }
        CHECK(!session.period.corrected());
    }
}

// A frame two refreshes after the last, for which SteamVR reports two periods.
TEST(display_period_is_not_doubled_by_a_lone_doubled_report) {
    constexpr int kEvery = 12;
    Session session;
    int dropped = 0;
    int expected = 0;
    for (int i = 0; i < kLong; i++) {
        const int refreshes = i % kEvery == kEvery - 1 ? 2 : 1;
        const double step = refreshes * kPeriod90;
        CHECK(session.step(step, refreshes * kPeriod90) == kPeriod90);
        dropped += dtvr::droppedFrames(step, session.used);
        expected += refreshes - 1;
    }
    CHECK(dropped == expected);
    CHECK(!session.period.corrected());
}

TEST(display_period_is_two_refreshes_while_the_game_is_steadily_slowed_to_them) {
    Session session;
    session.play(kLong, kPeriod90, kPeriod90);
    session.play(kWindow - 1, kPeriod90, kPeriod90, {2});
    CHECK(session.used == kPeriod90);  // not steady yet
    session.play(1, kPeriod90, kPeriod90, {2});
    CHECK(session.used == 2 * kPeriod90);
    CHECK(dtvr::droppedFrames(2 * kPeriod90, session.used) == 0);
    session.play(kLong, kPeriod90, kPeriod90, {2});
    CHECK(session.used == 2 * kPeriod90);
    session.play(1, kPeriod90, kPeriod90);  // the game keeps up again: at once
    CHECK(session.used == kPeriod90);
    CHECK(!session.period.corrected());
}

// A software that does report a change of the rate is never corrected.
TEST(display_period_follows_a_longer_period_that_is_reported) {
    Session session;
    session.play(kLong, kPeriod144, kPeriod144);
    for (int i = 0; i < kWindow; i++) {
        session.step(kPeriod90, kPeriod90);
        CHECK(!session.period.corrected());
    }
    CHECK(session.used == kPeriod90);
}

TEST(display_period_follows_the_rates_of_a_session) {
    Session session;
    session.play(kLong, kPeriod90, kPeriod90);
    session.step(kPauseMs, kPeriod90);
    session.play(kWindow, kPeriod144, kPeriod90, {1, 1, 2});
    CHECK_NEAR(session.used, kPeriod144, kTolerance);
    session.play(kLong, kPeriod144, kPeriod90, {2});  // every second refresh: 13.9 ms, 22.2 reported
    CHECK_NEAR(session.used, 2 * kPeriod144, kTolerance);
    session.step(kPauseMs, 2 * kPeriod90);
    session.play(kWindow, kPeriod120, kPeriod90, {1, 2, 1, 1});
    CHECK_NEAR(session.used, kPeriod120, kTolerance);
    session.play(kLong, kPeriod120, kPeriod90, {2});  // 16.7 ms, 22.2 reported
    CHECK_NEAR(session.used, 2 * kPeriod120, kTolerance);
    session.step(kPauseMs, kPeriod90);
    session.play(kWindow, kPeriod90, kPeriod90);
    CHECK(session.used == kPeriod90);
    CHECK(!session.period.corrected());
    session.step(kPauseMs, kPeriod90);
    session.play(kWindow, kPeriod80, kPeriod90);
    CHECK_NEAR(session.used, kPeriod80, kTolerance);
    CHECK(session.period.corrected());
}

TEST(display_period_is_corrected_where_only_one_period_is_ever_reported) {
    Session session;
    for (int i = 0; i < kLong; i++) {
        session.step((i % 4 == 0 ? 2 : 1) * kPeriod120, kPeriod90);
    }
    CHECK_NEAR(session.used, kPeriod120, kTolerance);
    for (int i = 0; i < kLong; i++) {
        session.step(2 * kPeriod120, kPeriod90);
    }
    CHECK_NEAR(session.used, 2 * kPeriod120, kTolerance);
}

TEST(display_period_of_a_corrected_rate_is_not_raised_by_dropped_frames) {
    Session session;
    session.play(kLong, kPeriod80, kPeriod90, {1, 2, 3, 2});
    CHECK_NEAR(session.used, kPeriod80, kTolerance);
}

// 72 Hz with 144 reported looks as if every second frame were dropped.
TEST(display_period_reported_is_kept_when_the_steps_are_whole_numbers_of_it) {
    Session session;
    for (int i = 0; i < kLong; i++) {
        session.step(kPeriod72, kPeriod144);
    }
    CHECK(session.used == kPeriod144);
}

TEST(display_period_is_not_changed_by_odd_steps) {
    constexpr int kEvery = 12;
    for (const double odd : {kPeriod144, 0.0, -kPeriod90, kPauseMs}) {
        Session agreeing;
        Session corrected;
        corrected.play(kWindow + 1, kPeriod80, kPeriod90);
        for (int i = 0; i < kLong; i++) {
            const bool isOdd = i % kEvery == 0;
            CHECK(agreeing.step(isOdd ? odd : kPeriod90, kPeriod90) == kPeriod90);
            CHECK_NEAR(corrected.step(isOdd ? odd : kPeriod80, kPeriod90), kPeriod80, kTolerance);
        }
    }
}

// Steps that repeat nowhere are no other rate.
TEST(display_period_reported_is_kept_when_the_steps_have_no_rhythm) {
    constexpr double kGrowth = 1.03;
    Session session;
    double step = kPeriod144;
    for (int i = 0; i < kLong; i++) {
        step = step > 3 * kPeriod72 ? kPeriod144 : step * kGrowth;
        CHECK(session.step(step, kPeriod90) == kPeriod90);
    }
}
