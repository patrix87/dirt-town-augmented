// headset.cpp - starting and ending the OpenXR session, and following its state.
#include "xr/headset.h"
#include <algorithm>
#include <array>
#include <string_view>
#include <utility>
#include <wrl/client.h>
#include "mod/log.h"
#include "xr/openxr_check.h"

namespace dtvr::xr {

namespace {

// What an error says of the VR software: XR_ERROR_RUNTIME_UNAVAILABLE is what some runtimes answer once they are gone.
bool isInstanceLost(XrResult error) {
    return error == XR_ERROR_INSTANCE_LOST || error == XR_ERROR_RUNTIME_UNAVAILABLE;
}

// The states' names, for the log: which ones a headset taken off and put on again goes through differs from one VR
// software to another.
std::string_view stateName(XrSessionState state) {
    switch (state) {
        case XR_SESSION_STATE_IDLE:
            return "idle";
        case XR_SESSION_STATE_READY:
            return "ready";
        case XR_SESSION_STATE_SYNCHRONIZED:
            return "synchronized, not shown";
        case XR_SESSION_STATE_VISIBLE:
            return "visible";
        case XR_SESSION_STATE_FOCUSED:
            return "focused";
        case XR_SESSION_STATE_STOPPING:
            return "stopping";
        case XR_SESSION_STATE_LOSS_PENDING:
            return "about to be lost";
        case XR_SESSION_STATE_EXITING:
            return "exiting";
        default:
            return "unknown";
    }
}

}  // namespace

bool Headset::check(XrResult result, const char *call) {
    if (XR_FAILED(result)) {
        lastError_ = result;
    }
    return xr::check(runtime_.instance.get(), result, call);
}

SessionResult Headset::open(VrRuntime runtime, ID3D12CommandQueue *queue) {
    runtime_ = std::move(runtime);
    ended_.reset();
    lastError_ = XR_SUCCESS;
    Microsoft::WRL::ComPtr<ID3D12Device> device;
    if (FAILED(queue->GetDevice(IID_PPV_ARGS(&device)))) {
        log::write("headset: the game's queue has no device");
        return SessionResult::failed;
    }
    const SessionResult card = checkGraphicsCard(device.Get());
    if (card != SessionResult::open) {
        return card;
    }
    createQueue(device.Get());
    if (openWith(device.Get(), queue)) {
        startHandingOver();
        return SessionResult::open;
    }
    closeSession();
    if (lastError_ == XR_ERROR_GRAPHICS_DEVICE_INVALID) {
        log::write("headset: it cannot show pictures from the graphics card the game draws with");
        return SessionResult::otherCard;
    }
    return isInstanceLost(lastError_) ? SessionResult::instanceLost : SessionResult::failed;
}

// The session's own queue, on the game's device: what the VR software puts on it waits beside the game's work, not
// before it. Without one, the session is on the game's queue.
void Headset::createQueue(ID3D12Device *device) {
    sessionQueue_.Reset();
    if (!ownQueue_) {
        return;
    }
    const D3D12_COMMAND_QUEUE_DESC direct{.Type = D3D12_COMMAND_LIST_TYPE_DIRECT,
                                          .Priority = D3D12_COMMAND_QUEUE_PRIORITY_NORMAL,
                                          .Flags = D3D12_COMMAND_QUEUE_FLAG_NONE,
                                          .NodeMask = 0};
    if (const HRESULT created = device->CreateCommandQueue(&direct, IID_PPV_ARGS(&sessionQueue_)); FAILED(created)) {
        sessionQueue_.Reset();
        log::info("headset: no queue of its own could be made (0x{:08x})", static_cast<unsigned int>(created));
    }
}

// The thread that hands the frames over, only for a session with a queue of its own: on the game's queue, what SteamVR
// put there with each frame held the game's work of the next one, some 10 ms in every third frame (the product owner's
// session of 2026-12-27).
void Headset::startHandingOver() {
    if (!sessionQueue_) {
        log::write(ownQueue_
                       ? "headset: the session is on the game's queue, and the game's thread hands the frames over"
                       : "headset: the session is on the game's queue, and the game's thread hands the frames "
                         "over (own_headset_queue = off)");
        return;
    }
    log::write(thread_.start() ? "headset: the session has a queue of its own, and a thread that hands the frames over"
                               : "headset: the session has a queue of its own; Windows gives no thread to hand the "
                                 "frames over, the game's does");
}

bool Headset::openWith(ID3D12Device *device, ID3D12CommandQueue *queue) {
    return createSession(device, sessionQueue_ ? sessionQueue_.Get() : queue) &&
           createSpace(XR_REFERENCE_SPACE_TYPE_LOCAL, room_) && createSpace(XR_REFERENCE_SPACE_TYPE_VIEW, head_) &&
           startCopier(device, queue) && findEyeSize() && findFormats();
}

bool Headset::startMarks(ID3D12CommandQueue *queue) {
    Microsoft::WRL::ComPtr<ID3D12Device> device;
    if (FAILED(queue->GetDevice(IID_PPV_ARGS(&device)))) {
        return false;
    }
    if (const HRESULT started = marks_.start(device.Get(), queue); FAILED(started)) {
        log::info("timing: no times of the graphics card (0x{:08x})", static_cast<unsigned int>(started));
        return false;
    }
    return true;
}

void Headset::measure(ID3D12CommandQueue *queue, Measuring how) {
    if (how != Measuring::nothing && !marks_.started()) {
        static_cast<void>(startMarks(queue));  // logs why not
    }
    marks_.sample(how == Measuring::sampled);
    marks_.pause(how == Measuring::nothing);
    timed_ = how == Measuring::every;
}

// The VR software has not answered for ten seconds, in a call on the frames' thread: what that call uses may never be
// destroyed. The instance neither, and OpenXR's loader gives no second one: VR is over until the game starts again.
void Headset::letGo() {
    log::write("headset: the VR software does not answer; the game goes on without it");
    for (Swapchain &eye : eyes_) {
        eye.letGo();
    }
    for (Swapchain &panel : panels_) {
        panel.letGo();
    }
    neverDestroy(head_);
    neverDestroy(room_);
    neverDestroy(session_);
    static_cast<void>(sessionQueue_.Detach());  // the VR software may still use it
    neverDestroy(runtime_.instance);
    if (ended_) {
        ended_->why = Ending::instanceLost;
    }
}

// The last frame is handed over, and the graphics card is done with the session's images, before they go.
void Headset::closeSession() {
    if (!thread_.stop()) {
        letGo();
    }
    running_ = false;
    ran_ = false;
    leaveBy_.reset();
    inFrame_ = false;
    waitedAhead_ = false;
    everLocated_ = false;
    period_ = {};
    periodMs_ = 0.0;
    copier_.wait();
    copier_ = {};
    eyes_ = {};
    panels_ = {};
    head_.reset();
    room_.reset();
    session_.reset();
    sessionQueue_.Reset();  // after the session, which was created with it
    lead_.reset();
    toTime_ = nullptr;
    getHiddenArea_ = nullptr;
    for (std::vector<ViewPoint> &area : hidden_) {
        area.clear();
    }
    hiddenVersion_++;
}

// Between two calls of the frame loop, so nothing is closed here: a frame may have begun.
void Headset::leave() {
    constexpr std::chrono::seconds kMostWait{2};  // for a runtime that never answers: a moment, not a game that hangs
    if (!session_ || leaveBy_) {
        return;
    }
    log::write("headset: the player leaves VR");
    // Only a session that runs can be asked to end (XR_ERROR_SESSION_NOT_RUNNING).
    const bool asked = running_ && check(xrRequestExitSession(session_.get()), "xrRequestExitSession");
    leaveBy_ = std::chrono::steady_clock::now() + (asked ? kMostWait : std::chrono::seconds{0});
}

// The session ends while the game goes on: the measuring too, which is the game's own queue's.
void Headset::end(Ending why) {
    ended_ = Ended{.why = why, .ran = ran_};
    closeSession();
}

void Headset::endAfterError() {
    if (!session_) {
        return;  // ended already, by the frame before
    }
    log::write("headset: the session ended after an error; the game goes on, flat");
    if (isInstanceLost(lastError_)) {
        end(Ending::instanceLost);
    } else {
        end(lastError_ == XR_ERROR_SESSION_LOST ? Ending::lost : Ending::failed);
    }
}

void Headset::stop() {
    closeSession();
    marks_.wait();
    marks_ = {};
    runtime_ = {};
}

// The runtime shows images from one graphics card only; asking for its requirements is also required before a session.
SessionResult Headset::checkGraphicsCard(ID3D12Device *device) {
    PFN_xrGetD3D12GraphicsRequirementsKHR getRequirements = nullptr;
    if (!check(xrGetInstanceProcAddr(runtime_.instance.get(), "xrGetD3D12GraphicsRequirementsKHR",
                                     reinterpret_cast<PFN_xrVoidFunction *>(&getRequirements)),
               "xrGetInstanceProcAddr")) {
        return SessionResult::failed;
    }
    XrGraphicsRequirementsD3D12KHR requirements{.type = XR_TYPE_GRAPHICS_REQUIREMENTS_D3D12_KHR,
                                                .next = nullptr,
                                                .adapterLuid = {},
                                                .minFeatureLevel = D3D_FEATURE_LEVEL_11_0};
    if (!check(getRequirements(runtime_.instance.get(), runtime_.system, &requirements),
               "xrGetD3D12GraphicsRequirementsKHR")) {
        return isInstanceLost(lastError_) ? SessionResult::instanceLost : SessionResult::failed;
    }
    const LUID game = device->GetAdapterLuid();
    const LUID wanted = requirements.adapterLuid;
    if (wanted.LowPart == 0 && wanted.HighPart == 0) {
        // SteamVR can leave it zero (found by ecke101 with SteamVR/OpenXR 2.18.4): xrCreateSession decides then.
        log::write("headset: the runtime does not say which graphics card it uses");
        return SessionResult::open;
    }
    if (game.LowPart != wanted.LowPart || game.HighPart != wanted.HighPart) {
        log::write("headset: it is connected to another graphics card than the one the game draws with");
        return SessionResult::otherCard;
    }
    return SessionResult::open;
}

bool Headset::findEyeSize() {
    constexpr XrViewConfigurationType kStereo = XR_VIEW_CONFIGURATION_TYPE_PRIMARY_STEREO;
    std::array<XrViewConfigurationView, 2> eyes{};
    eyes.fill({XR_TYPE_VIEW_CONFIGURATION_VIEW});
    std::uint32_t count = 0;
    if (!check(xrEnumerateViewConfigurationViews(runtime_.instance.get(), runtime_.system, kStereo,
                                                 static_cast<std::uint32_t>(eyes.size()), &count, eyes.data()),
               "xrEnumerateViewConfigurationViews")) {
        return false;
    }
    // One size for both: the game draws them one after the other into the same image.
    eyeSize_ = {.width = std::max(eyes[0].recommendedImageRectWidth, eyes[1].recommendedImageRectWidth),
                .height = std::max(eyes[0].recommendedImageRectHeight, eyes[1].recommendedImageRectHeight)};
    log::info("headset: {} x {} pixels per eye", eyeSize_.width, eyeSize_.height);
    return true;
}

// Once for a session: the formats of all its images are chosen among these.
bool Headset::findFormats() {
    std::uint32_t count = 0;
    if (!check(xrEnumerateSwapchainFormats(session_.get(), 0, &count, nullptr), "xrEnumerateSwapchainFormats")) {
        return false;
    }
    formats_.assign(count, 0);
    if (!check(xrEnumerateSwapchainFormats(session_.get(), count, &count, formats_.data()),
               "xrEnumerateSwapchainFormats")) {
        return false;
    }
    formats_.resize(std::min<std::size_t>(count, formats_.size()));
    return true;
}

bool Headset::createSession(ID3D12Device *device, ID3D12CommandQueue *queue) {
    XrGraphicsBindingD3D12KHR graphics{XR_TYPE_GRAPHICS_BINDING_D3D12_KHR};
    graphics.device = device;
    graphics.queue = queue;
    XrSessionCreateInfo info{XR_TYPE_SESSION_CREATE_INFO};
    info.next = &graphics;
    info.systemId = runtime_.system;
    XrSession session = XR_NULL_HANDLE;
    if (!check(xrCreateSession(runtime_.instance.get(), &info, &session), "xrCreateSession")) {
        return false;
    }
    session_.reset(session);
    if (runtime_.hiddenAreas) {
        findHiddenAreaFunction();
    }
    if (runtime_.clockTimes) {
        findClockFunction();
    }
    return true;
}

// For the time a frame was ahead of its display, in the frames' table.
void Headset::findClockFunction() {
    if (!check(xrGetInstanceProcAddr(runtime_.instance.get(), "xrConvertWin32PerformanceCounterToTimeKHR",
                                     reinterpret_cast<PFN_xrVoidFunction *>(&toTime_)),
               "xrGetInstanceProcAddr (the clock)")) {
        toTime_ = nullptr;
    }
}

bool Headset::startCopier(ID3D12Device *device, ID3D12CommandQueue *queue) {
    const HRESULT result = copier_.start(device, queue, sessionQueue_.Get());
    if (FAILED(result)) {
        log::info("headset: no Direct3D 12 command list (0x{:08x})", static_cast<unsigned int>(result));
    }
    return SUCCEEDED(result);
}

bool Headset::createSpace(XrReferenceSpaceType type, SpaceHandle &space) {
    const XrReferenceSpaceCreateInfo info{
        .type = XR_TYPE_REFERENCE_SPACE_CREATE_INFO,
        .next = nullptr,
        .referenceSpaceType = type,
        .poseInReferenceSpace = {.orientation = {0.0f, 0.0f, 0.0f, 1.0f}, .position = {}}};
    XrSpace created = XR_NULL_HANDLE;
    if (!check(xrCreateReferenceSpace(session_.get(), &info, &created), "xrCreateReferenceSpace")) {
        return false;
    }
    space.reset(created);
    return true;
}

void Headset::handleEvents() {
    XrEventDataBuffer event{XR_TYPE_EVENT_DATA_BUFFER};
    while (session_) {  // an event can end it
        const XrResult polled = xrPollEvent(runtime_.instance.get(), &event);
        if (polled == XR_ERROR_INSTANCE_LOST) {
            log::write("headset: the OpenXR runtime is gone; the game goes on, flat");
            end(Ending::instanceLost);
        }
        // What follows an event may begin or end the session: not while a frame is being handed over.
        if (polled != XR_SUCCESS || !settle()) {
            break;
        }
        if (event.type == XR_TYPE_EVENT_DATA_SESSION_STATE_CHANGED) {
            handleState(reinterpret_cast<const XrEventDataSessionStateChanged *>(&event)->state);
        } else if (event.type == XR_TYPE_EVENT_DATA_VISIBILITY_MASK_CHANGED_KHR) {
            fetchHiddenAreas();
        } else if (event.type == XR_TYPE_EVENT_DATA_INSTANCE_LOSS_PENDING) {
            log::write("headset: the OpenXR runtime is closing; the game goes on, flat");
            end(Ending::instanceLost);
        }
        event = {XR_TYPE_EVENT_DATA_BUFFER};
    }
    if (leaveBy_ && std::chrono::steady_clock::now() >= *leaveBy_) {
        log::write("headset: the session is closed without waiting for the VR software any longer");
        end(Ending::exiting);
    }
}

void Headset::handleState(XrSessionState sessionState) {
    log::info("headset: the session is {}", stateName(sessionState));
    switch (sessionState) {
        case XR_SESSION_STATE_READY: {
            const XrSessionBeginInfo info{.type = XR_TYPE_SESSION_BEGIN_INFO,
                                          .next = nullptr,
                                          .primaryViewConfigurationType = XR_VIEW_CONFIGURATION_TYPE_PRIMARY_STEREO};
            running_ = check(xrBeginSession(session_.get(), &info), "xrBeginSession");
            if (running_) {
                log::write("headset: showing the game");
                fetchHiddenAreas();
            }
            break;
        }
        case XR_SESSION_STATE_STOPPING:
            running_ = false;
            static_cast<void>(check(xrEndSession(session_.get()), "xrEndSession"));
            log::write("headset: paused");
            break;
        case XR_SESSION_STATE_EXITING:
            log::write(leaveBy_ ? "headset: the game has left VR"
                                : "headset: the VR software asked the game to leave VR; the game goes on, flat");
            end(Ending::exiting);
            break;
        case XR_SESSION_STATE_LOSS_PENDING:
            log::write("headset: the headset dropped out; the game goes on, flat");
            end(Ending::lost);
            break;
        default:
            break;
    }
}

}  // namespace dtvr::xr
