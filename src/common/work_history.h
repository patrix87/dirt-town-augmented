// work_history.h - how long a VR session's frames kept the processor and the graphics card at work, as counts in small
// steps of time (WorkHistory), what of the session counts, which frames the graphics card is timed in (FrameSampler),
// and the rate the headset is set to (HeadsetRate). For the recommendations (src/common/performance_advice.h). Pure
// code, of fixed size: nothing is allocated.
#pragma once
#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <optional>

namespace dtvr {

// Times counted in steps of a quarter of a millisecond, to tell which share of them fits into a refresh.
class WorkSpread {
  public:
    static constexpr double kStepMs = 0.25;
    static constexpr std::size_t kSteps = 200;  // up to 49.75 ms; the last step has everything longer
    using Counts = std::array<std::uint32_t, kSteps>;

    WorkSpread() = default;

    explicit WorkSpread(const Counts &counts) : counts_(counts) {
        for (const std::uint32_t count : counts) {
            total_ += count;
        }
    }

    void add(double timeMs) {
        const double step = std::clamp(timeMs / kStepMs, 0.0, static_cast<double>(kSteps - 1));
        counts_.at(static_cast<std::size_t>(step))++;
        total_++;
    }

    // The share of the times that are at most this long, 0 to 1; those of the step it is in as if spread evenly over
    // it. 0 without any.
    double shareWithin(double limitMs) const {
        if (total_ == 0 || limitMs <= 0.0) {
            return 0.0;
        }
        const double steps = std::min(limitMs / kStepMs, static_cast<double>(kSteps - 1));
        const auto whole = static_cast<std::size_t>(steps);
        double within = 0.0;
        for (std::size_t i = 0; i < whole; i++) {
            within += counts_.at(i);
        }
        if (whole < kSteps - 1) {
            within += counts_.at(whole) * (steps - static_cast<double>(whole));
        }
        return within / static_cast<double>(total_);
    }

    std::uint64_t total() const {
        return total_;
    }

    const Counts &counts() const {
        return counts_;
    }

    bool operator==(const WorkSpread &) const = default;

  private:
    Counts counts_{};
    std::uint64_t total_ = 0;
};

// The work of a session's frames. A frame's work is what the performance view shows of it: the render thread's time
// without its waits, and the graphics card's without its wait at the frame's end (workOf), never the time between two
// frames, which SteamVR stretches to a whole number of refreshes. While SteamVR slows the game down, the chips clock
// down and the work reads somewhat long: about 10 % on the graphics card and 20 % on the processor. That is not
// corrected: the advice is cautious then, and the next session, at the rate it recommended, refines it.
struct PlayWork {
    WorkSpread processor;   // every frame
    WorkSpread graphics;    // the frames the graphics card was timed in
    WorkSpread longer;      // of those, the longer of the two: what has to fit into a refresh
    double playedMs = 0.0;  // all of the frames counted, one after the other

    bool operator==(const PlayWork &) const = default;
};

class WorkHistory {
  public:
    struct Frame {
        double intervalMs = 0.0;           // since the end of the frame before
        double processorMs = 0.0;          // the render thread's, without its waits
        std::optional<double> graphicsMs;  // of a frame a few before, when its time came in this one
        bool counts = false;               // the headset showed it, and the game was played
    };

    // At a frame's end. A frame that took so long is loading or a hitch, no work a setting could shorten, and what
    // comes right after it is still settling: neither counts.
    void add(const Frame &frame) {
        if (frame.intervalMs > kHitchMs) {
            settlingMs_ = kSettleMs;
            return;
        }
        if (settlingMs_ > 0.0) {
            settlingMs_ -= frame.intervalMs;
            return;
        }
        if (!frame.counts) {
            return;
        }
        work_.playedMs += frame.intervalMs;
        work_.processor.add(frame.processorMs);
        if (frame.graphicsMs) {
            work_.graphics.add(*frame.graphicsMs);
            work_.longer.add(std::max(frame.processorMs, *frame.graphicsMs));
        }
    }

    // Nothing counted, from after the next moments on: something changed that makes frames cost more or less.
    void restart() {
        work_ = {};
        settlingMs_ = kSettleMs;
    }

    const PlayWork &work() const {
        return work_;
    }

  private:
    static constexpr double kHitchMs = 100.0;
    static constexpr double kSettleMs = 2000.0;

    PlayWork work_;
    double settlingMs_ = 0.0;  // still left out
};

// Which frames the graphics card is timed in: one in ten, after a number of frames that changes each time (5 to 15),
// so that it does not fall in step with something the game or SteamVR does every so many frames.
class FrameSampler {
  public:
    // Once a frame: whether it is one of them.
    bool next() {
        if (left_ > 1) {
            left_--;
            return false;
        }
        // Marsaglia's xorshift: the numbers only have to be uneven.
        random_ ^= random_ << kShifts[0];
        random_ ^= random_ >> kShifts[1];
        random_ ^= random_ << kShifts[2];
        left_ = kLeast + random_ % (kMost - kLeast + 1);
        return true;
    }

  private:
    static constexpr std::uint32_t kLeast = 5;
    static constexpr std::uint32_t kMost = 15;
    static constexpr std::array<std::uint32_t, 3> kShifts{13, 17, 5};  // his published ones
    static constexpr std::uint32_t kSeed = 2463534242U;                // and his start
    std::uint32_t random_ = kSeed;
    std::uint32_t left_ = 0;
};

// The refresh rate the headset is set to, from how often its software wants a frame: SteamVR asks for every second,
// third or fourth refresh of it while the game cannot keep up.
class HeadsetRate {
  public:
    // As SteamVR's settings have it, whole Hz.
    void isSetTo(int rateHz) {
        rate_ = rateHz;
    }

    // Once a frame: how often the headset wants one now, milliseconds. A rate that is no whole part of the one known is
    // another the player chose.
    void sees(double periodMs) {
        constexpr double kMsPerSecond = 1000.0;
        constexpr double kNear = 0.03;  // 144, 120, 90, 80 and 72 Hz are farther from being parts of each other
        if (periodMs <= 0.0) {
            return;
        }
        const double seen = kMsPerSecond / periodMs;
        const double parts = rate_ / seen;
        if (parts < 1.0 - kNear || std::abs(parts - std::round(parts)) > kNear * parts) {
            rate_ = static_cast<int>(std::lround(seen));
        }
    }

    // Whole Hz; 0 before any is known.
    int hz() const {
        return rate_;
    }

  private:
    int rate_ = 0;
};

}  // namespace dtvr
