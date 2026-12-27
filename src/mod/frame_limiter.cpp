// frame_limiter.cpp - the wait of the Frame Rate Limit: a high-resolution waitable timer, then a spin to the deadline.
// Cost: no limit, one branch a frame. With a limit, a reading of the processor's clock a frame and the wait, which is
// idle time, not work: the timer's wait asleep, then at most kSpinNs of spinning, a share of one core of the processor
// (0.75 ms in a frame of 16.7 ms at 60 frames a second, 4.5 % of one core at most, some 2 % on average as the timer
// wakes 0.2 to 0.5 ms late). Nothing on the graphics card.
#include "mod/frame_limiter.h"
#include <cstdint>
#include <optional>
#include "mod/log.h"

namespace dtvr {
namespace {

constexpr std::int64_t kNsPerSecond = 1'000'000'000;
constexpr std::int64_t kNsPerTimerTick = 100;  // SetWaitableTimerEx's unit
constexpr std::int64_t kNsPerMs = 1'000'000;
// The timer is set this long before the deadline, and the rest is spun: a high-resolution waitable timer woke 0.02 to
// 0.56 ms late here, 0.2 to 0.5 by the median, in 600 waits of 1, 3 and 10 ms (Windows 11, 2026-12-24).
constexpr std::int64_t kSpinNs = 750'000;
// The longest the timer is waited for beyond its time, should it never fire: the frame then spins to its deadline.
constexpr DWORD kTimerSlackMs = 2;

}  // namespace

void FrameLimiter::frameEnds(int framesPerSecond) {
    if (framesPerSecond == 0 && limit_ == 0) {
        return;  // no limit, as in the headset
    }
    if (framesPerSecond != limit_) {
        limit_ = framesPerSecond;
        if (framesPerSecond > 0) {
            log::info("frame rate: at most {} frames a second (Frame Rate Limit)", framesPerSecond);
        } else {
            log::write("frame rate: no limit from the mod");
        }
    }
    if (!makeTimer()) {
        return;
    }
    if (const std::optional<std::int64_t> deadline = pace_.frameEnds(clockNs(), framePeriodNs(framesPerSecond))) {
        waitUntil(*deadline);
    }
}

// Whether there is a timer: made the first time, with the processor's clock's rate.
bool FrameLimiter::makeTimer() {
    if (timer_ || timerFailed_) {
        return !timerFailed_;
    }
    LARGE_INTEGER rate{};
    QueryPerformanceFrequency(&rate);
    ticksPerSecond_ = rate.QuadPart;
    timer_.reset(CreateWaitableTimerExW(nullptr, nullptr, CREATE_WAITABLE_TIMER_HIGH_RESOLUTION, TIMER_ALL_ACCESS));
    if (!timer_ || ticksPerSecond_ <= 0) {
        timerFailed_ = true;
        timer_.reset();
        log::info("frame rate: Windows could not make a high-resolution timer (error {}); no frame waits",
                  GetLastError());
        return false;
    }
    return true;
}

// The processor's clock, nanoseconds.
std::int64_t FrameLimiter::clockNs() const {
    LARGE_INTEGER ticks{};
    QueryPerformanceCounter(&ticks);
    // In two steps, so that the product never overflows: the whole seconds, then the rest.
    const std::int64_t seconds = ticks.QuadPart / ticksPerSecond_;
    const std::int64_t rest = ticks.QuadPart % ticksPerSecond_;
    return seconds * kNsPerSecond + rest * kNsPerSecond / ticksPerSecond_;
}

void FrameLimiter::waitUntil(std::int64_t deadlineNs) const {
    const std::int64_t asleepNs = deadlineNs - kSpinNs - clockNs();
    if (asleepNs > 0) {
        const LARGE_INTEGER due{.QuadPart = -(asleepNs / kNsPerTimerTick)};  // negative: from now
        if (SetWaitableTimerEx(timer_.get(), &due, 0, nullptr, nullptr, nullptr, 0) != FALSE) {
            WaitForSingleObject(timer_.get(), static_cast<DWORD>(asleepNs / kNsPerMs) + kTimerSlackMs);
        }
    }
    while (clockNs() < deadlineNs) {
        YieldProcessor();
    }
}

}  // namespace dtvr
