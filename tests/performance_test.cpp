// performance_test.cpp - the pure parts of the performance view: dropped frames from the headset's display times and
// on the desktop, late frames, the colours, the last second's numbers, the mod's share of a frame, its places, and how
// evenly a machine turns.
#include "test.h"
#include <cstdint>
#include <numbers>
#include "common/frame_times.h"
#include "common/graphics_parts.h"
#include "common/performance_stats.h"
#include "common/settings.h"
#include "menu/performance_window.h"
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
                           .periodMs = kPeriodMs,
                           .heading = std::nullopt});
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
            .periodMs = periodMs,
            .heading = std::nullopt};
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

// Loading stands still for a quarter of a second or more: no stutter, so neither counted nor red; the graph marks it.
TEST(performance_loading_is_no_stutter) {
    constexpr std::int64_t kLoading = 300;  // periods: 2 s
    constexpr std::int64_t kHitch = 11;
    HeadsetFrames frames;
    frames.add(1, kPeriodMs);
    frames.add(kLoading, kPeriodMs * static_cast<double>(kLoading));
    const PerformanceStats &stats = frames.stats;
    CHECK(stats.back(0).dropped == kLoading - 1);
    CHECK(stats.droppedTotal() == 0U);
    CHECK(dtvr::rateDropped(stats.msSinceLastDrop(), kGraphMs) == Rating::good);
    frames.add(kHitch, kPeriodMs * static_cast<double>(kHitch));
    CHECK(stats.droppedTotal() == static_cast<std::uint64_t>(kHitch - 1));
    CHECK(dtvr::rateDropped(stats.msSinceLastDrop(), kGraphMs) == Rating::poor);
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
                           .periodMs = kPeriodMs,
                           .heading = std::nullopt});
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
                              .late = false,
                              .turnStep = std::nullopt});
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

// In the headset at the top of the view, above its middle and the message below that; on the window at its top, in the
// middle, never wider than most of a narrow one.
TEST(performance_view_sits_at_the_top_in_the_middle) {
    constexpr double kAspect = dtvr::menu::kPerformanceAspect;
    constexpr double kMessageAspect = 8.0;
    constexpr double kWidth = 1920.0;  // pixels
    constexpr double kHeight = 1080.0;
    constexpr double kNarrow = 400.0;
    constexpr double kShare = 0.2;      // of the height
    constexpr double kMostShare = 0.6;  // of the width
    constexpr double kEdge = 0.05;      // of the height, at most to the top edge
    const dtvr::Panel panel = dtvr::ui::performancePanel(kAspect, 1.0);
    const dtvr::Panel message = dtvr::ui::messagePanel(kMessageAspect);
    CHECK_NEAR(panel.center.x, 0.0, kTolerance);
    CHECK(panel.center.y - panel.height * 0.5 > 0.0 && panel.center.z < 0.0);  // all of it above the road ahead
    CHECK(panel.center.y - panel.height * 0.5 > message.center.y + message.height * 0.5);
    CHECK_NEAR(panel.width / panel.height, kAspect, kTolerance);
    const dtvr::ui::WindowRect place = dtvr::ui::windowPerformancePlace(kWidth, kHeight, kAspect, 1.0);
    CHECK_NEAR(place.x + place.width * 0.5, kWidth * 0.5, 1.0);  // to a pixel
    CHECK(place.y > 0.0 && place.y < kHeight * kEdge);
    CHECK_NEAR(place.height, kHeight * kShare, kTolerance);
    CHECK_NEAR(place.width / place.height, kAspect, 1.0 / place.height);
    CHECK(dtvr::ui::windowPerformancePlace(kNarrow, kHeight, kAspect, 1.0).width <= kNarrow * kMostShare);
}

// With its legend it grows downwards only: its top, its width and its middle across stay; in the headset it ends above
// the message, on the window within it.
TEST(performance_legend_grows_the_view_downwards) {
    constexpr double kAspect = dtvr::menu::kPerformanceAspect;
    constexpr double kGrowth = dtvr::menu::kPerformanceGrowth;
    constexpr double kMessageAspect = 8.0;
    constexpr double kWidth = 1920.0;  // pixels
    constexpr double kHeight = 1080.0;
    const dtvr::Panel alone = dtvr::ui::performancePanel(kAspect, 1.0);
    const dtvr::Panel grown = dtvr::ui::performancePanel(kAspect, kGrowth);
    const dtvr::Panel message = dtvr::ui::messagePanel(kMessageAspect);
    CHECK_NEAR(grown.height, alone.height * kGrowth, kTolerance);
    CHECK_NEAR(grown.width, alone.width, kTolerance);
    CHECK_NEAR(grown.center.x, alone.center.x, kTolerance);
    CHECK_NEAR(grown.center.y + grown.height * 0.5, alone.center.y + alone.height * 0.5, kTolerance);
    CHECK(grown.center.y - grown.height * 0.5 > message.center.y + message.height * 0.5);
    const dtvr::ui::WindowRect small = dtvr::ui::windowPerformancePlace(kWidth, kHeight, kAspect, 1.0);
    const dtvr::ui::WindowRect tall = dtvr::ui::windowPerformancePlace(kWidth, kHeight, kAspect, kGrowth);
    CHECK_NEAR(tall.x, small.x, kTolerance);
    CHECK_NEAR(tall.y, small.y, kTolerance);
    CHECK_NEAR(tall.width, small.width, kTolerance);
    CHECK_NEAR(tall.height, small.height * kGrowth, 1.0);  // to a pixel
    CHECK(tall.y + tall.height < kHeight);
}

// The heading of a turn about the vertical, and the step between two headings the shorter way round.
TEST(performance_heading_steps_take_the_shorter_way) {
    constexpr double kAngle = 0.3;     // radians, to the left
    constexpr double kNearPi = 3.1;    // radians
    constexpr double kAcross = 0.084;  // from 3.1 to -3.1, through pi, a little more than
    CHECK_NEAR(dtvr::headingOf(dtvr::aboutUp(kAngle)), kAngle, kTolerance);
    CHECK_NEAR(dtvr::headingStep(kNearPi, -kNearPi), 2.0 * std::numbers::pi - 2.0 * kNearPi, kTolerance);
    CHECK(dtvr::headingStep(kNearPi, -kNearPi) > 0.0 && dtvr::headingStep(kNearPi, -kNearPi) < kAcross);
    CHECK_NEAR(dtvr::headingStep(-kNearPi, kNearPi), 2.0 * kNearPi - 2.0 * std::numbers::pi, kTolerance);
}

// An even turn varies by nothing, one that slowly speeds up by next to nothing; steps 10 % over and under the mean in
// turn by 10 % times the square root of two, as their changes are; a machine that barely turns, or for too few frames,
// tells nothing.
TEST(performance_turn_steps_tell_how_evenly_a_machine_turns) {
    constexpr double kPeriod90Ms = 1000.0 / 90.0;
    constexpr double kStep = 30.0 * std::numbers::pi / 180.0 / 90.0;  // 30 degrees a second at 90 Hz
    constexpr int kSteps = 90;
    constexpr double kTenth = 0.1;
    constexpr double kRamp = 0.001;  // of the step, more each frame
    constexpr double kPercent = 100.0;
    constexpr int kTooFew = 9;
    dtvr::TurnSteps even;
    dtvr::TurnSteps uneven;
    dtvr::TurnSteps ramp;
    dtvr::TurnSteps slow;
    dtvr::TurnSteps few;
    for (int i = 0; i < kSteps; i++) {
        even.add(kStep);
        uneven.add(kStep * (i % 2 == 0 ? 1.0 + kTenth : 1.0 - kTenth));
        ramp.add(kStep * (1.0 + kRamp * i));
        slow.add(kStep * kTenth * kTenth);  // 0.3 degrees a second
    }
    for (int i = 0; i < kTooFew; i++) {
        few.add(kStep);
    }
    CHECK_NEAR(even.variationPercent(kPeriod90Ms).value_or(-1.0), 0.0, 1e-6);
    CHECK_NEAR(uneven.variationPercent(kPeriod90Ms).value_or(-1.0), kTenth * std::numbers::sqrt2 * kPercent, 1e-6);
    CHECK(ramp.variationPercent(kPeriod90Ms).value_or(-1.0) < kTenth);
    CHECK(!slow.variationPercent(kPeriod90Ms));
    CHECK(!few.variationPercent(kPeriod90Ms));
    constexpr double kSteadyClock = 3.8;  // percent, DirtTownVR's measures at 72 Hz
    constexpr double kGameClock = 6.6;
    constexpr double kJudder = 12.0;
    CHECK(dtvr::rateTurn(kSteadyClock) == Rating::good);
    CHECK(dtvr::rateTurn(kGameClock) == Rating::fair);
    CHECK(dtvr::rateTurn(kJudder) == Rating::poor);
}

// In the headset, a step of heading over two refreshes, one of them dropped, is two steps' worth: per refresh it is the
// same, and the turn stays even; outside a machine there are no steps, and the next one in has no step before it.
TEST(performance_turn_steps_are_per_refresh) {
    constexpr double kStep = 0.005;  // radians a refresh
    constexpr int kFrames = 60;
    PerformanceStats stats;
    std::int64_t display = 0;
    double heading = 0.0;
    for (int i = 0; i < kFrames; i++) {
        const std::int64_t periods = i == kFrames / 2 ? 2 : 1;
        display += periods * kPeriodNs;
        heading += kStep * static_cast<double>(periods);
        stats.add(FrameEnd{.intervalMs = kPeriodMs * static_cast<double>(periods),
                           .processorMs = 0.0,
                           .modMs = 0.0,
                           .graphicsMs = std::nullopt,
                           .graphicsModMs = 0.0,
                           .displayNs = display,
                           .periodMs = kPeriodMs,
                           .heading = heading});
    }
    CHECK(stats.droppedTotal() == 1U);
    CHECK_NEAR(stats.back(kFrames / 2 - 1).turnStep.value_or(0.0), kStep, kTolerance);
    CHECK_NEAR(stats.turnVariation(kSecondMs).value_or(-1.0), 0.0, 1e-6);
    stats.add(desktopFrame(kPeriodMs, kPeriodMs));
    CHECK(!stats.back(0).turnStep);
}
