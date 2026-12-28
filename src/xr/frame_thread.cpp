// frame_thread.cpp - the thread's loop: a frame's end, then the next one's beginning, in that order.
#include "xr/frame_thread.h"
#include <condition_variable>
#include <mutex>
#include <span>
#include <system_error>
#include <utility>

namespace dtvr::xr {

struct FrameThread::Shared {
    PFN_xrEndFrame end = nullptr;
    PFN_xrBeginFrame begin = nullptr;

    std::mutex lock;  // of the rest; never held during a call of OpenXR's
    std::condition_variable wake;
    std::condition_variable done;
    FinishedFrame frame;
    XrSession toBegin = XR_NULL_HANDLE;
    bool hasFrame = false;
    bool calling = false;
    bool stopping = false;
    FrameCalls calls;

    bool isIdle() const {
        return !hasFrame && toBegin == XR_NULL_HANDLE && !calling;
    }
};

FrameCalls endNow(const FinishedFrame &frame, PFN_xrEndFrame call) {
    const XrCompositionLayerProjection scene{.type = XR_TYPE_COMPOSITION_LAYER_PROJECTION,
                                             .next = nullptr,
                                             .layerFlags = 0,
                                             .space = frame.room,
                                             .viewCount = static_cast<std::uint32_t>(frame.eyes.size()),
                                             .views = frame.eyes.data()};
    std::array<const XrCompositionLayerBaseHeader *, kMostPanels + 1> layers{};
    std::uint32_t count = 0;
    if (frame.hasEyes) {
        layers.at(count++) = reinterpret_cast<const XrCompositionLayerBaseHeader *>(&scene);
    }
    for (const XrCompositionLayerQuad &panel : std::span(frame.panels).first(frame.panelCount)) {
        layers.at(count++) = reinterpret_cast<const XrCompositionLayerBaseHeader *>(&panel);
    }
    const XrFrameEndInfo end{.type = XR_TYPE_FRAME_END_INFO,
                             .next = nullptr,
                             .displayTime = frame.displayTime,
                             .environmentBlendMode = XR_ENVIRONMENT_BLEND_MODE_OPAQUE,
                             .layerCount = count,
                             .layers = layers.data()};
    FrameCalls calls;
    calls.ended = call(frame.session, &end);
    if (frame.toTime != nullptr) {
        constexpr double kMsPerNs = 1e-6;
        LARGE_INTEGER ticks{};
        XrTime now = 0;
        QueryPerformanceCounter(&ticks);
        if (XR_SUCCEEDED(frame.toTime(frame.instance, &ticks, &now))) {
            calls.leadMs = static_cast<double>(frame.displayTime - now) * kMsPerNs;
        }
    }
    return calls;
}

bool FrameThread::start() {
    shared_ = std::make_shared<Shared>();
    shared_->end = end_;
    shared_->begin = begin_;
    try {
        thread_ = std::thread([shared = shared_] { run(*shared); });
    } catch (const std::system_error &) {  // the one way the library tells that Windows gives no thread
        shared_.reset();
        return false;
    }
    // Under a millisecond of work a frame, which the headset waits for: before the game's own threads.
    static_cast<void>(SetThreadPriority(thread_.native_handle(), THREAD_PRIORITY_HIGHEST));
    return true;
}

void FrameThread::post() {
    shared_->wake.notify_one();
    busy_ = true;
    answerBy_ = std::chrono::steady_clock::now() + mostWait_;
}

void FrameThread::end(const FinishedFrame &frame) {
    {
        const std::scoped_lock lock(shared_->lock);
        shared_->frame = frame;
        shared_->hasFrame = true;
    }
    post();
}

void FrameThread::begin(XrSession session) {
    {
        const std::scoped_lock lock(shared_->lock);
        shared_->toBegin = session;
    }
    post();
}

bool FrameThread::wait() const {
    if (!busy_) {
        return true;
    }
    std::unique_lock lock(shared_->lock);
    return shared_->done.wait_until(lock, answerBy_, [this] { return shared_->isIdle(); });
}

std::optional<FrameCalls> FrameThread::finish() {
    if (!busy_) {
        return FrameCalls{};
    }
    const bool answered = wait();
    busy_ = false;
    if (!answered) {
        {
            const std::scoped_lock lock(shared_->lock);
            shared_->stopping = true;  // once the call returns, if it ever does
            shared_->toBegin = XR_NULL_HANDLE;
        }
        thread_.detach();
        shared_.reset();
        return std::nullopt;
    }
    const std::scoped_lock lock(shared_->lock);
    return std::exchange(shared_->calls, {});
}

bool FrameThread::stop() {
    if (!finish()) {
        return false;
    }
    if (thread_.joinable()) {
        {
            const std::scoped_lock lock(shared_->lock);
            shared_->stopping = true;
        }
        shared_->wake.notify_one();
        thread_.join();
    }
    shared_.reset();
    return true;
}

// The thread. A frame's end always goes before a beginning: the one that was handed over first.
void FrameThread::run(Shared &shared) {
    std::unique_lock lock(shared.lock);
    while (true) {
        shared.wake.wait(lock,
                         [&shared] { return shared.stopping || shared.hasFrame || shared.toBegin != XR_NULL_HANDLE; });
        if (shared.stopping) {
            return;
        }
        shared.calling = true;
        if (std::exchange(shared.hasFrame, false)) {
            const FinishedFrame frame = shared.frame;
            lock.unlock();
            const FrameCalls calls = endNow(frame, shared.end);
            lock.lock();
            shared.calls.ended = calls.ended;
            shared.calls.leadMs = calls.leadMs;
        } else {
            XrSession session = std::exchange(shared.toBegin, XR_NULL_HANDLE);
            lock.unlock();
            const XrResult begun = shared.begin(session, nullptr);
            lock.lock();
            shared.calls.begun = begun;
        }
        shared.calling = false;
        if (shared.isIdle()) {
            shared.done.notify_one();
        }
    }
}

}  // namespace dtvr::xr
