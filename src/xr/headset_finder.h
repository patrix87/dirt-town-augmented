// headset_finder.h - looks for a headset: creates the OpenXR instance, which starts the player's VR software, and asks
// it for a headset. Both can take seconds: once on the caller's thread, as the game starts, then on a worker thread of
// its own, which is started the first time it is needed.
// Threads: an instance belongs to one thread at a time. The worker has it while it looks; take() hands it to the render
// thread with the headset it found, and look(), create() and drop() hand it back. So no OpenXR call ever runs beside
// another on the same instance.
#pragma once
#include <atomic>
#include <chrono>
#include <condition_variable>
#include <cstdint>
#include <mutex>
#include <optional>
#include <string>
#include <thread>
#include "xr/connection_state.h"
#include "xr/openxr_d3d12.h"

namespace dtvr::xr {

// The player's VR software, and the headset it has.
struct VrRuntime {
    InstanceHandle instance;
    XrSystemId system = XR_NULL_SYSTEM_ID;
    std::string name;          // as it names itself, such as "SteamVR/OpenXR"
    bool hiddenAreas = false;  // it tells the lenses' hidden areas (XR_KHR_visibility_mask)
    bool clockTimes = false;   // and the processor's clock in its own (XR_KHR_win32_convert_performance_counter_time)
};

class HeadsetFinder {
  public:
    HeadsetFinder() = default;

    ~HeadsetFinder() {
        stop();
    }

    HeadsetFinder(const HeadsetFinder &) = delete;
    HeadsetFinder &operator=(const HeadsetFinder &) = delete;
    HeadsetFinder(HeadsetFinder &&) = delete;
    HeadsetFinder &operator=(HeadsetFinder &&) = delete;

    // Everything here is called on the game's render thread.

    // Creates an instance and asks it for a headset, before it returns: as the game starts, before any other call.
    SearchResult searchNow();

    // On the worker, each once: the instance given, or without one the finder's own, is destroyed, and a new one
    // created and asked; or it is asked again and again; or only destroyed.
    void create(VrRuntime given);
    void look(VrRuntime given);
    void drop(VrRuntime given);

    // Whether the worker has an answer: one atomic load.
    bool hasNews() const {
        return hasNews_.load(std::memory_order_acquire);
    }

    // The answer, once. After it the worker waits for the next call.
    std::optional<SearchResult> takeNews();

    // The VR software and headset found.
    VrRuntime take();

    // The name of the VR software last asked, as it names itself; empty: none answered.
    std::string runtimeName();

    // The game ends: waits for a call the worker is in, which can take the VR software some seconds, and destroys the
    // instance.
    void stop();

  private:
    enum class Job : std::uint8_t {
        none,
        create,
        look,
        drop,
        stop
    };

    void give(Job job, VrRuntime given);
    void run();
    SearchResult createAndFind();
    bool createInstance();
    SearchResult find();
    bool isClosing();

    // The thread's that looks: the worker's once it runs.
    VrRuntime runtime_;
    bool saidLooking_ = false;  // in the log, for this instance

    std::thread worker_;
    std::condition_variable wake_;
    std::mutex lock_;  // of the four below
    Job job_ = Job::none;
    VrRuntime given_;  // with the job
    VrRuntime found_;
    std::optional<SearchResult> news_;
    std::string name_;
    std::atomic<bool> hasNews_ = false;
};

}  // namespace dtvr::xr
