// frame_limiter.h - the Frame Rate Limit setting: while the headset does not pace the game (on the desktop, and in VR
// with the headset off), the game's render thread waits at the end of each frame until the frame's deadline at the
// limit (src/common/frame_pace.h), on a high-resolution waitable timer for most of the wait and a short spin at its
// end. The game makes at most that many frames a second; it misbehaves at very high frame rates (its picture glitches
// in its main menu at 355 frames a second, product owner, 2026-12-24).
// On the game's render thread.
#pragma once
#include <cstdint>
#include <memory>
#include <type_traits>
#include <windows.h>
#include "common/frame_pace.h"

namespace dtvr {

class FrameLimiter {
  public:
    // At the end of each frame, after it went to the game's window and before the game reads its input and its clock
    // for the next one: waits until that frame's deadline at framesPerSecond; 0, no limit: nothing (one branch, and
    // no timer is made). The timer is made the first time a limit is set; if Windows cannot make it the log says so,
    // once, and no frame waits. The log says each change of the limit.
    void frameEnds(int framesPerSecond);

  private:
    struct HandleCloser {
        void operator()(HANDLE handle) const {
            CloseHandle(handle);
        }
    };

    using Timer = std::unique_ptr<std::remove_pointer_t<HANDLE>, HandleCloser>;

    bool makeTimer();
    void waitUntil(std::int64_t deadlineNs) const;
    std::int64_t clockNs() const;

    Timer timer_;
    bool timerFailed_ = false;  // Windows could not make it, as the log said
    std::int64_t ticksPerSecond_ = 0;
    FramePace pace_;
    int limit_ = 0;  // the limit the log said last
};

}  // namespace dtvr
