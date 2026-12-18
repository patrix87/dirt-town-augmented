// frame_times.h - where the time of a frame goes, summed up for the log.
#pragma once
#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <format>
#include <optional>
#include <string>

namespace dtvr {

class FrameTimes {
  public:
    enum class Part : std::uint8_t {
        headset,  // waiting until the headset wants the next frame, and giving it one
        window,   // waiting for the game's window, or for the graphics card to catch up
        drawing,  // the game's renderer, for both eyes
        seat,     // the game's renderer, asked where the driver's seat is
    };

    // What the render thread spent on a part of this frame.
    void add(Part part, double time) {
        parts_.at(static_cast<std::size_t>(part)) += time;
    }

    // What the graphics card spent on a frame, some frames later.
    void addGraphics(double time) {
        graphics_.add(time);
    }

    // At the end of each frame, with the time now and how often the headset wants a frame. Every ten seconds, a line
    // for the log.
    std::optional<std::string> endFrame(double nowMs, double periodMs) {
        constexpr double kReportEveryMs = 10'000.0;
        if (frameStartMs_) {
            addFrame(nowMs - *frameStartMs_);
        }
        frameStartMs_ = nowMs;
        parts_ = {};
        if (!reportedMs_) {
            reportedMs_ = nowMs;
        }
        if (nowMs - *reportedMs_ < kReportEveryMs || frames_ == 0) {
            return std::nullopt;
        }
        std::string line = report(nowMs - *reportedMs_, periodMs);
        reportedMs_ = nowMs;
        frames_ = 0;
        sums_ = {};
        processor_ = {};
        graphics_ = {};
        return line;
    }

  private:
    static constexpr std::size_t kParts = 4;

    // The average of some times, and what 95 of 100 stay under.
    class Spread {
      public:
        void add(double time) {
            const double place = std::clamp(time / kStepMs, 0.0, static_cast<double>(kSteps - 1));
            counts_.at(static_cast<std::size_t>(place))++;
            sum_ += time;
            count_++;
        }

        double average() const {
            return count_ == 0 ? 0.0 : sum_ / static_cast<double>(count_);
        }

        double mostOfThem() const {
            constexpr std::size_t kOf = 100;
            constexpr std::size_t kMost = 95;
            std::size_t seen = 0;
            for (std::size_t i = 0; i < kSteps; i++) {
                seen += counts_.at(i);
                if (count_ != 0 && seen * kOf >= count_ * kMost) {
                    return static_cast<double>(i + 1) * kStepMs;
                }
            }
            return 0.0;
        }

      private:
        static constexpr double kStepMs = 0.1;
        static constexpr std::size_t kSteps = 500;
        std::array<std::size_t, kSteps> counts_{};
        double sum_ = 0.0;
        std::size_t count_ = 0;
    };

    void addFrame(double time) {
        frames_++;
        for (std::size_t i = 0; i < kParts; i++) {
            sums_.at(i) += parts_.at(i);
        }
        const double waiting = part(parts_, Part::headset) + part(parts_, Part::window);
        processor_.add(std::max(time - waiting, 0.0));
    }

    static double part(const std::array<double, kParts> &times, Part which) {
        return times.at(static_cast<std::size_t>(which));
    }

    std::string report(double time, double periodMs) const {
        constexpr double kMsPerSecond = 1000.0;
        const double frames = frames_;
        const auto average = [&](Part which) {
            return part(sums_, which) / frames;
        };
        const double own = processor_.average() - average(Part::drawing) - average(Part::seat);
        return std::format(
            "timing: {:.0f} frames per second, the headset wants {:.0f}. Graphics card {:.1f} ms, {:.1f} in "
            "the slow ones. Processor {:.1f} ms, {:.1f} in the slow ones: {:.1f} drawing, {:.1f} asking for "
            "the seat, {:.1f} the game's own. Waiting for the headset {:.1f} ms, for the window {:.1f} ms",
            frames * kMsPerSecond / time, periodMs > 0.0 ? kMsPerSecond / periodMs : 0.0, graphics_.average(),
            graphics_.mostOfThem(), processor_.average(), processor_.mostOfThem(), average(Part::drawing),
            average(Part::seat), own, average(Part::headset), average(Part::window));
    }

    std::array<double, kParts> parts_{};  // of this frame
    std::array<double, kParts> sums_{};   // since the last report
    Spread processor_;
    Spread graphics_;
    std::optional<double> frameStartMs_;
    std::optional<double> reportedMs_;
    int frames_ = 0;
};

}  // namespace dtvr
