// frame_thread.h - hands the headset its finished frames on a thread of its own, which lives as long as the session, so
// that the game's thread goes on while the VR software takes them: xrEndFrame is 0.65 to 0.75 ms with SteamVR. And it
// begins the next frame (xrBeginFrame) after that, when the game's thread has waited for it meanwhile (xrWaitFrame,
// which OpenXR lets run beside both).
// Threads: every function here is called on the game's render thread. What is handed over is copied, and nothing else
// is shared but OpenXR's own objects, which nobody destroys before finish(). While anything is on its way, the game's
// thread calls only xrWaitFrame, xrPollEvent and xrResultToString of OpenXR: finish() comes before everything else.
#pragma once
#include <array>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <optional>
#include <thread>
#include "xr/openxr_d3d12.h"

namespace dtvr::xr {

// The interface, the cursor, the mod's menu, the performance view, the same with its legend, a message.
inline constexpr std::size_t kMostPanels = 6;

// A frame for the headset, all of it copied: its pictures are in images released already.
struct FinishedFrame {
    XrSession session = XR_NULL_HANDLE;
    XrTime displayTime = 0;  // as xrWaitFrame predicted it
    XrSpace room = XR_NULL_HANDLE;
    bool hasEyes = false;
    std::array<XrCompositionLayerProjectionView, 2> eyes{};
    std::array<XrCompositionLayerQuad, kMostPanels> panels{};  // from the back to the front
    std::uint32_t panelCount = 0;

    // Only while measuring, and where the runtime has it: tells the processor's clock as a time of OpenXR's.
    XrInstance instance = XR_NULL_HANDLE;
    PFN_xrConvertWin32PerformanceCounterToTimeKHR toTime = nullptr;
};

// What came of the calls: none for a call that was not made.
struct FrameCalls {
    std::optional<XrResult> ended;
    std::optional<XrResult> begun;
    // How long before the frame's predicted display time xrEndFrame returned, milliseconds.
    std::optional<double> leadMs;
};

// xrEndFrame, here and now, on the calling thread.
FrameCalls endNow(const FinishedFrame &frame, PFN_xrEndFrame call);

class FrameThread {
  public:
    // How long the VR software may take for a frame at most, before the game goes on without it for good: far beyond
    // any moment it stands still for.
    static constexpr std::chrono::milliseconds kMostWait{10'000};

    // The calls: OpenXR's, or a test's.
    FrameThread(PFN_xrEndFrame end, PFN_xrBeginFrame begin, std::chrono::milliseconds mostWait = kMostWait)
        : end_(end), begin_(begin), mostWait_(mostWait) {}

    ~FrameThread() {
        static_cast<void>(stop());
    }

    FrameThread(const FrameThread &) = delete;
    FrameThread &operator=(const FrameThread &) = delete;
    FrameThread(FrameThread &&) = delete;
    FrameThread &operator=(FrameThread &&) = delete;

    // False when Windows gives no thread.
    bool start();

    bool started() const {
        return thread_.joinable();
    }

    // The thread ends xrEndFrame's frame, then begins the next one. After finish(), and begin() at most once after it.
    void end(const FinishedFrame &frame);
    void begin(XrSession session);

    // Whether something was handed over since the last finish().
    bool busy() const {
        return busy_;
    }

    // Waits until the thread has made every call handed to it; at once when none is. What came of the calls; nullopt
    // when the VR software does not answer: the thread is then left to the call it is in, and what the call uses must
    // never be destroyed.
    std::optional<FrameCalls> finish();

    // After finish(): the thread ends. False as finish() without an answer, when something was still on its way.
    bool stop();

  private:
    struct Shared;  // with the thread, which may outlive this

    static void run(Shared &shared);
    // Until every call is made, or answerBy_: false.
    bool wait() const;
    void post();

    PFN_xrEndFrame end_;
    PFN_xrBeginFrame begin_;
    std::chrono::milliseconds mostWait_;
    std::shared_ptr<Shared> shared_;
    std::thread thread_;
    bool busy_ = false;
    std::chrono::steady_clock::time_point answerBy_;
};

}  // namespace dtvr::xr
