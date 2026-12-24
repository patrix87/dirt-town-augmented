// frame_pace.h - the pace of the game's frames while the headset does not set it: on the desktop, and in VR with the
// headset off. The deadlines of the Frame Rate Limit setting (src/mod/frame_limiter.h waits for them), how the game's
// window waits for the monitor (the V-Sync setting, src/mod/sdl_hooks.cpp sets it), and the performance view's budget
// of a frame then. Pure code, for the mod and the tests.
#pragma once
#include <algorithm>
#include <cstdint>
#include <optional>
#include "common/settings.h"

namespace dtvr {

// Nanoseconds of one frame at this many frames a second; 0 for no limit (0 or less).
constexpr std::int64_t framePeriodNs(int framesPerSecond) {
    constexpr std::int64_t kNsPerSecond = 1'000'000'000;
    return framesPerSecond > 0 ? kNsPerSecond / framesPerSecond : 0;
}

// The deadline of each frame at a limit of frames a second: one period after the last one, so that frames that end
// early wait and the rate holds on average; a frame late by less than a period does not wait, and the next one has
// the rest of its period, so that the rate still holds; one later than that starts anew from its end, so that a slow
// frame (loading, a hitch) never brings a burst of frames to catch up.
class FramePace {
  public:
    // At the end of a frame: nowNs the clock now (any origin, nanoseconds), periodNs a frame at the limit, 0 for no
    // limit. When to wait until before the next frame begins, on the same clock; none: it begins at once.
    std::optional<std::int64_t> frameEnds(std::int64_t nowNs, std::int64_t periodNs) {
        if (periodNs <= 0) {
            last_.reset();
            return std::nullopt;
        }
        if (!last_ || nowNs - (*last_ + periodNs) > periodNs) {
            last_ = nowNs;  // the first frame with a limit, or more than a period late: anew from now
            return std::nullopt;
        }
        last_ = *last_ + periodNs;
        return *last_ > nowNs ? std::optional(*last_) : std::nullopt;
    }

  private:
    std::optional<std::int64_t> last_;  // the last frame's deadline; none without a limit
};

// How the game's window shows its pictures, before the graphics card is asked what it has (src/mod/sdl_hooks.cpp).
enum class WindowPace : std::uint8_t {
    asked,    // as the game asks
    monitor,  // at the monitor's refresh (SDL's VSYNC)
    noWait,   // without waiting for the monitor: mailbox, or immediate where the card has no mailbox
};

// With the headset pacing the game (worn, showing it), the window never waits for the monitor, which would hold up
// the graphics card and the headset's pictures with it; else as the player's V-Sync setting says.
constexpr WindowPace windowPace(bool headsetPaces, Vsync vsync) {
    if (headsetPaces || vsync == Vsync::off) {
        return WindowPace::noWait;
    }
    return vsync == Vsync::on ? WindowPace::monitor : WindowPace::asked;
}

// The budget of a frame on the desktop, for the performance view, milliseconds: a refresh of the monitor, or a frame
// at the Frame Rate Limit when that is longer (frameRateLimit 0: none). A frame shown sooner than either is not shown
// any sooner.
constexpr double desktopBudgetMs(double monitorPeriodMs, int frameRateLimit) {
    constexpr double kMsPerSecond = 1000.0;
    return frameRateLimit > 0 ? std::max(monitorPeriodMs, kMsPerSecond / frameRateLimit) : monitorPeriodMs;
}

}  // namespace dtvr
