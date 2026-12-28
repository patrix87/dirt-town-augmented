// display_period.h - how often the headset wants a frame, checked against the display times it predicts. SteamVR's
// OpenXR goes on reporting the period of the refresh rate the session started at after the player changes it
// (2026-12-27: started at 90 Hz and changed to 80, the display times 12.5 ms apart, the period still 11.1; at 144 Hz
// with every second refresh, 13.9 and 22.2). It also reports two or more periods for a lone frame that comes that many
// refreshes after the last: a dropped frame, not another pace (155 of them in 800 s at 90 Hz). Its display times are
// right: always whole refreshes apart. Pure code, for the mod and the tests.
#pragma once
#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <utility>

namespace dtvr {

class DisplayPeriod {
  public:
    // The last steps between display times that decide: 0.2 s at 144 Hz, 0.7 s at 45.
    static constexpr std::size_t kSteps = 32;

    // Once a frame: when it will be shown, nanoseconds, only the steps matter; and the period the headset's software
    // reports for it, milliseconds. Gives the period to use, milliseconds: the one believed (reportedMs), until most of
    // the last steps are no whole number of it but are of the smallest step that repeats among them.
    // Not told apart from dropped frames: a rate that is a whole part of the one reported (72 Hz with 144 reported:
    // each step two refreshes). The one reported is then kept.
    double next(std::int64_t displayNs, double reportedMs) {
        constexpr double kMsPerNs = 1e-6;
        constexpr double kLongestMs = 100.0;  // a longer step is a pause, and a whole number of nearly any period
        believe(reportedMs);
        const std::optional<std::int64_t> last = std::exchange(lastNs_, displayNs);
        const double step = last ? static_cast<double>(displayNs - *last) * kMsPerNs : 0.0;
        if (step > 0.0 && step <= kLongestMs) {
            steps_.at(next_) = step;
            // Or of its own report: the software's change to a longer period, not believed yet, is no fault of it.
            agrees_.at(next_) = isWhole(step, believedMs_) || isWhole(step, reportedMs);
            next_ = (next_ + 1) % kSteps;
            count_ = std::min(count_ + 1, kSteps);
            decide();
        }
        return foundMs_.value_or(believedMs_);
    }

    // The period the headset's software reports, as believed: the smallest of the last kSteps frames. A shorter one
    // counts at once, a longer one, as while the game is slowed to every second refresh, once it is steady.
    double reportedMs() const {
        return believedMs_;
    }

    // Whether the period to use is not the one reported.
    bool corrected() const {
        return foundMs_.has_value();
    }

  private:
    static constexpr double kNear = 0.02;        // the steps stray 0.2 %; the headsets' rates are 10 % apart or more
    static constexpr std::size_t kSteady = 24;   // of the last steps: dropped frames and a switch's odd steps aside
    static constexpr std::size_t kRepeated = 4;  // times a step is seen before it counts: odd ones come alone

    static bool isWhole(double stepMs, double periodMs) {
        if (periodMs <= 0.0) {
            return false;
        }
        const double periods = stepMs / periodMs;
        return periods > 1.0 - kNear && std::abs(periods - std::round(periods)) <= kNear;
    }

    void believe(double reportedMs) {
        if (reportedMs <= 0.0) {
            return;  // none told
        }
        reports_.at(nextReport_) = reportedMs;
        nextReport_ = (nextReport_ + 1) % kSteps;
        reportCount_ = std::min(reportCount_ + 1, kSteps);
        believedMs_ = std::ranges::min(std::span(reports_).first(reportCount_));
    }

    // Where the steps fit neither the reported period nor one of their own, as in the middle of a change, the last
    // decision stays.
    void decide() {
        if (count_ < kSteps) {
            return;
        }
        if (static_cast<std::size_t>(std::ranges::count(agrees_, true)) >= kSteady) {
            foundMs_.reset();
        } else if (const std::optional<double> found = smallestRepeated()) {
            foundMs_ = found;
        }
    }

    // The smallest step seen kRepeated times that most of the steps are a whole number of: the mean of those near it.
    std::optional<double> smallestRepeated() const {
        std::array<double, kSteps> sorted = steps_;
        std::ranges::sort(sorted);
        for (std::span<const double> left = sorted; !left.empty();) {
            const auto end = std::ranges::upper_bound(left, left.front() * (1.0 + kNear));
            const auto alike = static_cast<std::size_t>(end - left.begin());
            double mean = 0.0;
            for (const double step : left.first(alike)) {
                mean += step / static_cast<double>(alike);
            }
            const auto whole = std::ranges::count_if(sorted, [mean](double step) { return isWhole(step, mean); });
            if (alike >= kRepeated && static_cast<std::size_t>(whole) >= kSteady) {
                return mean;
            }
            left = left.subspan(alike);
        }
        return std::nullopt;
    }

    std::array<double, kSteps> steps_{};  // milliseconds, a ring
    std::array<bool, kSteps> agrees_{};   // whether each was a whole number of the period reported
    std::size_t next_ = 0;
    std::size_t count_ = 0;
    std::array<double, kSteps> reports_{};  // milliseconds, a ring of its own: each frame has one, not each a step
    std::size_t nextReport_ = 0;
    std::size_t reportCount_ = 0;
    double believedMs_ = 0.0;
    std::optional<std::int64_t> lastNs_;
    std::optional<double> foundMs_;
};

}  // namespace dtvr
