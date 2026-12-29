// fake_headset.cpp - an OpenXR runtime for tests: a headset nobody wears. It has the functions the mod uses, wants
// a picture from the moment it is put on, keeps both eyes still, tells which corner of the pictures its lenses hide,
// refuses a frame's calls out of their order as a runtime does, and lets the test read what was shown. It can come
// late, drop out and close, when the test says so. The OpenXR loader finds it through XR_RUNTIME_JSON.
#include <algorithm>
#include <array>
#include <atomic>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <fstream>
#include <mutex>
#include <numbers>
#include <queue>
#include <span>
#include <string>
#include <string_view>
#include <thread>
#include <utility>
#include <vector>
#include <windows.h>
#include <d3d12.h>
#include <wrl/client.h>
#define XR_USE_PLATFORM_WIN32
#define XR_USE_GRAPHICS_API_D3D12
#include <openxr/openxr.h>
#include <openxr/openxr_platform.h>
#include <openxr/openxr_loader_negotiation.h>
#include "fake_headset/fake_headset.h"

namespace {

using Microsoft::WRL::ComPtr;

constexpr std::uint32_t kImages = 3;
// In frames the mod asks for, up to two for each of the game's: after the fake game has gone from its menu to its map.
constexpr XrTime kUsuallyPutOnAt = 200;
constexpr XrTime kLostAfter = 60;  // tracking, so many frames after it is put on, for some frames
constexpr XrTime kLostFor = 10;
constexpr XrFovf kFov{.angleLeft = -0.9f, .angleRight = 0.8f, .angleUp = 0.85f, .angleDown = -0.85f};
// The left eye of a Valve Index by SteamVR, from the mod's log: 57.0 and 46.5 degrees across, 54.6 upright.
constexpr XrFovf kIndexFov{.angleLeft = -0.9948f, .angleRight = 0.8116f, .angleUp = 0.9529f, .angleDown = -0.9547f};

// A number a variable of the environment gives; `usual` without it.
int numberFrom(const char *variable, int usual) {
    std::array<char, 16> text{};
    const DWORD length = GetEnvironmentVariableA(variable, text.data(), static_cast<DWORD>(text.size()));
    int number = usual;
    if (length < text.size()) {
        std::from_chars(text.data(), text.data() + length, number);
    }
    return number;
}

XrTime putOnAt() {
    static const XrTime time = numberFrom("DTVR_FAKE_PUT_ON", static_cast<int>(kUsuallyPutOnAt));
    return time;
}

bool isPlain() {
    static const bool plain = numberFrom("DTVR_FAKE_PLAIN", 0) != 0;
    return plain;
}

struct Swapchain {
    std::array<ComPtr<ID3D12Resource>, kImages> images;
    std::uint32_t next = 0;
    std::uint32_t released = 0;
};

struct Runtime {
    ComPtr<ID3D12Device> device;
    ComPtr<ID3D12CommandQueue> queue;
    ComPtr<ID3D12Fence> hold;  // with DTVR_FAKE_HOLD_US: what the session's queue waits for after each frame
    UINT64 held = 0;
    std::queue<XrSessionState> states;
    std::vector<Swapchain> swapchains;  // handles are their places, counted from 1
    std::array<XrSwapchain, 2> shown{};
    std::vector<XrCompositionLayerQuad> panels;  // of the last frame
    XrTime time = 1;
    int pictures = 0;
    int wanted = 0;                  // pictures
    int dropped = 0;                 // display periods skipped, with DTVR_FAKE_DROPS
    bool hiddenAreaChanged = false;  // said so, once it was put on
    // A frame's calls go xrWaitFrame, xrBeginFrame, xrEndFrame: a frame waited for and not yet begun, and one begun and
    // not yet ended; and the calls that came out of that order.
    // located: the frame begun last is being drawn, so that its end is the next call to come. On two threads.
    bool waited = false;
    bool begun = false;
    bool located = false;
    int outOfOrder = 0;
    DWORD waitThread = 0;             // xrWaitFrame's
    std::atomic<int> frameCalls = 0;  // xrBeginFrame and xrEndFrame that are running
    bool waiting = false;             // xrWaitFrame is running
    bool ending = false;              // xrEndFrame is

    // Asked for on the thread that looks for the headset and changed by the test on the game's.
    std::mutex lock;
    bool there = numberFrom("DTVR_FAKE_AWAY", 0) == 0;
    bool closing = false;      // the instance's end is to be told
    bool failsNext = false;    // xrEndFrame
    bool sessionOpen = false;  // and none is ended by the headset's going
    bool sessionRuns = false;  // from xrBeginSession to xrEndSession
    bool stopping = false;     // the game was told to call xrEndSession
    bool exits = false;        // the game asked for the session's end
    bool answersExit = true;
    FakeCalls calls;
    std::atomic<int> inside = 0;  // calls on the instance that are running
};

Runtime &runtime() {
    static Runtime instance;
    return instance;
}

// A call on the instance, or one that creates or destroys it: OpenXR wants them one at a time where one destroys, and
// the mod never makes two at once. It takes a little time, as a runtime's does.
class InstanceCall {
  public:
    InstanceCall() {
        const bool beside = runtime_.inside.fetch_add(1) != 0;
        const std::scoped_lock lock(runtime_.lock);
        runtime_.calls.together += beside ? 1 : 0;
    }

    ~InstanceCall() {
        runtime_.inside.fetch_sub(1);
    }

    InstanceCall(const InstanceCall &) = delete;
    InstanceCall &operator=(const InstanceCall &) = delete;
    InstanceCall(InstanceCall &&) = delete;
    InstanceCall &operator=(InstanceCall &&) = delete;

  private:
    Runtime &runtime_ = runtime();
};

// A call that makes, ends or changes something of the session, or that the mod makes on the game's thread only: never
// beside xrBeginFrame or xrEndFrame, which the mod makes on another one.
void noteChange() {
    if (runtime().frameCalls.load() != 0) {
        const std::scoped_lock lock(runtime().lock);
        runtime().calls.together++;
    }
}

// xrBeginFrame or xrEndFrame: one at a time.
class FrameCall {
  public:
    FrameCall() {
        noteChange();
        runtime_.frameCalls.fetch_add(1);
    }

    ~FrameCall() {
        runtime_.frameCalls.fetch_sub(1);
    }

    FrameCall(const FrameCall &) = delete;
    FrameCall &operator=(const FrameCall &) = delete;
    FrameCall(FrameCall &&) = delete;
    FrameCall &operator=(FrameCall &&) = delete;

  private:
    Runtime &runtime_ = runtime();  // here, as making it may throw, which the destructor must not
};

// Any value that is not null does as a handle.
template <class Handle>
Handle handle(std::uintptr_t number) {
    return reinterpret_cast<Handle>(number);  // NOLINT(performance-no-int-to-ptr): made-up handles
}

Swapchain &swapchainOf(XrSwapchain swapchain) {
    return runtime().swapchains.at(reinterpret_cast<std::uintptr_t>(swapchain) - 1);
}

// OpenXR's way to return a list: its length, and the items when there is room.
template <class Item, std::size_t Size>
XrResult giveList(const std::array<Item, Size> &items, std::uint32_t room, std::uint32_t *count, Item *out) {
    *count = static_cast<std::uint32_t>(Size);
    if (room >= Size) {
        std::ranges::copy(items, out);
    }
    return XR_SUCCESS;
}

template <std::size_t Size>
void setText(char (&out)[Size], std::string_view text) {
    out[text.copy(out, Size - 1)] = '\0';
}

XrResult XRAPI_CALL enumerateExtensions(const char * /*layer*/, std::uint32_t room, std::uint32_t *count,
                                        XrExtensionProperties *out) {
    std::array<XrExtensionProperties, 3> extensions{
        {{XR_TYPE_EXTENSION_PROPERTIES}, {XR_TYPE_EXTENSION_PROPERTIES}, {XR_TYPE_EXTENSION_PROPERTIES}}};
    setText(extensions[0].extensionName, XR_KHR_D3D12_ENABLE_EXTENSION_NAME);
    if (isPlain()) {
        return giveList(std::array{extensions[0]}, room, count, out);
    }
    setText(extensions[1].extensionName, XR_KHR_VISIBILITY_MASK_EXTENSION_NAME);
    setText(extensions[2].extensionName, XR_KHR_WIN32_CONVERT_PERFORMANCE_COUNTER_TIME_EXTENSION_NAME);
    return giveList(extensions, room, count, out);
}

XrResult XRAPI_CALL createInstance(const XrInstanceCreateInfo * /*info*/, XrInstance *instance) {
    const InstanceCall call;
    const std::scoped_lock lock(runtime().lock);
    runtime().calls.instances++;
    runtime().closing = false;
    *instance = handle<XrInstance>(1);
    return XR_SUCCESS;
}

XrResult XRAPI_CALL destroyInstance(XrInstance /*instance*/) {
    const InstanceCall call;
    noteChange();
    return XR_SUCCESS;
}

XrResult XRAPI_CALL instanceProperties(XrInstance /*instance*/, XrInstanceProperties *properties) {
    setText(properties->runtimeName, isPlain() ? "Plain XR" : "Fake headset");
    properties->runtimeVersion = 1;
    return XR_SUCCESS;
}

XrResult XRAPI_CALL getSystem(XrInstance /*instance*/, const XrSystemGetInfo * /*info*/, XrSystemId *system) {
    const InstanceCall call;
    const std::scoped_lock lock(runtime().lock);
    if (!runtime().there) {
        return XR_ERROR_FORM_FACTOR_UNAVAILABLE;
    }
    runtime().calls.found++;
    *system = 1;
    return XR_SUCCESS;
}

XrResult XRAPI_CALL systemProperties(XrInstance /*instance*/, XrSystemId /*system*/, XrSystemProperties *properties) {
    setText(properties->systemName, "Fake headset");
    return XR_SUCCESS;
}

// Leaves the graphics card open, as SteamVR sometimes does.
XrResult XRAPI_CALL graphicsRequirements(XrInstance /*instance*/, XrSystemId /*system*/,
                                         XrGraphicsRequirementsD3D12KHR *requirements) {
    requirements->adapterLuid = {};
    requirements->minFeatureLevel = D3D_FEATURE_LEVEL_11_0;
    return XR_SUCCESS;
}

XrResult XRAPI_CALL viewSizes(XrInstance /*instance*/, XrSystemId /*system*/, XrViewConfigurationType /*type*/,
                              std::uint32_t room, std::uint32_t *count, XrViewConfigurationView *out) {
    XrViewConfigurationView view{XR_TYPE_VIEW_CONFIGURATION_VIEW};
    view.recommendedImageRectWidth = fakeEyeSize().width;
    view.recommendedImageRectHeight = fakeEyeSize().height;
    return giveList(std::array{view, view}, room, count, out);
}

XrResult XRAPI_CALL createSession(XrInstance /*instance*/, const XrSessionCreateInfo *info, XrSession *session) {
    const InstanceCall call;
    noteChange();
    const std::scoped_lock lock(runtime().lock);
    if (runtime().sessionOpen) {
        return XR_ERROR_LIMIT_REACHED;
    }
    const auto *graphics = static_cast<const XrGraphicsBindingD3D12KHR *>(info->next);
    runtime().device = graphics->device;
    runtime().queue = graphics->queue;
    runtime().sessionOpen = true;
    runtime().sessionRuns = false;
    runtime().stopping = false;
    runtime().exits = false;
    runtime().calls.sessions++;
    runtime().states = {};
    runtime().waited = false;
    runtime().begun = false;
    runtime().failsNext = false;
    runtime().panels.clear();
    runtime().states.push(XR_SESSION_STATE_IDLE);
    runtime().states.push(XR_SESSION_STATE_READY);
    *session = handle<XrSession>(1);
    return XR_SUCCESS;
}

XrResult XRAPI_CALL destroySession(XrSession /*session*/) {
    const InstanceCall call;
    noteChange();
    const std::scoped_lock lock(runtime().lock);
    runtime().waited = false;
    runtime().begun = false;
    runtime().sessionOpen = false;
    runtime().device.Reset();
    runtime().queue.Reset();
    return XR_SUCCESS;
}

// What the lenses hide of each eye's picture: a triangle in its top left corner, on the plane 1 ahead of the eye.
XrResult XRAPI_CALL visibilityMask(XrSession /*session*/, XrViewConfigurationType /*type*/, std::uint32_t view,
                                   XrVisibilityMaskTypeKHR type, XrVisibilityMaskKHR *mask) {
    constexpr float kSide = 0.5f;
    static const bool index = GetEnvironmentVariableA("DTVR_FAKE_INDEX", nullptr, 0) != 0;
    const float left = std::tan(!index ? kFov.angleLeft : view == 0 ? kIndexFov.angleLeft : -kIndexFov.angleRight);
    const float top = std::tan(index ? kIndexFov.angleUp : kFov.angleUp);
    const std::array<XrVector2f, 3> corners{{{left, top}, {left, top - kSide}, {left + kSide, top}}};
    const std::array<std::uint32_t, 3> indices{0, 1, 2};
    if (type != XR_VISIBILITY_MASK_TYPE_HIDDEN_TRIANGLE_MESH_KHR) {
        return XR_ERROR_VALIDATION_FAILURE;
    }
    static_cast<void>(giveList(corners, mask->vertexCapacityInput, &mask->vertexCountOutput, mask->vertices));
    return giveList(indices, mask->indexCapacityInput, &mask->indexCountOutput, mask->indices);
}

XrResult XRAPI_CALL pollEvent(XrInstance /*instance*/, XrEventDataBuffer *buffer) {
    const InstanceCall call;
    const std::scoped_lock lock(runtime().lock);
    if (std::exchange(runtime().closing, false)) {
        const XrEventDataInstanceLossPending event{
            .type = XR_TYPE_EVENT_DATA_INSTANCE_LOSS_PENDING, .next = nullptr, .lossTime = 0};
        std::memcpy(buffer, &event, sizeof event);
        return XR_SUCCESS;
    }
    if (runtime().states.empty() && runtime().sessionOpen && !isPlain() && runtime().time > putOnAt() &&
        !runtime().hiddenAreaChanged) {
        runtime().hiddenAreaChanged = true;
        const XrEventDataVisibilityMaskChangedKHR event{.type = XR_TYPE_EVENT_DATA_VISIBILITY_MASK_CHANGED_KHR,
                                                        .next = nullptr,
                                                        .session = handle<XrSession>(1),
                                                        .viewConfigurationType =
                                                            XR_VIEW_CONFIGURATION_TYPE_PRIMARY_STEREO,
                                                        .viewIndex = 0};
        std::memcpy(buffer, &event, sizeof event);
        return XR_SUCCESS;
    }
    if (runtime().states.empty()) {
        return XR_EVENT_UNAVAILABLE;
    }
    XrEventDataSessionStateChanged event{XR_TYPE_EVENT_DATA_SESSION_STATE_CHANGED};
    event.session = handle<XrSession>(1);
    event.state = runtime().states.front();
    runtime().states.pop();
    runtime().stopping = runtime().stopping || event.state == XR_SESSION_STATE_STOPPING;
    std::memcpy(buffer, &event, sizeof event);
    return XR_SUCCESS;
}

XrResult XRAPI_CALL beginSession(XrSession /*session*/, const XrSessionBeginInfo * /*info*/) {
    noteChange();
    const std::scoped_lock lock(runtime().lock);
    runtime().sessionRuns = true;
    return XR_SUCCESS;
}

// The states follow as the specification orders them: STOPPING, then, once the game has ended the session, IDLE and
// EXITING.
XrResult XRAPI_CALL requestExit(XrSession /*session*/) {
    const std::scoped_lock lock(runtime().lock);
    if (!runtime().sessionRuns) {
        return XR_ERROR_SESSION_NOT_RUNNING;
    }
    if (runtime().answersExit) {
        runtime().exits = true;
        runtime().states.push(XR_SESSION_STATE_VISIBLE);
        runtime().states.push(XR_SESSION_STATE_SYNCHRONIZED);
        runtime().states.push(XR_SESSION_STATE_STOPPING);
    }
    return XR_SUCCESS;
}

XrResult XRAPI_CALL endSession(XrSession /*session*/) {
    noteChange();
    const std::scoped_lock lock(runtime().lock);
    if (!std::exchange(runtime().stopping, false)) {
        runtime().outOfOrder++;
        return XR_ERROR_SESSION_NOT_STOPPING;
    }
    runtime().sessionRuns = false;
    if (runtime().exits) {
        runtime().states.push(XR_SESSION_STATE_IDLE);
        runtime().states.push(XR_SESSION_STATE_EXITING);
    }
    return XR_SUCCESS;
}

XrResult XRAPI_CALL createSpace(XrSession /*session*/, const XrReferenceSpaceCreateInfo * /*info*/, XrSpace *space) {
    *space = handle<XrSpace>(1);
    return XR_SUCCESS;
}

XrTime nsOf(const LARGE_INTEGER &ticks) {
    constexpr std::int64_t kNsPerSecond = 1'000'000'000;
    LARGE_INTEGER perSecond{};
    QueryPerformanceFrequency(&perSecond);
    return static_cast<XrTime>(static_cast<double>(ticks.QuadPart) * kNsPerSecond /
                               static_cast<double>(perSecond.QuadPart));
}

// The processor's clock, nanoseconds.
XrTime clockNs() {
    LARGE_INTEGER ticks{};
    QueryPerformanceCounter(&ticks);
    return nsOf(ticks);
}

// Until the calls of the game's last frame have come: xrEndFrame for one that was drawn, xrBeginFrame for one that was
// waited for. Half a second at most.
void awaitCalls() {
    constexpr XrTime kMost = 500'000'000;  // nanoseconds
    for (const XrTime until = clockNs() + kMost; clockNs() < until; SwitchToThread()) {
        const std::scoped_lock lock(runtime().lock);
        if (!runtime().waited && !(runtime().begun && runtime().located)) {
            return;
        }
    }
}

// Until the processor's clock says `when`: a timer of Windows' that wakes within a fraction of a millisecond, then
// the rest held, as a headset's runtime wakes the game a little off its refresh.
void waitUntil(XrTime when) {
    constexpr std::int64_t kNsPerTick = 100;  // the timer's unit
    static void *const timer =                // a HANDLE, which is never closed: the process ends with the test
        CreateWaitableTimerExW(nullptr, nullptr, CREATE_WAITABLE_TIMER_HIGH_RESOLUTION, TIMER_ALL_ACCESS);
    const XrTime now = clockNs();
    if (when <= now) {
        return;
    }
    LARGE_INTEGER due{};
    due.QuadPart = -(when - now) / kNsPerTick;  // relative
    if (timer != nullptr && SetWaitableTimer(timer, &due, 0, nullptr, nullptr, FALSE) != FALSE) {
        WaitForSingleObject(timer, INFINITE);
    }
    while (clockNs() < when) {
        YieldProcessor();
    }
}

// By hand, with DTVR_FAKE_WOBBLE=45: a head that turns so many degrees to each side every 6 seconds, and a third of
// that up and down every 4, so that things come into the view and leave it. Still for the first 20 seconds, for a
// script to get into a machine by what the player looks at.
XrQuaternionf headNow() {
    constexpr double kStill = 20.0;  // seconds
    constexpr double kAcross = 6.0;
    constexpr double kUpright = 4.0;
    constexpr double kNsPerSecond = 1e9;
    constexpr double kTurn = 2.0 * std::numbers::pi;
    static const double most = numberFrom("DTVR_FAKE_WOBBLE", 0) * std::numbers::pi / 180.0;
    static const XrTime began = clockNs();
    const double moment = static_cast<double>(clockNs() - began) / kNsPerSecond - kStill;
    if (most == 0.0 || moment <= 0.0) {
        return {.x = 0.0f, .y = 0.0f, .z = 0.0f, .w = 1.0f};
    }
    const double yaw = most * std::sin(moment * kTurn / kAcross) / 2.0;  // half the angles, as a quaternion has them
    const double pitch = most / 3.0 * std::sin(moment * kTurn / kUpright) / 2.0;
    return {.x = static_cast<float>(std::cos(yaw) * std::sin(pitch)),  // about the way up first, then across
            .y = static_cast<float>(std::sin(yaw) * std::cos(pitch)),
            .z = static_cast<float>(-std::sin(yaw) * std::sin(pitch)),
            .w = static_cast<float>(std::cos(yaw) * std::cos(pitch))};
}

XrResult XRAPI_CALL waitFrame(XrSession /*session*/, const XrFrameWaitInfo * /*info*/, XrFrameState *frame) {
    {
        // Twice without xrBeginFrame between: a runtime would hold the second call until the frame is begun, which here
        // never comes.
        const std::scoped_lock lock(runtime().lock);
        runtime().outOfOrder += std::exchange(runtime().waited, true) ? 1 : 0;
        runtime().waitThread = GetCurrentThreadId();
        runtime().calls.waitsBeside += runtime().ending ? 1 : 0;
        runtime().waiting = true;
    }
    // With DTVR_FAKE_DROPS in the environment, once it is put on, every 40th frame comes three periods after the one
    // before, as if two were dropped: for the performance view's count.
    constexpr XrTime kDropEvery = 40;
    constexpr int kDropped = 2;
    static const bool drops = GetEnvironmentVariableA("DTVR_FAKE_DROPS", nullptr, 0) != 0;
    if (drops && runtime().time > putOnAt() && runtime().time % kDropEvery == 0) {
        runtime().time += kDropped;
        runtime().dropped += kDropped;
    }
    // The display times of a 90 Hz headset, one period for each step of the count. With DTVR_FAKE_PACED in the
    // environment, a 90 Hz display in real time: the wait ends at its next refresh, the frame is shown a period later,
    // and a frame that took longer than a period skips refreshes, as a headset drops frames.
    constexpr XrDuration kPeriod = 11'111'111;  // nanoseconds
    static const bool paced = GetEnvironmentVariableA("DTVR_FAKE_PACED", nullptr, 0) != 0;
    // By hand, with DTVR_FAKE_FREE: real time without a wait, so that a frame takes what the game and the mod need.
    static const bool free = GetEnvironmentVariableA("DTVR_FAKE_FREE", nullptr, 0) != 0;
    if (free) {
        frame->predictedDisplayTime = clockNs() + kPeriod;
        runtime().time++;
    } else if (paced) {
        const XrTime refresh = (clockNs() / kPeriod + 1) * kPeriod;
        waitUntil(refresh);
        frame->predictedDisplayTime = refresh + kPeriod;
        runtime().time++;
    } else {
        frame->predictedDisplayTime = runtime().time++ * kPeriod;
    }
    frame->predictedDisplayPeriod = kPeriod;
    {
        const std::scoped_lock lock(runtime().lock);
        runtime().waiting = false;
    }
    frame->shouldRender = runtime().time > putOnAt() ? XR_TRUE : XR_FALSE;
    runtime().wanted += frame->shouldRender == XR_TRUE ? 1 : 0;
    return XR_SUCCESS;
}

XrResult XRAPI_CALL beginFrame(XrSession /*session*/, const XrFrameBeginInfo * /*info*/) {
    const FrameCall call;
    const std::scoped_lock lock(runtime().lock);
    runtime().located = false;
    if (!std::exchange(runtime().waited, false)) {
        runtime().outOfOrder++;
        return XR_ERROR_CALL_ORDER_INVALID;
    }
    if (std::exchange(runtime().begun, true)) {
        runtime().outOfOrder++;
        return XR_FRAME_DISCARDED;  // the frame begun before was never ended
    }
    return XR_SUCCESS;
}

// Both eyes level, side by side, looking ahead or, with DTVR_FAKE_CANT, each turned outwards about the way up.
XrResult XRAPI_CALL locateViews(XrSession /*session*/, const XrViewLocateInfo * /*info*/, XrViewState *state,
                                std::uint32_t /*room*/, std::uint32_t *count, XrView *views) {
    constexpr float kHalfEyeDistance = 0.032f;
    noteChange();
    {
        const std::scoped_lock lock(runtime().lock);
        runtime().located = true;
    }
    *count = 2;
    if (runtime().time > putOnAt() + kLostAfter && runtime().time <= putOnAt() + kLostAfter + kLostFor) {
        state->viewStateFlags = 0;  // and the views mean nothing
        return XR_SUCCESS;
    }
    state->viewStateFlags = XR_VIEW_STATE_ORIENTATION_VALID_BIT | XR_VIEW_STATE_POSITION_VALID_BIT;
    static const float turn = static_cast<float>(numberFrom("DTVR_FAKE_CANT", 0)) * std::numbers::pi_v<float> / 180.0f;
    // As a real headset's: each eye sees farther outwards than to the nose.
    static const bool mirrored = GetEnvironmentVariableA("DTVR_FAKE_MIRRORED", nullptr, 0) != 0;
    static const bool index = GetEnvironmentVariableA("DTVR_FAKE_INDEX", nullptr, 0) != 0;  // by hand: its view
    static const bool wobbles = numberFrom("DTVR_FAKE_WOBBLE", 0) != 0;
    const XrQuaternionf head = headNow();
    for (std::size_t i = 0; i < 2; i++) {
        const std::span<XrView, 2> eyes(views, 2);
        const float half = (i == 0 ? turn : -turn) * 0.5f;  // positive to the left
        eyes[i].pose = {.orientation = {0.0f, std::sin(half), 0.0f, std::cos(half)},
                        .position = {i == 0 ? -kHalfEyeDistance : kHalfEyeDistance, 0.0f, 0.0f}};
        eyes[i].fov = index ? kIndexFov : kFov;
        if ((mirrored || index) && i == 1) {
            eyes[i].fov = {.angleLeft = -eyes[i].fov.angleRight,
                           .angleRight = -eyes[i].fov.angleLeft,
                           .angleUp = eyes[i].fov.angleUp,
                           .angleDown = eyes[i].fov.angleDown};
        }
        if (wobbles) {  // the eyes about the middle of the head, not canted
            const float side = i == 0 ? -kHalfEyeDistance : kHalfEyeDistance;
            eyes[i].pose = {.orientation = head,
                            .position = {side * (1.0f - 2.0f * (head.y * head.y + head.z * head.z)),
                                         side * 2.0f * (head.x * head.y + head.w * head.z),
                                         side * 2.0f * (head.x * head.z - head.w * head.y)}};
        }
    }
    return XR_SUCCESS;
}

XrResult XRAPI_CALL swapchainFormats(XrSession /*session*/, std::uint32_t room, std::uint32_t *count,
                                     std::int64_t *out) {
    if (isPlain()) {
        return giveList(std::array<std::int64_t, 1>{DXGI_FORMAT_R8G8B8A8_UNORM_SRGB}, room, count, out);
    }
    return giveList(std::array<std::int64_t, 2>{DXGI_FORMAT_R8G8B8A8_UNORM_SRGB, DXGI_FORMAT_B8G8R8A8_UNORM_SRGB}, room,
                    count, out);
}

XrResult XRAPI_CALL createSwapchain(XrSession /*session*/, const XrSwapchainCreateInfo *info, XrSwapchain *swapchain) {
    noteChange();
    const D3D12_HEAP_PROPERTIES heap{.Type = D3D12_HEAP_TYPE_DEFAULT,
                                     .CPUPageProperty = D3D12_CPU_PAGE_PROPERTY_UNKNOWN,
                                     .MemoryPoolPreference = D3D12_MEMORY_POOL_UNKNOWN,
                                     .CreationNodeMask = 0,
                                     .VisibleNodeMask = 0};
    D3D12_RESOURCE_DESC image{};
    image.Dimension = D3D12_RESOURCE_DIMENSION_TEXTURE2D;
    image.Width = info->width;
    image.Height = info->height;
    image.DepthOrArraySize = 1;
    image.MipLevels = 1;
    image.Format = static_cast<DXGI_FORMAT>(info->format);
    image.SampleDesc.Count = 1;
    image.Flags = D3D12_RESOURCE_FLAG_ALLOW_RENDER_TARGET;
    Swapchain created;
    for (auto &texture : created.images) {
        if (FAILED(runtime().device->CreateCommittedResource(&heap, D3D12_HEAP_FLAG_NONE, &image,
                                                             D3D12_RESOURCE_STATE_RENDER_TARGET, nullptr,
                                                             IID_PPV_ARGS(&texture)))) {
            return XR_ERROR_RUNTIME_FAILURE;
        }
    }
    runtime().swapchains.push_back(std::move(created));
    *swapchain = handle<XrSwapchain>(runtime().swapchains.size());
    return XR_SUCCESS;
}

XrResult XRAPI_CALL swapchainImages(XrSwapchain swapchain, std::uint32_t room, std::uint32_t *count,
                                    XrSwapchainImageBaseHeader *out) {
    *count = kImages;
    const std::span images(reinterpret_cast<XrSwapchainImageD3D12KHR *>(out), room);
    for (std::size_t i = 0; i < images.size(); i++) {
        images[i].texture = swapchainOf(swapchain).images.at(i).Get();
    }
    return XR_SUCCESS;
}

XrResult XRAPI_CALL acquireImage(XrSwapchain swapchain, const XrSwapchainImageAcquireInfo * /*info*/,
                                 std::uint32_t *index) {
    noteChange();
    *index = swapchainOf(swapchain).next;
    return XR_SUCCESS;
}

XrResult XRAPI_CALL waitImage(XrSwapchain /*swapchain*/, const XrSwapchainImageWaitInfo * /*info*/) {
    return XR_SUCCESS;
}

XrResult XRAPI_CALL releaseImage(XrSwapchain swapchain, const XrSwapchainImageReleaseInfo * /*info*/) {
    noteChange();
    Swapchain &images = swapchainOf(swapchain);
    images.released = std::exchange(images.next, (images.next + 1) % kImages);
    return XR_SUCCESS;
}

bool showEyes(const XrCompositionLayerProjection &layer) {
    const std::span views(layer.views, layer.viewCount);
    if (layer.type != XR_TYPE_COMPOSITION_LAYER_PROJECTION || views.size() != runtime().shown.size()) {
        return false;
    }
    for (std::size_t i = 0; i < views.size(); i++) {
        runtime().shown.at(i) = views[i].subImage.swapchain;
    }
    runtime().pictures++;
    return true;
}

void writeEyesWhenAsked();  // below, with what reads the pictures

// The time SteamVR's takes, held, as it works for it.
void takeTimeToEnd() {
    constexpr XrTime kNsPerMicrosecond = 1000;
    static const XrTime takes = numberFrom("DTVR_FAKE_END_US", 0) * kNsPerMicrosecond;
    static const int hangsFrom = numberFrom("DTVR_FAKE_HANGS", 0);
    if (hangsFrom != 0 && runtime().time >= hangsFrom) {
        Sleep(INFINITE);
    }
    if (takes == 0) {
        return;
    }
    for (const XrTime until = clockNs() + takes; clockNs() < until;) {
        YieldProcessor();
    }
}

// By hand, with DTVR_FAKE_HOLD_US=3000: as SteamVR's, it puts a wait on the session's queue with each frame it is
// given, which the graphics card ends so many microseconds later, when the processor signals the fence: whatever comes
// on that queue meanwhile is held. Under the runtime's lock.
void holdQueue() {
    constexpr XrTime kNsPerMicrosecond = 1000;
    static const XrTime holds = numberFrom("DTVR_FAKE_HOLD_US", 0) * kNsPerMicrosecond;
    Runtime &headset = runtime();
    if (holds == 0 || !headset.queue || !headset.device) {
        return;
    }
    if (!headset.hold &&
        FAILED(headset.device->CreateFence(headset.held, D3D12_FENCE_FLAG_NONE, IID_PPV_ARGS(&headset.hold)))) {
        return;
    }
    const UINT64 value = headset.held + 1;
    if (FAILED(headset.queue->Wait(headset.hold.Get(), value))) {
        return;
    }
    headset.held = value;
    std::thread([fence = headset.hold, value, until = clockNs() + holds] {
        while (clockNs() < until) {
            YieldProcessor();
        }
        static_cast<void>(fence->Signal(value));
    }).detach();
}

XrResult XRAPI_CALL endFrame(XrSession /*session*/, const XrFrameEndInfo *info) {
    const FrameCall call;
    {
        const std::scoped_lock lock(runtime().lock);
        runtime().calls.waitsBeside += runtime().waiting ? 1 : 0;
        runtime().ending = true;
    }
    takeTimeToEnd();
    const std::scoped_lock lock(runtime().lock);
    runtime().ending = false;
    runtime().calls.handedOver += GetCurrentThreadId() != runtime().waitThread ? 1 : 0;
    if (!std::exchange(runtime().begun, false)) {
        runtime().outOfOrder++;
        return XR_ERROR_CALL_ORDER_INVALID;
    }
    if (std::exchange(runtime().failsNext, false)) {
        return XR_ERROR_RUNTIME_FAILURE;
    }
    runtime().panels.clear();
    for (const XrCompositionLayerBaseHeader *layer : std::span(info->layers, info->layerCount)) {
        if (layer->type == XR_TYPE_COMPOSITION_LAYER_QUAD) {
            runtime().panels.push_back(*reinterpret_cast<const XrCompositionLayerQuad *>(layer));
        } else if (!showEyes(*reinterpret_cast<const XrCompositionLayerProjection *>(layer))) {
            return XR_ERROR_LAYER_INVALID;
        }
    }
    writeEyesWhenAsked();
    holdQueue();
    return XR_SUCCESS;
}

// The processor's clock is the headset's.
XrResult XRAPI_CALL clockToTime(XrInstance /*instance*/, const LARGE_INTEGER *ticks, XrTime *time) {
    *time = nsOf(*ticks);
    return XR_SUCCESS;
}

// For every function that destroys or ends something and has nothing to say.
XrResult XRAPI_CALL finish(void * /*object*/) {
    noteChange();
    return XR_SUCCESS;
}

XrResult XRAPI_CALL resultToString(XrInstance /*instance*/, XrResult /*result*/, char *out) {
    *out = '\0';
    return XR_SUCCESS;
}

XrResult XRAPI_CALL getFunction(XrInstance instance, const char *name, PFN_xrVoidFunction *function);

template <class Function>
PFN_xrVoidFunction any(Function *function) {
    return reinterpret_cast<PFN_xrVoidFunction>(function);
}

const auto &functions() {
    static const std::array list{
        std::pair{std::string_view("xrGetInstanceProcAddr"), any(&getFunction)},
        std::pair{std::string_view("xrEnumerateInstanceExtensionProperties"), any(&enumerateExtensions)},
        std::pair{std::string_view("xrCreateInstance"), any(&createInstance)},
        std::pair{std::string_view("xrDestroyInstance"), any(&destroyInstance)},
        std::pair{std::string_view("xrGetInstanceProperties"), any(&instanceProperties)},
        std::pair{std::string_view("xrGetSystem"), any(&getSystem)},
        std::pair{std::string_view("xrGetSystemProperties"), any(&systemProperties)},
        std::pair{std::string_view("xrGetD3D12GraphicsRequirementsKHR"), any(&graphicsRequirements)},
        std::pair{std::string_view("xrEnumerateViewConfigurationViews"), any(&viewSizes)},
        std::pair{std::string_view("xrCreateSession"), any(&createSession)},
        std::pair{std::string_view("xrDestroySession"), any(&destroySession)},
        std::pair{std::string_view("xrGetVisibilityMaskKHR"), any(&visibilityMask)},
        std::pair{std::string_view("xrConvertWin32PerformanceCounterToTimeKHR"), any(&clockToTime)},
        std::pair{std::string_view("xrPollEvent"), any(&pollEvent)},
        std::pair{std::string_view("xrBeginSession"), any(&beginSession)},
        std::pair{std::string_view("xrRequestExitSession"), any(&requestExit)},
        std::pair{std::string_view("xrEndSession"), any(&endSession)},
        std::pair{std::string_view("xrCreateReferenceSpace"), any(&createSpace)},
        std::pair{std::string_view("xrDestroySpace"), any(&finish)},
        std::pair{std::string_view("xrWaitFrame"), any(&waitFrame)},
        std::pair{std::string_view("xrBeginFrame"), any(&beginFrame)},
        std::pair{std::string_view("xrLocateViews"), any(&locateViews)},
        std::pair{std::string_view("xrEnumerateSwapchainFormats"), any(&swapchainFormats)},
        std::pair{std::string_view("xrCreateSwapchain"), any(&createSwapchain)},
        std::pair{std::string_view("xrDestroySwapchain"), any(&finish)},
        std::pair{std::string_view("xrEnumerateSwapchainImages"), any(&swapchainImages)},
        std::pair{std::string_view("xrAcquireSwapchainImage"), any(&acquireImage)},
        std::pair{std::string_view("xrWaitSwapchainImage"), any(&waitImage)},
        std::pair{std::string_view("xrReleaseSwapchainImage"), any(&releaseImage)},
        std::pair{std::string_view("xrEndFrame"), any(&endFrame)},
        std::pair{std::string_view("xrResultToString"), any(&resultToString)},
    };
    return list;
}

XrResult XRAPI_CALL getFunction(XrInstance /*instance*/, const char *name, PFN_xrVoidFunction *function) {
    const auto found =
        std::ranges::find(functions(), std::string_view(name), &std::pair<std::string_view, PFN_xrVoidFunction>::first);
    *function = found == functions().end() ? nullptr : found->second;
    return *function == nullptr ? XR_ERROR_FUNCTION_UNSUPPORTED : XR_SUCCESS;
}

// With red in the lowest byte, from one with blue there.
std::uint32_t swapRedAndBlue(std::uint32_t pixel) {
    constexpr std::uint32_t kGreenAndAlpha = 0xFF00FF00;
    constexpr std::uint32_t kLowest = 0xFF;
    constexpr unsigned int kToThird = 16;  // bits
    return (pixel & kGreenAndAlpha) | ((pixel & kLowest) << kToThird) | ((pixel >> kToThird) & kLowest);
}

// A picture as last shown: its pixels row by row from the top, with red in the lowest byte.
struct Picture {
    std::vector<std::uint32_t> pixels;
    std::size_t width = 0;
    std::size_t height = 0;
};

// Copies the image into memory the processor can read, and waits for it. Without pixels when that fails.
Picture shownPicture(const Swapchain &swapchain) {
    const Runtime &headset = runtime();
    ID3D12Resource *image = swapchain.images.at(swapchain.released).Get();
    const D3D12_RESOURCE_DESC description = image->GetDesc();
    D3D12_PLACED_SUBRESOURCE_FOOTPRINT layout{};
    UINT64 size = 0;
    headset.device->GetCopyableFootprints(&description, 0, 1, 0, &layout, nullptr, nullptr, &size);

    const D3D12_HEAP_PROPERTIES heap{.Type = D3D12_HEAP_TYPE_READBACK,
                                     .CPUPageProperty = D3D12_CPU_PAGE_PROPERTY_UNKNOWN,
                                     .MemoryPoolPreference = D3D12_MEMORY_POOL_UNKNOWN,
                                     .CreationNodeMask = 0,
                                     .VisibleNodeMask = 0};
    D3D12_RESOURCE_DESC buffer{};
    buffer.Dimension = D3D12_RESOURCE_DIMENSION_BUFFER;
    buffer.Width = size;
    buffer.Height = 1;
    buffer.DepthOrArraySize = 1;
    buffer.MipLevels = 1;
    buffer.SampleDesc.Count = 1;
    buffer.Layout = D3D12_TEXTURE_LAYOUT_ROW_MAJOR;
    ComPtr<ID3D12Resource> readable;
    ComPtr<ID3D12CommandAllocator> allocator;
    ComPtr<ID3D12GraphicsCommandList> list;
    ComPtr<ID3D12Fence> fence;
    if (FAILED(headset.device->CreateCommittedResource(
            &heap, D3D12_HEAP_FLAG_NONE, &buffer, D3D12_RESOURCE_STATE_COPY_DEST, nullptr, IID_PPV_ARGS(&readable))) ||
        FAILED(headset.device->CreateCommandAllocator(D3D12_COMMAND_LIST_TYPE_DIRECT, IID_PPV_ARGS(&allocator))) ||
        FAILED(headset.device->CreateCommandList(0, D3D12_COMMAND_LIST_TYPE_DIRECT, allocator.Get(), nullptr,
                                                 IID_PPV_ARGS(&list))) ||
        FAILED(headset.device->CreateFence(0, D3D12_FENCE_FLAG_NONE, IID_PPV_ARGS(&fence)))) {
        return {};
    }
    D3D12_RESOURCE_BARRIER barrier{};
    barrier.Type = D3D12_RESOURCE_BARRIER_TYPE_TRANSITION;
    barrier.Transition = {.pResource = image,
                          .Subresource = D3D12_RESOURCE_BARRIER_ALL_SUBRESOURCES,
                          .StateBefore = D3D12_RESOURCE_STATE_RENDER_TARGET,
                          .StateAfter = D3D12_RESOURCE_STATE_COPY_SOURCE};
    list->ResourceBarrier(1, &barrier);
    const D3D12_TEXTURE_COPY_LOCATION from{
        .pResource = image, .Type = D3D12_TEXTURE_COPY_TYPE_SUBRESOURCE_INDEX, .SubresourceIndex = 0};
    const D3D12_TEXTURE_COPY_LOCATION into{
        .pResource = readable.Get(), .Type = D3D12_TEXTURE_COPY_TYPE_PLACED_FOOTPRINT, .PlacedFootprint = layout};
    list->CopyTextureRegion(&into, 0, 0, 0, &from, nullptr);
    std::swap(barrier.Transition.StateBefore, barrier.Transition.StateAfter);
    list->ResourceBarrier(1, &barrier);
    if (FAILED(list->Close())) {
        return {};
    }
    const std::array<ID3D12CommandList *, 1> lists{list.Get()};
    headset.queue->ExecuteCommandLists(static_cast<UINT>(lists.size()), lists.data());
    void *memory = nullptr;
    Picture picture{.pixels = {}, .width = static_cast<std::size_t>(description.Width), .height = description.Height};
    if (SUCCEEDED(headset.queue->Signal(fence.Get(), 1)) && SUCCEEDED(fence->SetEventOnCompletion(1, nullptr)) &&
        SUCCEEDED(readable->Map(0, nullptr, &memory))) {
        picture.pixels.resize(picture.width * picture.height);
        for (std::size_t row = 0; row < picture.height; row++) {
            std::memcpy(&picture.pixels.at(row * picture.width),
                        static_cast<const std::byte *>(memory) + row * layout.Footprint.RowPitch,
                        picture.width * sizeof(std::uint32_t));
        }
        readable->Unmap(0, nullptr);
    }
    if (description.Format == DXGI_FORMAT_B8G8R8A8_UNORM_SRGB) {
        std::ranges::transform(picture.pixels, picture.pixels.begin(), swapRedAndBlue);
    }
    return picture;
}

// middle: the pixel in the middle of the image, not its top left one. 0 without a picture.
std::uint32_t shownPixel(const Swapchain &swapchain, bool middle = false) {
    const Picture picture = shownPicture(swapchain);
    const std::size_t place = middle ? (picture.height / 2) * picture.width + picture.width / 2 : 0;
    return picture.pixels.empty() ? 0 : picture.pixels.at(place);
}

// Writes both eyes' pictures as last shown to a file, one after the other: the width and the height, 32 bits each, then
// the pixels.
void writeEyes(const char *path) {
    std::ofstream file(path, std::ios::binary);
    for (auto *const eye : runtime().shown) {
        const Picture picture = shownPicture(swapchainOf(eye));
        const std::array<std::uint32_t, 2> size{static_cast<std::uint32_t>(picture.width),
                                                static_cast<std::uint32_t>(picture.height)};
        file.write(reinterpret_cast<const char *>(size.data()), sizeof size);
        file.write(reinterpret_cast<const char *>(picture.pixels.data()),
                   static_cast<std::streamsize>(picture.pixels.size() * sizeof(std::uint32_t)));
    }
}

// By hand, with DTVR_FAKE_LOOK=<a file>: writes the eyes there each time another program sets the event of that name,
// as the script that measures the real game does once it has measured. Under the runtime's lock.
void writeEyesWhenAsked() {
    static const std::string path = [] {
        std::array<char, MAX_PATH> text{};
        const DWORD length = GetEnvironmentVariableA("DTVR_FAKE_LOOK", text.data(), static_cast<DWORD>(text.size()));
        return length < text.size() ? std::string(text.data(), length) : std::string();
    }();
    if (path.empty()) {
        return;
    }
    static void *const asked = CreateEventW(nullptr, FALSE, FALSE, L"DtvrFakeHeadsetLook");
    if (asked != nullptr && WaitForSingleObject(asked, 0) == WAIT_OBJECT_0) {
        writeEyes(path.c_str());
    }
}

}  // namespace

extern "C" __declspec(dllexport) XrResult XRAPI_CALL
xrNegotiateLoaderRuntimeInterface(const XrNegotiateLoaderInfo * /*loader*/, XrNegotiateRuntimeRequest *request) {
    // The loader unloads its runtime with each instance: what was counted and shown stays for the test all the same.
    HMODULE self = nullptr;
    GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_PIN,
                       reinterpret_cast<const wchar_t *>(&getFunction), &self);
    request->runtimeInterfaceVersion = XR_CURRENT_LOADER_RUNTIME_VERSION;
    // NOLINTNEXTLINE(bugprone-signed-bitwise): inside OpenXR's version macro
    request->runtimeApiVersion = XR_CURRENT_API_VERSION;
    request->getInstanceProcAddr = &getFunction;
    return XR_SUCCESS;
}

void fakeHeadsetPlug(bool there) {
    const std::scoped_lock lock(runtime().lock);
    runtime().there = there;
}

void fakeHeadsetEnd(FakeEnd how) {
    const std::scoped_lock lock(runtime().lock);
    if (how == FakeEnd::lost) {
        runtime().states.push(XR_SESSION_STATE_LOSS_PENDING);
    } else if (how == FakeEnd::failingCall) {
        runtime().failsNext = true;
    } else {
        runtime().closing = true;
    }
}

void fakeHeadsetAnswersExit(bool answers) {
    const std::scoped_lock lock(runtime().lock);
    runtime().answersExit = answers;
}

void fakeHeadsetCalls(FakeCalls *calls) {
    const std::scoped_lock lock(runtime().lock);
    *calls = runtime().calls;
    calls->open = runtime().sessionOpen;
}

int fakeHeadsetPictures() {
    awaitCalls();
    return runtime().pictures;
}

extern "C" int fakeHeadsetMissed() {
    awaitCalls();
    return runtime().wanted - runtime().pictures;
}

std::uint32_t fakeHeadsetPixel(int eye) {
    awaitCalls();
    return shownPixel(swapchainOf(runtime().shown.at(static_cast<std::size_t>(eye))));
}

std::uint32_t fakeHeadsetMiddlePixel(int eye) {
    awaitCalls();
    return shownPixel(swapchainOf(runtime().shown.at(static_cast<std::size_t>(eye))), true);
}

int fakeHeadsetPicture(int eye, std::uint32_t *pixels, int room) {
    awaitCalls();
    const Picture picture = shownPicture(swapchainOf(runtime().shown.at(static_cast<std::size_t>(eye))));
    if (picture.pixels.size() <= static_cast<std::size_t>(room)) {
        std::ranges::copy(picture.pixels, pixels);
    }
    return static_cast<int>(picture.pixels.size());
}

int fakeHeadsetPanelPicture(int index, std::uint32_t *pixels, int room, int *width) {
    awaitCalls();
    const XrCompositionLayerQuad &shown = runtime().panels.at(static_cast<std::size_t>(index));
    const Picture picture = shownPicture(swapchainOf(shown.subImage.swapchain));
    if (picture.pixels.size() <= static_cast<std::size_t>(room)) {
        std::ranges::copy(picture.pixels, pixels);
    }
    *width = static_cast<int>(picture.width);
    return static_cast<int>(picture.pixels.size());
}

int fakeHeadsetDropped() {
    return runtime().dropped;
}

int fakeHeadsetOutOfOrder() {
    awaitCalls();
    return runtime().outOfOrder;
}

int fakeHeadsetFrameState() {
    awaitCalls();
    const std::scoped_lock lock(runtime().lock);
    return runtime().begun ? 2 : (runtime().waited ? 1 : 0);
}

int fakeHeadsetPanels() {
    awaitCalls();
    return static_cast<int>(runtime().panels.size());
}

void fakeHeadsetPanel(int index, FakePanel *panel) {
    awaitCalls();
    const XrCompositionLayerQuad &shown = runtime().panels.at(static_cast<std::size_t>(index));
    *panel = {.x = shown.pose.position.x,
              .y = shown.pose.position.y,
              .z = shown.pose.position.z,
              .width = shown.size.width,
              .height = shown.size.height,
              .pixel = shownPixel(swapchainOf(shown.subImage.swapchain)),
              .middle = shownPixel(swapchainOf(shown.subImage.swapchain), true)};
}
