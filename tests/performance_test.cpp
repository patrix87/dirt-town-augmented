// performance_test.cpp - the pure parts of the performance view: dropped frames from the headset's display times and
// on the desktop, late frames, the colours, the last second's numbers, the mod's share of a frame, its places.
#include "test.h"
#include <cstdint>
#include "common/frame_times.h"
#include "common/graphics_parts.h"
#include "common/performance_stats.h"
#include "common/settings.h"
#include "ui/panel_layout.h"

namespace {

using dtvr::FrameEnd;
using dtvr::FrameSample;
using dtvr::PerformanceStats;
using dtvr::Rating;

constexpr double kTolerance = 1e-9;
constexpr double kRefreshHz = 144.0;
constexpr double kPeriodMs = 1000.0 / kRefreshHz;
constexpr std::int64_t kPeriodNs = 6'944'444;
constexpr double kSecondMs = 1000.0;
constexpr double kGraphMs = 4000.0;  // performance_window.cpp

// A frame of the headset's, shown `periods` after the one before, with so much of the render thread's time.
struct HeadsetFrames {
    PerformanceStats stats;
    std::int64_t display = 1'000'000'000;  // nanoseconds

    void add(std::int64_t periods, double intervalMs) {
        constexpr double kProcessorMs = 4.0;
        display += periods * kPeriodNs;
        stats.add(FrameEnd{.intervalMs = intervalMs,
                           .processorMs = kProcessorMs,
                           .modMs = 1.0,
                           .graphicsMs = std::nullopt,
                           .graphicsModMs = 0.0,
                           .displayNs = display,
                           .periodMs = kPeriodMs});
    }
};

// A frame on the desktop.
FrameEnd desktopFrame(double intervalMs, double periodMs) {
    return {.intervalMs = intervalMs,
            .processorMs = 0.0,
            .modMs = 0.0,
            .graphicsMs = std::nullopt,
            .graphicsModMs = 0.0,
            .displayNs = std::nullopt,
            .periodMs = periodMs};
}

}  // namespace

// In the headset, display times a whole number of periods apart: a step of two periods is one refresh without a new
// frame, three two of them; a step of one, or a little off one, none.
TEST(performance_counts_dropped_frames_from_display_steps) {
    constexpr double kLittle = 0.02;  // of a period
    constexpr double kPause = 1e12;   // ms
    constexpr double kThree = 3.0;    // periods
    constexpr double kHalfMore = 1.5;
    CHECK(dtvr::droppedFrames(kPeriodMs, kPeriodMs) == 0);
    CHECK(dtvr::droppedFrames(kPeriodMs * 2.0, kPeriodMs) == 1);
    CHECK(dtvr::droppedFrames(kPeriodMs * kThree, kPeriodMs) == 2);
    CHECK(dtvr::droppedFrames(kPeriodMs * (1.0 + kLittle), kPeriodMs) == 0);
    CHECK(dtvr::droppedFrames(kPeriodMs * (1.0 - kLittle), kPeriodMs) == 0);
    // On the desktop, a frame of 1.5 times the monitor's refresh or more is one the monitor showed again.
    CHECK(dtvr::droppedFrames(kPeriodMs * (kHalfMore - kLittle), kPeriodMs) == 0);
    CHECK(dtvr::droppedFrames(kPeriodMs * kHalfMore, kPeriodMs) == 1);
    // Nothing known, nothing dropped; a pause of hours stays counted.
    CHECK(dtvr::droppedFrames(kPeriodMs * 2.0, 0.0) == 0);
    CHECK(dtvr::droppedFrames(0.0, kPeriodMs) == 0);
    CHECK(dtvr::droppedFrames(kPause, kPeriodMs) > 0);
}

TEST(performance_dropped_frames_come_from_the_headset_display_times) {
    constexpr double kSlow = 1.6;  // periods of the render thread's own interval
    constexpr double kFast = 1.4;
    constexpr std::int64_t kFive = 5;
    HeadsetFrames frames;
    frames.add(1, kPeriodMs);  // the first: no step known
    frames.add(1, kPeriodMs);
    // The render thread's own interval varies, the display times do not: the steps count, not the interval.
    frames.add(1, kPeriodMs * kSlow);
    frames.add(2, kPeriodMs * kFast);
    frames.add(3, kPeriodMs * static_cast<double>(3));
    const PerformanceStats &stats = frames.stats;
    CHECK(stats.droppedTotal() == 3U);
    CHECK(stats.back(0).dropped == 2 && stats.back(1).dropped == 1 && stats.back(2).dropped == 0);
    CHECK_NEAR(stats.msSinceLastDrop(), 0.0, kTolerance);
    frames.add(1, kPeriodMs);
    CHECK_NEAR(stats.msSinceLastDrop(), kPeriodMs, kTolerance);
    // A frame on the desktop between: the next one in the headset has no step, and counts none.
    frames.stats.add(desktopFrame(kPeriodMs, kPeriodMs));
    frames.add(kFive, kPeriodMs);
    CHECK(stats.droppedTotal() == 3U);
}

TEST(performance_dropped_frames_on_the_desktop_come_from_the_interval) {
    constexpr double kMonitorHz = 60.0;
    constexpr double kLate = 2.1;  // periods
    PerformanceStats stats;
    const double period = dtvr::monitorPeriodMs(kMonitorHz);
    stats.add(desktopFrame(period, period));
    stats.add(desktopFrame(period * kLate, period));
    CHECK(stats.droppedTotal() == 1U);
    CHECK_NEAR(dtvr::monitorPeriodMs(0.0), kSecondMs / kMonitorHz, kTolerance);  // a rate SDL does not know
    CHECK_NEAR(dtvr::monitorPeriodMs(kRefreshHz), kPeriodMs, kTolerance);
}

TEST(performance_late_frames_take_longer_than_a_refresh) {
    constexpr double kWithin = 0.9;  // of a period
    constexpr double kOver = 1.1;
    CHECK(!dtvr::isLate(kPeriodMs * kWithin, kPeriodMs * kWithin, kPeriodMs));
    CHECK(dtvr::isLate(kPeriodMs * kOver, kPeriodMs * 0.5, kPeriodMs));
    CHECK(dtvr::isLate(kPeriodMs * 0.5, kPeriodMs * kOver, kPeriodMs));
    CHECK(!dtvr::isLate(kPeriodMs * kOver, kPeriodMs * kOver, 0.0));  // no budget known
}

TEST(performance_colours_say_how_each_number_fares) {
    constexpr double kNearly = 0.99;  // of the refresh rate, or of a budget
    constexpr double kSome = 0.94;
    constexpr double kFar = 0.7;
    CHECK(dtvr::rateFrameRate(kRefreshHz * kNearly, kRefreshHz) == Rating::good);
    CHECK(dtvr::rateFrameRate(kRefreshHz * kSome, kRefreshHz) == Rating::fair);
    CHECK(dtvr::rateFrameRate(kRefreshHz * kFar, kRefreshHz) == Rating::poor);
    constexpr double kFewLate = 0.4;  // percent
    constexpr double kSomeLate = 3.0;
    constexpr double kManyLate = 12.0;
    CHECK(dtvr::rateLate(kFewLate) == Rating::good);
    CHECK(dtvr::rateLate(kSomeLate) == Rating::fair);
    CHECK(dtvr::rateLate(kManyLate) == Rating::poor);
    constexpr double kJustNow = 300.0;  // ms since the last frame dropped
    constexpr double kInTheGraph = 2500.0;
    constexpr double kLongAgo = 9000.0;
    CHECK(dtvr::rateDropped(kJustNow, kGraphMs) == Rating::poor);
    CHECK(dtvr::rateDropped(kInTheGraph, kGraphMs) == Rating::fair);
    CHECK(dtvr::rateDropped(kLongAgo, kGraphMs) == Rating::good);
    CHECK(dtvr::rateTime(kPeriodMs * kFar, kPeriodMs) == Rating::good);
    CHECK(dtvr::rateTime(kPeriodMs * kSome, kPeriodMs) == Rating::fair);
    CHECK(dtvr::rateTime(kPeriodMs * (2.0 - kSome), kPeriodMs) == Rating::poor);
}

// The last second: the frames a second from the frames' intervals, the late share, the averages, the graphics card's
// times as they last came, kept for the frames none came in.
TEST(performance_summary_tells_the_last_second) {
    constexpr double kOlderMs = 500.0;  // a frame before the second
    constexpr int kFrames = 144;
    constexpr int kLateEvery = 48;  // 3 of 144
    constexpr double kUsualMs = 5.0;
    constexpr double kLateMs = 9.0;
    constexpr double kGraphicsMs = 6.0;
    PerformanceStats stats;
    stats.add(desktopFrame(kOlderMs, kPeriodMs));
    for (int i = 0; i < kFrames; i++) {
        const bool late = i % kLateEvery == 0;
        const bool graphicsCame = i % 2 == 0;
        stats.add(FrameEnd{.intervalMs = kPeriodMs,
                           .processorMs = late ? kLateMs : kUsualMs,
                           .modMs = 1.0,
                           .graphicsMs = graphicsCame ? std::optional(kGraphicsMs) : std::nullopt,
                           .graphicsModMs = 2.0,
                           .displayNs = std::nullopt,
                           .periodMs = kPeriodMs});
    }
    constexpr double kOver = 995.0;  // ms: the frame that crosses it counts, the 144th
    const PerformanceStats::Summary last = stats.summary(kOver);
    constexpr int kLateFrames = kFrames / kLateEvery;
    constexpr auto kLate = static_cast<double>(kLateFrames);
    constexpr double kPercent = 100.0;
    CHECK(last.frames == static_cast<std::size_t>(kFrames));
    CHECK_NEAR(last.refreshHz, kRefreshHz, 1e-6);
    CHECK_NEAR(last.framesPerSecond, kRefreshHz, 1e-6);
    CHECK_NEAR(last.latePercent, kLate * kPercent / kFrames, kTolerance);
    CHECK_NEAR(last.processorMs, ((kFrames - kLate) * kUsualMs + kLate * kLateMs) / kFrames, kTolerance);
    CHECK_NEAR(last.modMs, 1.0, kTolerance);
    CHECK_NEAR(last.graphicsMs, kGraphicsMs, kTolerance);
    CHECK_NEAR(last.graphicsModMs, 2.0, kTolerance);
    CHECK(stats.framesTotal() == kFrames + 1U && stats.lateTotal() == 3U);  // with the older one, not late
    stats.restart();
    CHECK(stats.count() == 0U && stats.droppedTotal() == 0U && stats.summary(kSecondMs).frames == 0U);
}

TEST(performance_keeps_the_last_frames_for_its_graph) {
    constexpr std::size_t kMore = 10;
    PerformanceStats stats;
    for (std::size_t i = 0; i < PerformanceStats::kFrames + kMore; i++) {
        stats.add(FrameSample{.intervalMs = static_cast<double>(i),
                              .processorMs = 0.0,
                              .modMs = 0.0,
                              .graphicsMs = 0.0,
                              .graphicsModMs = 0.0,
                              .budgetMs = kPeriodMs,
                              .dropped = 0,
                              .late = false});
    }
    CHECK(stats.count() == PerformanceStats::kFrames);
    CHECK_NEAR(stats.back(0).intervalMs, static_cast<double>(PerformanceStats::kFrames + kMore - 1), kTolerance);
    CHECK_NEAR(stats.back(PerformanceStats::kFrames - 1).intervalMs, static_cast<double>(kMore), kTolerance);
}

// The mod's share of a frame: its own parts on the processor, its passes, copies and the headset's work on the
// graphics card; the game's renderer, also for the seat, is the game's.
TEST(performance_tells_the_mods_share_of_a_frame) {
    using Part = dtvr::FrameTimes::Part;
    using GraphicsPart = dtvr::GraphicsPart;
    constexpr double kQuarter = 0.25;  // ms
    constexpr double kFrameMs = 8.0;
    constexpr double kEyeMs = 3.0;
    dtvr::FrameTimes times;
    times.endFrame(0.0, kPeriodMs);
    CHECK(!times.last());
    times.add(Part::headset, 1.0);
    times.add(Part::window, 0.5);
    times.add(Part::drawing, kFrameMs * 0.5);
    times.add(Part::seat, 0.5);
    times.add(Part::uniforms, kQuarter);
    times.add(Part::eyePasses, kQuarter);
    times.add(Part::smoothing, 0.5);
    times.add(Part::submit, kQuarter);
    times.add(Part::measuring, kQuarter * 0.5);  // in the parts it measures
    dtvr::GraphicsTimes graphics;
    graphics.parts.at(static_cast<std::size_t>(GraphicsPart::firstEye)) = kEyeMs;
    graphics.parts.at(static_cast<std::size_t>(GraphicsPart::seat)) = 1.0;
    graphics.parts.at(static_cast<std::size_t>(GraphicsPart::smoothedLeft)) = 0.5;
    graphics.parts.at(static_cast<std::size_t>(GraphicsPart::headsetEyes)) = kQuarter;
    graphics.whole = kEyeMs + 1.0 + 0.5 + kQuarter;
    times.addGraphics(graphics);
    times.endFrame(kFrameMs, kPeriodMs);
    const dtvr::FrameTimes::Last last = times.last().value_or(dtvr::FrameTimes::Last{});
    CHECK(times.last().has_value());
    CHECK_NEAR(last.frame, kFrameMs, kTolerance);
    CHECK_NEAR(last.processor, kFrameMs - 1.0 - 0.5, kTolerance);
    CHECK_NEAR(last.mod, kQuarter * 3.0 + 0.5, kTolerance);
    CHECK_NEAR(last.graphics.value_or(0.0), graphics.whole, kTolerance);
    CHECK_NEAR(last.graphicsMod, 0.5 + kQuarter, kTolerance);
    CHECK_NEAR(dtvr::modsShare(graphics), 0.5 + kQuarter, kTolerance);
    // After a pause, the time between is no frame.
    times.resume();
    times.endFrame(kSecondMs, kPeriodMs);
    CHECK(!times.last());
}

TEST(performance_view_is_saved_off_by_default) {
    CHECK(!dtvr::Settings{}.performanceView);
    dtvr::Settings shown;
    shown.performanceView = true;
    CHECK(dtvr::parseSettings(dtvr::formatSettings(shown)).performanceView);
    CHECK(dtvr::parseSettings("performance_view = on\n").performanceView);
    CHECK(dtvr::Settings{}.keys.of(dtvr::KeyAction::performance).key == dtvr::key::kF2);
    CHECK(!dtvr::gameUses(dtvr::Settings{}.keys.of(dtvr::KeyAction::performance)));
}

// In the headset low in the left of the view, clear of the message below its middle; on the window in its top left
// corner, never wider than most of a narrow one.
TEST(performance_view_sits_in_a_corner) {
    constexpr double kAspect = 440.0 / 250.0;  // menu::PerformanceView::kAspect
    constexpr double kMessageAspect = 8.0;
    constexpr double kWidth = 1920.0;  // pixels
    constexpr double kHeight = 1080.0;
    constexpr double kNarrow = 400.0;
    constexpr double kShare = 0.2;      // of the height
    constexpr double kMostShare = 0.6;  // of the width
    constexpr double kCorner = 0.05;    // of the height, at most to the corner
    const dtvr::Panel panel = dtvr::ui::performancePanel(kAspect);
    const dtvr::Panel message = dtvr::ui::messagePanel(kMessageAspect);
    CHECK(panel.center.x + panel.width * 0.5 < message.center.x - message.width * 0.5);
    CHECK(panel.center.y < 0.0 && panel.center.z < 0.0);
    CHECK_NEAR(panel.width / panel.height, kAspect, kTolerance);
    const dtvr::ui::WindowRect place = dtvr::ui::windowPerformancePlace(kWidth, kHeight, kAspect);
    CHECK(place.x > 0.0 && place.y > 0.0 && place.x < kHeight * kCorner && place.y < kHeight * kCorner);
    CHECK_NEAR(place.height, kHeight * kShare, kTolerance);
    CHECK_NEAR(place.width / place.height, kAspect, 1.0 / place.height);
    CHECK(dtvr::ui::windowPerformancePlace(kNarrow, kHeight, kAspect).width <= kNarrow * kMostShare);
}
