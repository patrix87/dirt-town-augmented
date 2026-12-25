// headset.cpp - starting and ending the OpenXR session, and following its state.
#include "xr/headset.h"
#include <algorithm>
#include <array>
#include <string_view>
#include <wrl/client.h>
#include "mod/log.h"
#include "dtvr_version.h"  // DTVR_PRODUCT_NAME, written by CMake

namespace dtvr::xr {

bool Headset::check(XrResult result, const char *call) const {
    if (XR_SUCCEEDED(result)) {
        return true;
    }
    std::array<char, XR_MAX_RESULT_STRING_SIZE> name{};
    if (!instance_ || XR_FAILED(xrResultToString(instance_.get(), result, name.data()))) {
        log::info("headset: {} failed (result {})", call, static_cast<int>(result));
    } else {
        log::info("headset: {} failed ({})", call, name.data());
    }
    return false;
}

bool Headset::start(ID3D12CommandQueue *queue) {
    Microsoft::WRL::ComPtr<ID3D12Device> device;
    if (FAILED(queue->GetDevice(IID_PPV_ARGS(&device)))) {
        log::write("headset: the game's queue has no device; the game stays flat");
        return false;
    }
    if (createInstance() && findSystem() && checkGraphicsCard(device.Get()) && createSession(device.Get(), queue) &&
        createSpace(XR_REFERENCE_SPACE_TYPE_LOCAL, room_) && createSpace(XR_REFERENCE_SPACE_TYPE_VIEW, head_) &&
        startCopier(device.Get(), queue) && findEyeSize()) {
        return true;
    }
    stop();
    log::write("headset: not connected; the game stays flat");
    return false;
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

void Headset::stop() {
    running_ = false;
    inFrame_ = false;
    waitedAhead_ = false;
    copier_.wait();
    copier_ = {};
    marks_.wait();
    marks_ = {};
    eyes_ = {};
    panels_ = {};
    head_.reset();
    room_.reset();
    session_.reset();
    instance_.reset();
    system_ = XR_NULL_SYSTEM_ID;
    getHiddenArea_ = nullptr;
    for (std::vector<ViewPoint> &area : hidden_) {
        area.clear();
    }
    hiddenVersion_++;
}

bool Headset::createInstance() {
    // The lenses' hidden area is asked for only where the runtime knows it.
    const bool hiddenAreas = runtimeOffers(XR_KHR_VISIBILITY_MASK_EXTENSION_NAME);
    const std::array<const char *, 2> extensions{XR_KHR_D3D12_ENABLE_EXTENSION_NAME,
                                                 XR_KHR_VISIBILITY_MASK_EXTENSION_NAME};
    // NOLINTNEXTLINE(bugprone-signed-bitwise): inside OpenXR's version macro
    constexpr XrVersion kOpenXr10 = XR_API_VERSION_1_0;  // every runtime has 1.0
    XrInstanceCreateInfo info{XR_TYPE_INSTANCE_CREATE_INFO};
    info.applicationInfo = {.applicationName = DTVR_PRODUCT_NAME,
                            .applicationVersion = 1,
                            .engineName = "Dirt Town",
                            .engineVersion = 1,
                            .apiVersion = kOpenXr10};
    info.enabledExtensionCount = hiddenAreas ? 2 : 1;
    info.enabledExtensionNames = extensions.data();
    XrInstance instance = XR_NULL_HANDLE;
    if (!check(xrCreateInstance(&info, &instance), "xrCreateInstance (is SteamVR or another OpenXR runtime set up?)")) {
        return false;
    }
    instance_.reset(instance);
    XrInstanceProperties runtime{XR_TYPE_INSTANCE_PROPERTIES};
    if (check(xrGetInstanceProperties(instance, &runtime), "xrGetInstanceProperties")) {
        log::info("headset: OpenXR runtime {} {}.{}.{}", runtime.runtimeName, XR_VERSION_MAJOR(runtime.runtimeVersion),
                  XR_VERSION_MINOR(runtime.runtimeVersion), XR_VERSION_PATCH(runtime.runtimeVersion));
        steamVr_ = std::string_view(runtime.runtimeName).starts_with("SteamVR");  // "SteamVR/OpenXR"
    }
    if (hiddenAreas) {
        findHiddenAreaFunction();
    } else {
        log::write("headset: the runtime does not tell the lenses' hidden area; all of each picture is drawn");
    }
    return true;
}

bool Headset::findSystem() {
    const XrSystemGetInfo info{
        .type = XR_TYPE_SYSTEM_GET_INFO, .next = nullptr, .formFactor = XR_FORM_FACTOR_HEAD_MOUNTED_DISPLAY};
    if (!check(xrGetSystem(instance_.get(), &info, &system_), "xrGetSystem (is the headset connected?)")) {
        return false;
    }
    XrSystemProperties properties{XR_TYPE_SYSTEM_PROPERTIES};
    if (check(xrGetSystemProperties(instance_.get(), system_, &properties), "xrGetSystemProperties")) {
        log::info("headset: {}", properties.systemName);
    }
    return true;
}

// The runtime shows images from one graphics card only; asking for its requirements is also required before a session.
bool Headset::checkGraphicsCard(ID3D12Device *device) {
    PFN_xrGetD3D12GraphicsRequirementsKHR getRequirements = nullptr;
    if (!check(xrGetInstanceProcAddr(instance_.get(), "xrGetD3D12GraphicsRequirementsKHR",
                                     reinterpret_cast<PFN_xrVoidFunction *>(&getRequirements)),
               "xrGetInstanceProcAddr")) {
        return false;
    }
    XrGraphicsRequirementsD3D12KHR requirements{.type = XR_TYPE_GRAPHICS_REQUIREMENTS_D3D12_KHR,
                                                .next = nullptr,
                                                .adapterLuid = {},
                                                .minFeatureLevel = D3D_FEATURE_LEVEL_11_0};
    if (!check(getRequirements(instance_.get(), system_, &requirements), "xrGetD3D12GraphicsRequirementsKHR")) {
        return false;
    }
    const LUID game = device->GetAdapterLuid();
    const LUID wanted = requirements.adapterLuid;
    if (wanted.LowPart == 0 && wanted.HighPart == 0) {
        // SteamVR can leave it zero (found by ecke101 with SteamVR/OpenXR 2.18.4): xrCreateSession decides then.
        log::write("headset: the runtime does not say which graphics card it uses");
        return true;
    }
    if (game.LowPart != wanted.LowPart || game.HighPart != wanted.HighPart) {
        log::write("headset: it is connected to another graphics card than the one the game draws with");
        return false;
    }
    return true;
}

bool Headset::findEyeSize() {
    constexpr XrViewConfigurationType kStereo = XR_VIEW_CONFIGURATION_TYPE_PRIMARY_STEREO;
    std::array<XrViewConfigurationView, 2> eyes{};
    eyes.fill({XR_TYPE_VIEW_CONFIGURATION_VIEW});
    std::uint32_t count = 0;
    if (!check(xrEnumerateViewConfigurationViews(instance_.get(), system_, kStereo,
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

bool Headset::createSession(ID3D12Device *device, ID3D12CommandQueue *queue) {
    XrGraphicsBindingD3D12KHR graphics{XR_TYPE_GRAPHICS_BINDING_D3D12_KHR};
    graphics.device = device;
    graphics.queue = queue;
    XrSessionCreateInfo info{XR_TYPE_SESSION_CREATE_INFO};
    info.next = &graphics;
    info.systemId = system_;
    XrSession session = XR_NULL_HANDLE;
    if (!check(xrCreateSession(instance_.get(), &info, &session), "xrCreateSession")) {
        return false;
    }
    session_.reset(session);
    return true;
}

bool Headset::startCopier(ID3D12Device *device, ID3D12CommandQueue *queue) {
    const HRESULT result = copier_.start(device, queue);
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
    while (instance_ && xrPollEvent(instance_.get(), &event) == XR_SUCCESS) {
        if (event.type == XR_TYPE_EVENT_DATA_SESSION_STATE_CHANGED) {
            handleState(reinterpret_cast<const XrEventDataSessionStateChanged *>(&event)->state);
        } else if (event.type == XR_TYPE_EVENT_DATA_VISIBILITY_MASK_CHANGED_KHR) {
            fetchHiddenAreas();
        } else if (event.type == XR_TYPE_EVENT_DATA_INSTANCE_LOSS_PENDING) {
            log::write("headset: the OpenXR runtime is closing; the game goes on, flat");
            stop();
        }
        event = {XR_TYPE_EVENT_DATA_BUFFER};
    }
}

void Headset::handleState(XrSessionState sessionState) {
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
        case XR_SESSION_STATE_LOSS_PENDING:
            log::write("headset: closed; the game goes on, flat");
            stop();
            break;
        default:
            break;
    }
}

}  // namespace dtvr::xr
