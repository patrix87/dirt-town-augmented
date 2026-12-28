// headset_finder.cpp - creating the OpenXR instance and asking it for a headset, on the worker thread or, once, at
// start.
#include "xr/headset_finder.h"
#include <algorithm>
#include <array>
#include <charconv>
#include <string_view>
#include <system_error>
#include <utility>
#include <vector>
#include "mod/log.h"
#include "xr/openxr_check.h"
#include "dtvr_version.h"  // DTVR_PRODUCT_NAME, written by CMake

namespace dtvr::xr {
namespace {

// How often a living instance is asked for a headset: two seconds, or less for the tests (DTVR_LOOK_EVERY_MS in the
// environment), whose game lasts seconds.
std::chrono::milliseconds lookEvery() {
    constexpr std::chrono::milliseconds kUsual{2000};
    std::array<char, 16> text{};
    const DWORD length = GetEnvironmentVariableA("DTVR_LOOK_EVERY_MS", text.data(), static_cast<DWORD>(text.size()));
    int every = 0;
    if (length == 0 || length >= text.size() ||
        std::from_chars(text.data(), text.data() + length, every).ec != std::errc() || every <= 0) {
        return kUsual;
    }
    return std::chrono::milliseconds(every);
}

// Whether the OpenXR runtime has an extension; asked before there is an instance.
bool runtimeOffers(const char *extension) {
    std::uint32_t count = 0;
    if (XR_FAILED(xrEnumerateInstanceExtensionProperties(nullptr, 0, &count, nullptr)) || count == 0) {
        return false;
    }
    std::vector<XrExtensionProperties> offered(count, {XR_TYPE_EXTENSION_PROPERTIES});
    if (XR_FAILED(xrEnumerateInstanceExtensionProperties(nullptr, count, &count, offered.data()))) {
        return false;
    }
    offered.resize(std::min<std::size_t>(count, offered.size()));
    return std::ranges::any_of(offered, [extension](const XrExtensionProperties &properties) {
        return std::string_view(properties.extensionName) == extension;
    });
}

}  // namespace

SearchResult HeadsetFinder::searchNow() {
    const SearchResult result = createAndFind();
    const std::scoped_lock lock(lock_);
    name_ = runtime_.name;
    if (result == SearchResult::found) {
        found_ = std::move(runtime_);
        runtime_ = {};
    }
    return result;
}

void HeadsetFinder::create(VrRuntime given) {
    give(Job::create, std::move(given));
}

void HeadsetFinder::look(VrRuntime given) {
    give(Job::look, std::move(given));
}

void HeadsetFinder::drop(VrRuntime given) {
    if (!worker_.joinable() && !given.instance) {
        runtime_ = {};  // as the game starts: nothing, or an instance that has no headset for games
        return;
    }
    give(Job::drop, std::move(given));
}

void HeadsetFinder::give(Job job, VrRuntime given) {
    {
        const std::scoped_lock lock(lock_);
        job_ = job;
        // An answer that came since the last frame is of before: its instance goes back with the job.
        if (VrRuntime back = given.instance ? std::move(given) : std::exchange(found_, {}); back.instance) {
            given_ = std::move(back);  // else one given with a job the worker has not begun stays given
        }
        news_.reset();
        hasNews_.store(false, std::memory_order_relaxed);
    }
    if (worker_.joinable()) {
        wake_.notify_one();
        return;
    }
    try {
        worker_ = std::thread([this] { run(); });
    } catch (const std::system_error &error) {  // the one way the library tells that Windows gives no thread
        log::info("headset: no thread to look for one ({})", error.what());
        const std::scoped_lock lock(lock_);
        job_ = Job::none;
        news_ = SearchResult::noRuntime;
        hasNews_.store(true, std::memory_order_release);
    }
}

std::optional<SearchResult> HeadsetFinder::takeNews() {
    const std::scoped_lock lock(lock_);
    hasNews_.store(false, std::memory_order_relaxed);
    return std::exchange(news_, std::nullopt);
}

VrRuntime HeadsetFinder::take() {
    const std::scoped_lock lock(lock_);
    return std::exchange(found_, {});
}

std::string HeadsetFinder::runtimeName() {
    const std::scoped_lock lock(lock_);
    return name_;
}

void HeadsetFinder::stop() {
    if (worker_.joinable()) {
        {
            const std::scoped_lock lock(lock_);
            job_ = Job::stop;
        }
        wake_.notify_one();
        worker_.join();
    }
    found_ = {};
    given_ = {};
    runtime_ = {};
}

// The worker thread: waits for a job; while it looks, asks for a headset at every timeout. The lock is never held
// during an OpenXR call.
void HeadsetFinder::run() {
    const std::chrono::milliseconds every = lookEvery();
    const auto hasJob = [this] {
        return job_ != Job::none;
    };
    bool looking = false;
    std::unique_lock lock(lock_);
    while (true) {
        if (looking) {
            wake_.wait_for(lock, every, hasJob);
        } else {
            wake_.wait(lock, hasJob);
        }
        const Job job = std::exchange(job_, Job::none);
        if (job == Job::stop) {
            return;
        }
        VrRuntime given = std::exchange(given_, {});
        lock.unlock();
        if (given.instance) {
            runtime_ = std::move(given);
            saidLooking_ = false;
        }
        std::optional<SearchResult> result;
        if (job == Job::create) {
            result = createAndFind();
        } else if (job == Job::drop) {
            runtime_ = {};
            looking = false;
        } else if (job == Job::look) {
            looking = true;  // from the next timeout on: a headset that has just dropped out is given a moment
            if (!std::exchange(saidLooking_, true)) {
                log::info("headset: {} is asked for one every {} ms", runtime_.name, every.count());
            }
        } else if (const SearchResult again = find(); again != SearchResult::absent) {
            result = again;
        }
        lock.lock();
        if (!result) {
            continue;
        }
        looking = false;
        if (job_ != Job::none) {
            continue;  // the player's key, or the end of the game, came meanwhile: this answer is of before
        }
        name_ = runtime_.name;
        if (*result == SearchResult::found) {
            found_ = std::exchange(runtime_, {});
        }
        news_ = result;
        hasNews_.store(true, std::memory_order_release);
    }
}

SearchResult HeadsetFinder::createAndFind() {
    runtime_ = {};  // the loader allows one instance at a time
    saidLooking_ = false;
    return createInstance() ? find() : SearchResult::noRuntime;
}

bool HeadsetFinder::createInstance() {
    // The lenses' hidden area is asked for only where the runtime knows it.
    const bool hiddenAreas = runtimeOffers(XR_KHR_VISIBILITY_MASK_EXTENSION_NAME);
    // Called only while the frames are measured.
    const bool clockTimes = runtimeOffers(XR_KHR_WIN32_CONVERT_PERFORMANCE_COUNTER_TIME_EXTENSION_NAME);
    std::array<const char *, 3> extensions{XR_KHR_D3D12_ENABLE_EXTENSION_NAME};
    std::uint32_t count = 1;
    if (hiddenAreas) {
        extensions.at(count++) = XR_KHR_VISIBILITY_MASK_EXTENSION_NAME;
    }
    if (clockTimes) {
        extensions.at(count++) = XR_KHR_WIN32_CONVERT_PERFORMANCE_COUNTER_TIME_EXTENSION_NAME;
    }
    // NOLINTNEXTLINE(bugprone-signed-bitwise): inside OpenXR's version macro
    constexpr XrVersion kOpenXr10 = XR_API_VERSION_1_0;  // every runtime has 1.0
    XrInstanceCreateInfo info{XR_TYPE_INSTANCE_CREATE_INFO};
    info.applicationInfo = {.applicationName = DTVR_PRODUCT_NAME,
                            .applicationVersion = 1,
                            .engineName = "Dirt Town",
                            .engineVersion = 1,
                            .apiVersion = kOpenXr10};
    info.enabledExtensionCount = count;
    info.enabledExtensionNames = extensions.data();
    XrInstance instance = XR_NULL_HANDLE;
    if (!check(XR_NULL_HANDLE, xrCreateInstance(&info, &instance),
               "xrCreateInstance (is SteamVR or another OpenXR runtime set up?)")) {
        return false;
    }
    runtime_.instance.reset(instance);
    runtime_.hiddenAreas = hiddenAreas;
    runtime_.clockTimes = clockTimes;
    XrInstanceProperties properties{XR_TYPE_INSTANCE_PROPERTIES};
    if (check(instance, xrGetInstanceProperties(instance, &properties), "xrGetInstanceProperties")) {
        runtime_.name = properties.runtimeName;
        log::info("headset: OpenXR runtime {} {}.{}.{}", properties.runtimeName,
                  XR_VERSION_MAJOR(properties.runtimeVersion), XR_VERSION_MINOR(properties.runtimeVersion),
                  XR_VERSION_PATCH(properties.runtimeVersion));
    }
    if (!hiddenAreas) {
        log::write("headset: the runtime does not tell the lenses' hidden area; all of each picture is drawn");
    }
    return true;
}

// Asks the instance for a headset. Its answer that there is none now is no error, and is not logged each time.
SearchResult HeadsetFinder::find() {
    XrInstance instance = runtime_.instance.get();
    if (isClosing()) {
        log::write("headset: the OpenXR runtime is closing");
        runtime_.instance.reset();
        return SearchResult::instanceLost;
    }
    const XrSystemGetInfo info{
        .type = XR_TYPE_SYSTEM_GET_INFO, .next = nullptr, .formFactor = XR_FORM_FACTOR_HEAD_MOUNTED_DISPLAY};
    const XrResult result = xrGetSystem(instance, &info, &runtime_.system);
    if (result == XR_ERROR_FORM_FACTOR_UNAVAILABLE) {
        return SearchResult::absent;
    }
    if (!check(instance, result, "xrGetSystem (is the headset connected?)")) {
        if (result == XR_ERROR_INSTANCE_LOST) {
            runtime_.instance.reset();
            return SearchResult::instanceLost;
        }
        return result == XR_ERROR_FORM_FACTOR_UNSUPPORTED ? SearchResult::neverHere : SearchResult::failed;
    }
    XrSystemProperties properties{XR_TYPE_SYSTEM_PROPERTIES};
    if (check(instance, xrGetSystemProperties(instance, runtime_.system, &properties), "xrGetSystemProperties")) {
        log::info("headset: {}", properties.systemName);
    }
    return SearchResult::found;
}

// The instance's events while it has no session: only its end counts, and what is left of an earlier session goes.
bool HeadsetFinder::isClosing() {
    XrEventDataBuffer event{XR_TYPE_EVENT_DATA_BUFFER};
    XrResult result = xrPollEvent(runtime_.instance.get(), &event);
    while (result == XR_SUCCESS) {
        if (event.type == XR_TYPE_EVENT_DATA_INSTANCE_LOSS_PENDING) {
            return true;
        }
        event = {XR_TYPE_EVENT_DATA_BUFFER};
        result = xrPollEvent(runtime_.instance.get(), &event);
    }
    return result == XR_ERROR_INSTANCE_LOST;
}

}  // namespace dtvr::xr
