// steady_clock.h - the game's clock in the headset's rhythm, for the Steady Game Clock setting: at the start of each
// frame the game's clock is set on by exactly the step between the display times the headset predicted for this frame
// and for the one before, a whole number of its refreshes, instead of by the real time between the two starts, which
// varies with the wait for the headset and the work around it. The game moves its machines by the time its clock says
// a frame took, so a machine then turns in even steps (Laffer's DirtTownVR measured the variation of the turn per frame
// at 6.6 to 8.2 % without such a clock and 3.8 to 5.3 % with it, at 72 Hz). Between two frame starts the game's clock
// runs at real speed; it never goes back, never strays far from the real clock, and drifts back to it over seconds.
// Pure code, for the mod (src/mod/game_clock.cpp) and the tests.
#pragma once
#include <algorithm>
#include <atomic>
#include <cstdint>
#include <optional>
#include <utility>

namespace dtvr {

class SteadySteps {
  public:
    // Nanoseconds. A display step longer than this is a hitch or a pause (loading, the headset's software busy): the
    // game's clock is not stepped by it, but goes on at real speed from where it is (Laffer's 100 ms).
    static constexpr std::int64_t kMostStepNs = 100'000'000;
    // The game's clock never strays farther than this from the real one: past it, it is held at this distance, and
    // the step counts as resynced (Laffer's 30 ms, two refreshes at 72 Hz).
    static constexpr std::int64_t kMostOffsetNs = 30'000'000;
    // In each steady step the game's clock comes back towards the real one by this share of the distance between them
    // (2 %), so that it keeps the real clock's speed over seconds whatever the two clocks' own drift: at a few
    // milliseconds apart a few hundredths of a millisecond a frame, which changes slowly, so the steps stay even.
    static constexpr std::int64_t kPullDivisor = 50;
    // In a frame the headset does not show (taken off, or the setting just switched off), the game's clock comes back
    // to the real one by at most this much: one millisecond a frame, about a tenth of a frame at 90 Hz.
    static constexpr std::int64_t kSlewNs = 1'000'000;

    // How a frame's start set the game's clock.
    enum class Step : std::uint8_t {
        steady,    // on by the display step
        resynced,  // the first steady frame, a display step out of bounds, or held at the distance allowed
        real,      // no display time: on at real speed, coming back to the real clock
    };

    // At the start of a frame, right after the wait for the headset: realNs the real clock now, displayNs when the
    // headset will show this frame (OpenXR's predictedDisplayTime; only its steps matter, so the two clocks may have
    // other origins), none when it shows none or the setting is off. offsetNs() is then the game's clock less the
    // real clock until the next frame's start.
    Step frameStarts(std::int64_t realNs, std::optional<std::int64_t> displayNs) {
        const std::optional<std::int64_t> lastDisplay = std::exchange(lastDisplayNs_, displayNs);
        const std::int64_t realStep = realNs - std::exchange(lastRealNs_, realNs);
        if (!displayNs) {
            offsetNs_ -= std::clamp(offsetNs_, -kSlewNs, kSlewNs);
            return Step::real;
        }
        const std::int64_t displayStep = lastDisplay ? *displayNs - *lastDisplay : 0;
        if (displayStep <= 0 || displayStep > kMostStepNs) {
            return Step::resynced;  // the offset stays: the game's clock goes on at real speed from here
        }
        // The game's clock at the last start, on by the display step, less the pull: less the real clock now.
        const std::int64_t wanted = offsetNs_ + displayStep - realStep - offsetNs_ / kPullDivisor;
        offsetNs_ = std::clamp(wanted, -kMostOffsetNs, kMostOffsetNs);
        return offsetNs_ == wanted ? Step::steady : Step::resynced;
    }

    std::int64_t offsetNs() const {
        return offsetNs_;
    }

  private:
    std::optional<std::int64_t> lastDisplayNs_;
    std::int64_t lastRealNs_ = 0;
    std::int64_t offsetNs_ = 0;
};

// A reading of a clock for the game that never goes back: the value, or the last one handed out when that was later,
// which the value then becomes. On any thread: one load and, when the clock moved on, one exchange.
inline std::uint64_t neverBack(std::atomic<std::uint64_t> &last, std::uint64_t value) {
    std::uint64_t before = last.load(std::memory_order_relaxed);
    while (value > before && !last.compare_exchange_weak(before, value, std::memory_order_relaxed)) {
    }
    return std::max(value, before);
}

}  // namespace dtvr
