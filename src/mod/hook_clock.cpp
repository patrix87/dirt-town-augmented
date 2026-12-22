// hook_clock.cpp - the counter's speed from Windows' clock over the time since the start, and each hook's time
// without what the readings added to it.
#include "mod/hook_clock.h"
#include <algorithm>
#include <windows.h>

namespace dtvr {
namespace {

std::int64_t clockNow() {
    LARGE_INTEGER now{};
    QueryPerformanceCounter(&now);
    return now.QuadPart;
}

}  // namespace

void HookClock::start() {
    constexpr std::size_t kReadings = 1024;
    std::array<std::uint64_t, kReadings> between{};
    for (std::uint64_t &ticks : between) {
        const std::uint64_t before = now();
        ticks = now() - before;
    }
    // The usual one: a reading that the processor was interrupted in is far off.
    const auto middle = between.begin() + kReadings / 2;
    std::nth_element(between.begin(), middle, between.end());
    reading_ = *middle;
    LARGE_INTEGER perSecond{};
    QueryPerformanceFrequency(&perSecond);
    clockPerSecond_ = perSecond.QuadPart;
    startClock_ = clockNow();
    startTicks_ = now();
}

HookClock::Frame HookClock::take() {
    constexpr double kMsPerSecond = 1000.0;
    Frame frame;
    const std::int64_t clock = clockNow() - startClock_;
    const std::uint64_t ticks = now() - startTicks_;
    if (clock > 0 && clockPerSecond_ > 0 && ticks > 0) {
        // Counter ticks in a millisecond: the longer since the start, the better known.
        const double ticksPerMs = static_cast<double>(ticks) * static_cast<double>(clockPerSecond_) /
                                  (static_cast<double>(clock) * kMsPerSecond);
        for (std::size_t i = 0; i < kHooks; i++) {
            // Between the two readings of a call, one reading's time is not the hook's; both are the game's loss.
            const std::uint64_t readings = calls_.at(i) * reading_;
            frame.hooks.at(i) = static_cast<double>(ticks_.at(i) - std::min(ticks_.at(i), readings)) / ticksPerMs;
            frame.measuring += 2.0 * static_cast<double>(readings) / ticksPerMs;
        }
    }
    ticks_ = {};
    calls_ = {};
    return frame;
}

}  // namespace dtvr
