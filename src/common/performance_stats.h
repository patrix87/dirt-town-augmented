// performance_stats.h - the numbers of the performance view: each frame's times, kept for a few seconds for its graph,
// and what the view says of them: the refresh rate against the frames a second, the late frames, the dropped ones, the
// processor's and the graphics card's times, how evenly a machine turns, and how each number fares against its target.
// Pure code, for the mod and the tests.
#pragma once
#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <numbers>
#include <optional>
#include "common/geometry.h"

namespace dtvr {

// How a number fares against its target: green, yellow, red.
enum class Rating : std::uint8_t {
    good,
    fair,
    poor,
};

// The refreshes of the display that showed no new frame between two frames stepMs apart, at one refresh every periodMs:
// the step in whole periods, less the one the frame was due in. In the headset stepMs is the step between the display
// times OpenXR predicted for the two frames (xrWaitFrame's predictedDisplayTime), which are whole periods apart, so the
// count is exact. On the desktop it is the time between the two frames, which is not: one over 1.5 periods counts as
// one dropped, as the monitor showed the frame before it again.
inline int droppedFrames(double stepMs, double periodMs) {
    constexpr double kMostPeriods = 1e6;  // a pause of hours; the count stays an int
    if (periodMs <= 0.0 || stepMs <= 0.0) {
        return 0;
    }
    const double periods = std::min(stepMs / periodMs, kMostPeriods);
    return std::max(static_cast<int>(std::lround(periods)) - 1, 0);
}

// Whether the display stood still so long, for that many refreshes of periodMs, that the game was loading and not
// stuttering: a quarter of a second. In the product owner's session of 2026-12-27 loading missed 43 refreshes at 90 Hz
// at once, and hundreds; play 10 at most.
constexpr bool isPause(int dropped, double periodMs) {
    constexpr double kPauseMs = 250.0;
    return dropped * periodMs >= kPauseMs;
}

// A frame is late when the processor or the graphics card took longer than a refresh for it: the display could not
// get it in time but for the work of the two overlapping, so late frames warn of dropped ones before they come.
constexpr bool isLate(double processorMs, double graphicsMs, double budgetMs) {
    return budgetMs > 0.0 && (processorMs > budgetMs || graphicsMs > budgetMs);
}

// The frames a second against the refresh rate: green within 3 %, yellow within 10 %, red below.
constexpr Rating rateFrameRate(double framesPerSecond, double refreshHz) {
    constexpr double kGood = 0.97;
    constexpr double kFair = 0.9;
    if (refreshHz <= 0.0 || framesPerSecond >= refreshHz * kGood) {
        return Rating::good;
    }
    return framesPerSecond >= refreshHz * kFair ? Rating::fair : Rating::poor;
}

// The share of late frames: green under 1 %, yellow under 5 %, red from there. SteamVR's own frame timing calls a
// session with a few percent of late frames playable, with stutters felt.
constexpr Rating rateLate(double percent) {
    constexpr double kGood = 1.0;
    constexpr double kFair = 5.0;
    if (percent < kGood) {
        return Rating::good;
    }
    return percent < kFair ? Rating::fair : Rating::poor;
}

// The dropped frames, by how long ago the last one was, without pauses (isPause): red within the last second, yellow
// within the graph's few seconds, green before (or none at all).
constexpr Rating rateDropped(double msSinceLastDrop, double graphMs) {
    constexpr double kRecentMs = 1000.0;
    if (msSinceLastDrop < kRecentMs) {
        return Rating::poor;
    }
    return msSinceLastDrop < graphMs ? Rating::fair : Rating::good;
}

// A time of a frame against the budget of one refresh: green under 80 % of it, yellow up to it, red over.
constexpr Rating rateTime(double timeMs, double budgetMs) {
    constexpr double kGood = 0.8;
    if (budgetMs <= 0.0 || timeMs < budgetMs * kGood) {
        return Rating::good;
    }
    return timeMs <= budgetMs ? Rating::fair : Rating::poor;
}

// How evenly a machine turns, by the variation of its steps (TurnSteps): green under 4 %, yellow under 8 %, red from
// there. Laffer's DirtTownVR measured 6.6 to 8.2 % at 72 Hz with the game's own clock, and 3.8 to 5.3 % with a steady
// one: what a turn felt as juddering and as smooth gave.
constexpr Rating rateTurn(double percent) {
    constexpr double kGood = 4.0;
    constexpr double kFair = 8.0;
    if (percent < kGood) {
        return Rating::good;
    }
    return percent < kFair ? Rating::fair : Rating::poor;
}

// The heading of something turned so: where its front (-z) points, on the level, radians, positive to the left.
inline double headingOf(const Rotation &turn) {
    const Vector3 ahead = rotate(turn, kForward);
    return std::atan2(-ahead.x, -ahead.z);
}

// The change of heading from one to the other, the shorter way round: from -pi to pi radians.
inline double headingStep(double before, double after) {
    constexpr double kWholeTurn = 2.0 * std::numbers::pi;
    return std::remainder(after - before, kWholeTurn);
}

// How evenly a machine turns, from the steps of its heading frame after frame, each in one display period (radians):
// the root mean square of the change from one step to the next, over the square root of two, as a share of the mean
// step. For steps that vary at random that is their spread over their mean, the measure of DirtTownVR's turn per frame;
// a turn that speeds up or slows down over many frames adds next to nothing to it. None while the machine turns slower
// than 10 degrees a second, or for fewer than 20 steps: then the steps are too small, or too few, for their variation
// to mean anything.
class TurnSteps {
  public:
    void add(double step) {
        if (last_) {
            const double change = step - *last_;
            squares_ += change * change;
            pairs_++;
        }
        last_ = step;
        sum_ += step;
        count_++;
    }

    // A frame without a step: the next one has no neighbour.
    void gap() {
        last_.reset();
    }

    // In percent; periodMs: one display period.
    std::optional<double> variationPercent(double periodMs) const {
        constexpr double kTurningRadPerS = 10.0 * std::numbers::pi / 180.0;
        constexpr std::size_t kLeastSteps = 20;
        constexpr double kMsPerSecond = 1000.0;
        constexpr double kPercent = 100.0;
        if (count_ < kLeastSteps || pairs_ == 0 || periodMs <= 0.0) {
            return std::nullopt;
        }
        const double mean = std::abs(sum_ / static_cast<double>(count_));
        if (mean * kMsPerSecond / periodMs < kTurningRadPerS) {
            return std::nullopt;
        }
        return std::sqrt(squares_ / static_cast<double>(pairs_) * 0.5) / mean * kPercent;
    }

  private:
    std::optional<double> last_;
    double sum_ = 0.0;
    double squares_ = 0.0;
    std::size_t count_ = 0;
    std::size_t pairs_ = 0;
};

// One refresh of a monitor of this rate, milliseconds; of 60 Hz when SDL does not know the rate.
constexpr double monitorPeriodMs(double refreshHz) {
    constexpr double kMsPerSecond = 1000.0;
    constexpr double kUsualHz = 60.0;
    return kMsPerSecond / (refreshHz > 0.0 ? refreshHz : kUsualHz);
}

// What the mod knows of a frame as it ends, milliseconds (src/common/frame_times.h).
struct FrameEnd {
    double intervalMs = 0.0;  // since the end of the frame before
    double processorMs = 0.0;
    double modMs = 0.0;
    std::optional<double> graphicsMs;  // of a frame a few before, when its times came in this one
    double graphicsModMs = 0.0;
    // In the headset: when OpenXR predicted the frame will be shown, nanoseconds of its clock; none on the desktop.
    std::optional<std::int64_t> displayNs;
    double periodMs = 0.0;          // one refresh: the headset's (Headset::periodMs), or the monitor's
    std::optional<double> heading;  // of the machine the player drives, as its seat was read this frame (headingOf)
};

// One frame's numbers, milliseconds.
struct FrameSample {
    double intervalMs = 0.0;   // since the frame before, on the processor's clock
    double processorMs = 0.0;  // the game's render thread on it, without its waits (FrameTimes::Last::processor)
    double modMs = 0.0;        // the mod's share of that
    double graphicsMs = 0.0;   // the graphics card's whole time on a frame, the last one known; 0: none known yet
    double graphicsModMs = 0.0;
    double budgetMs = 0.0;  // one refresh of the headset, or of the monitor on the desktop
    int dropped = 0;        // refreshes that showed no new frame before this one (droppedFrames)
    bool late = false;      // isLate
    // The machine's step of heading since the frame before, for one display period (the step over the refreshes it
    // took): radians; none outside a machine, or in the first frame in one.
    std::optional<double> turnStep;
};

class PerformanceStats {
  public:
    // The frames kept, for the graph's few seconds: 7 s at 144 Hz.
    static constexpr std::size_t kFrames = 1024;

    // What the view says of the last frames.
    struct Summary {
        double refreshHz = 0.0;  // of the last frame's budget
        double framesPerSecond = 0.0;
        double latePercent = 0.0;
        double processorMs = 0.0;  // averages
        double modMs = 0.0;
        double graphicsMs = 0.0;
        double graphicsModMs = 0.0;
        std::size_t frames = 0;  // that it is made of
    };

    // Nothing kept: the view is shown again.
    void restart() {
        next_ = 0;
        count_ = 0;
        framesTotal_ = 0;
        lateTotal_ = 0;
        droppedTotal_ = 0;
        sinceDropMs_ = std::numeric_limits<double>::infinity();
        lastDisplayNs_.reset();
        graphicsMs_ = 0.0;
        graphicsModMs_ = 0.0;
        lastHeading_.reset();
    }

    // The frame that has just ended: its dropped frames from the step of its display time in the headset, from the
    // time since the frame before on the desktop; the graphics card's times of the last frame they came for; the
    // machine's step of heading in each refresh.
    void add(const FrameEnd &end) {
        constexpr double kMsPerNs = 1e-6;
        if (end.graphicsMs) {
            graphicsMs_ = *end.graphicsMs;
            graphicsModMs_ = end.graphicsModMs;
        }
        const bool stepKnown = end.displayNs && lastDisplayNs_;
        const double stepMs = stepKnown ? static_cast<double>(*end.displayNs - *lastDisplayNs_) * kMsPerNs : 0.0;
        lastDisplayNs_ = end.displayNs;
        const int dropped = droppedFrames(end.displayNs ? stepMs : end.intervalMs, end.periodMs);
        const bool turned = end.heading && lastHeading_;
        const double turn = turned ? headingStep(*lastHeading_, *end.heading) / (dropped + 1) : 0.0;
        lastHeading_ = end.heading;
        add(FrameSample{.intervalMs = end.intervalMs,
                        .processorMs = end.processorMs,
                        .modMs = end.modMs,
                        .graphicsMs = graphicsMs_,
                        .graphicsModMs = graphicsModMs_,
                        .budgetMs = end.periodMs,
                        .dropped = dropped,
                        .late = false,
                        .turnStep = turned ? std::optional(turn) : std::nullopt});
    }

    // A frame's numbers as they are. Its lateness is worked out here.
    void add(const FrameSample &frame) {
        FrameSample &kept = frames_.at(next_);
        kept = frame;
        kept.late = isLate(frame.processorMs, frame.graphicsMs, frame.budgetMs);
        next_ = (next_ + 1) % kFrames;
        count_ = std::min(count_ + 1, kFrames);
        framesTotal_++;
        lateTotal_ += kept.late ? 1U : 0U;
        const bool stutter = frame.dropped > 0 && !isPause(frame.dropped, frame.budgetMs);
        droppedTotal_ += stutter ? static_cast<std::uint64_t>(frame.dropped) : 0U;
        sinceDropMs_ = stutter ? 0.0 : sinceDropMs_ + frame.intervalMs;
    }

    std::size_t count() const {
        return count_;
    }

    // A kept frame: 0 is the newest, count() - 1 the oldest.
    const FrameSample &back(std::size_t i) const {
        return frames_.at((next_ + kFrames - 1 - i) % kFrames);
    }

    // Of the frames of the last overMs.
    Summary summary(double overMs) const {
        Summary summary;
        double spanMs = 0.0;
        std::size_t late = 0;
        std::size_t graphics = 0;
        for (std::size_t i = 0; i < count_ && spanMs < overMs; i++) {
            const FrameSample &frame = back(i);
            spanMs += frame.intervalMs;
            late += frame.late ? 1U : 0U;
            summary.processorMs += frame.processorMs;
            summary.modMs += frame.modMs;
            if (frame.graphicsMs > 0.0) {
                summary.graphicsMs += frame.graphicsMs;
                summary.graphicsModMs += frame.graphicsModMs;
                graphics++;
            }
            summary.frames++;
        }
        if (summary.frames == 0) {
            return summary;
        }
        constexpr double kMsPerSecond = 1000.0;
        constexpr double kPercent = 100.0;
        const auto frames = static_cast<double>(summary.frames);
        const double budget = back(0).budgetMs;
        summary.refreshHz = budget > 0.0 ? kMsPerSecond / budget : 0.0;
        summary.framesPerSecond = spanMs > 0.0 ? frames * kMsPerSecond / spanMs : 0.0;
        summary.latePercent = static_cast<double>(late) * kPercent / frames;
        summary.processorMs /= frames;
        summary.modMs /= frames;
        if (graphics != 0) {
            summary.graphicsMs /= static_cast<double>(graphics);
            summary.graphicsModMs /= static_cast<double>(graphics);
        }
        return summary;
    }

    // How evenly the machine turned in the frames of the last overMs (TurnSteps), percent; none while it did not.
    std::optional<double> turnVariation(double overMs) const {
        TurnSteps steps;
        double spanMs = 0.0;
        for (std::size_t i = 0; i < count_ && spanMs < overMs; i++) {
            const FrameSample &frame = back(i);
            spanMs += frame.intervalMs;
            if (frame.turnStep) {
                steps.add(*frame.turnStep);
            } else {
                steps.gap();
            }
        }
        return count_ != 0 ? steps.variationPercent(back(0).budgetMs) : std::nullopt;
    }

    // Since restart().
    std::uint64_t framesTotal() const {
        return framesTotal_;
    }

    std::uint64_t lateTotal() const {
        return lateTotal_;
    }

    // Without pauses (isPause), as the next: the graph marks those too.
    std::uint64_t droppedTotal() const {
        return droppedTotal_;
    }

    // The time since the last frame that came after dropped ones; endless when none did since restart().
    double msSinceLastDrop() const {
        return sinceDropMs_;
    }

  private:
    std::array<FrameSample, kFrames> frames_{};
    std::size_t next_ = 0;
    std::size_t count_ = 0;
    std::uint64_t framesTotal_ = 0;
    std::uint64_t lateTotal_ = 0;
    std::uint64_t droppedTotal_ = 0;
    double sinceDropMs_ = std::numeric_limits<double>::infinity();
    std::optional<std::int64_t> lastDisplayNs_;  // of the frame before, when it was shown in the headset
    double graphicsMs_ = 0.0;                    // the last ones known
    double graphicsModMs_ = 0.0;
    std::optional<double> lastHeading_;  // of the frame before, in a machine
};

}  // namespace dtvr
