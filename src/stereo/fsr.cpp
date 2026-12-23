// fsr.cpp - AMD's FSR API: its DLLs loaded from the mod's folder, which FSR runs on the game's graphics device, one
// FSR context for each eye, and each frame's dispatch recorded into a command list of the mod's own.
#include "stereo/fsr.h"
#include <algorithm>
#include <atomic>
#include <cmath>
#include <format>
#include <string>
#include <vector>
#include <windows.h>
#include <dxgi1_4.h>
#include <api/include/dx12/ffx_api_dx12.h>
#include <api/include/ffx_api.h>
#include <upscalers/include/ffx_upscale.h>
#include "mod/log.h"

namespace dtvr::stereo {
namespace {

constexpr const wchar_t *kLoader = L"amd_fidelityfx_loader_dx12.dll";
constexpr const wchar_t *kUpscaler = L"amd_fidelityfx_upscaler_dx12.dll";

// AMD's warnings and errors about the calls, into the mod's log: a few, as one may come each frame. Any thread.
void logMessage(std::uint32_t /*type*/, const wchar_t *message) {
    static std::atomic<int> told = 0;  // AMD may call from its own threads
    constexpr int kMostTold = 20;
    if (message == nullptr || told.fetch_add(1) >= kMostTold) {
        return;
    }
    std::string line;
    for (const wchar_t *at = message; *at != L'\0'; at++) {
        line += *at < 0x80 ? static_cast<char>(*at) : '?';  // AMD's messages are ASCII
    }
    while (!line.empty() && (line.back() == '\n' || line.back() == '\r')) {
        line.pop_back();
    }
    log::info("fsr: {}", line);
}

// A texture as FSR is given it: in a state compute shaders read it in, or write it, with a typed format where SDL
// made it without one (SDL's textures that are written and read are typeless), as FSR makes its views of it with it.
FfxApiResource resourceOf(ID3D12Resource *texture, std::uint32_t state) {
    FfxApiResource resource = ffxApiGetResourceDX12(texture, state);
    switch (texture->GetDesc().Format) {
        case DXGI_FORMAT_R8G8B8A8_TYPELESS:
            resource.description.format = FFX_API_SURFACE_FORMAT_R8G8B8A8_UNORM;
            break;
        case DXGI_FORMAT_B8G8R8A8_TYPELESS:
            resource.description.format = FFX_API_SURFACE_FORMAT_B8G8R8A8_UNORM;
            break;
        case DXGI_FORMAT_R32_TYPELESS:
            resource.description.format = FFX_API_SURFACE_FORMAT_R32_FLOAT;
            break;
        default:
            break;
    }
    return resource;
}

// Whether the game draws on Windows' software graphics card (WARP), as on a computer without one, such as CI's: FSR
// would not be of use there.
bool isSoftware(ID3D12Device *device) {
    constexpr UINT kMicrosoft = 0x1414;  // PCI vendor ID of Windows' software graphics card
    Microsoft::WRL::ComPtr<IDXGIFactory4> factory;
    Microsoft::WRL::ComPtr<IDXGIAdapter1> adapter;
    DXGI_ADAPTER_DESC1 description{};
    return SUCCEEDED(CreateDXGIFactory1(IID_PPV_ARGS(&factory))) &&
           SUCCEEDED(factory->EnumAdapterByLuid(device->GetAdapterLuid(), IID_PPV_ARGS(&adapter))) &&
           SUCCEEDED(adapter->GetDesc1(&description)) &&
           ((description.Flags & static_cast<UINT>(DXGI_ADAPTER_FLAG_SOFTWARE)) != 0U ||
            description.VendorId == kMicrosoft);
}

template <class Function>
Function functionOf(void *address) {
    // NOLINTNEXTLINE(cppcoreguidelines-pro-type-reinterpret-cast): AMD's loader gives its functions by address
    return reinterpret_cast<Function>(address);
}

// The FSR versions this device can run, by AMD's names, the newest first: what the API takes without being told.
std::vector<std::string> versionsOf(PfnFfxQuery query, ID3D12Device *device) {
    std::uint64_t count = 0;
    ffxQueryDescGetVersions asked{};
    asked.header.type = FFX_API_QUERY_DESC_TYPE_GET_VERSIONS;
    asked.createDescType = FFX_API_CREATE_CONTEXT_DESC_TYPE_UPSCALE;
    asked.device = device;
    asked.outputCount = &count;
    if (query(nullptr, &asked.header) != FFX_API_RETURN_OK || count == 0) {
        return {};
    }
    std::vector<const char *> names(count, nullptr);
    asked.versionNames = names.data();
    if (query(nullptr, &asked.header) != FFX_API_RETURN_OK) {
        return {};
    }
    std::vector<std::string> versions;
    versions.reserve(names.size());
    for (std::uint64_t i = 0; i < count; i++) {
        versions.emplace_back(names[i] != nullptr ? names[i] : "?");
    }
    return versions;
}

}  // namespace

bool Fsr::start(ID3D12Device *device, const std::filesystem::path &folder) {
    if (isSoftware(device)) {
        log::write("fsr: not available: the game draws on Windows' software graphics card");
        return false;
    }
    std::error_code ignored;
    if (!std::filesystem::exists(folder / kLoader, ignored) || !std::filesystem::exists(folder / kUpscaler, ignored)) {
        log::info("fsr: not available: AMD's DLLs are not in {}", folder.string());
        return false;
    }
    // The upscaler first: the loader then takes the one already loaded, and no other of the same name.
    upscaler_ = LoadLibraryExW((folder / kUpscaler).c_str(), nullptr, LOAD_WITH_ALTERED_SEARCH_PATH);
    loader_ = LoadLibraryExW((folder / kLoader).c_str(), nullptr, LOAD_WITH_ALTERED_SEARCH_PATH);
    if (upscaler_ == nullptr || loader_ == nullptr) {
        log::info("fsr: not available: AMD's DLLs did not load (error {})", GetLastError());
        stop();
        return false;
    }
    const auto address = [this](const char *name) {
        // NOLINTNEXTLINE(cppcoreguidelines-pro-type-reinterpret-cast): a module's handle is its address
        return reinterpret_cast<void *>(GetProcAddress(static_cast<HMODULE>(loader_), name));
    };
    functions_ = {.create = address("ffxCreateContext"),
                  .destroy = address("ffxDestroyContext"),
                  .query = address("ffxQuery"),
                  .dispatch = address("ffxDispatch")};
    if (functions_.create == nullptr || functions_.destroy == nullptr || functions_.query == nullptr ||
        functions_.dispatch == nullptr) {
        log::write("fsr: not available: AMD's loader has not its functions");
        stop();
        return false;
    }
    const std::vector<std::string> versions = versionsOf(functionOf<PfnFfxQuery>(functions_.query), device);
    if (versions.empty()) {
        log::write("fsr: not available: AMD's FSR has no version for this graphics card");
        stop();
        return false;
    }
    std::string named;
    for (const std::string &version : versions) {
        named += (named.empty() ? "" : ", ") + version;
    }
    log::info("fsr: AMD FSR can run here: {}; the first is taken", named);
    device_ = device;
    return true;
}

// FSR for one eye's pictures of this size, enlarged or not. The picture is the game's finished one, 8 bits a colour
// in sRGB values, which FSR is told of (AMD's way for a picture after the tone mapping); the depth is reversed; the
// motion is of the size drawn and has no shift in it. No exposure: the picture's colours are as shown.
bool Fsr::create(std::size_t eye, const UpscalePicture &picture) {
    ffxCreateContextDescUpscaleVersion version{};
    version.header.type = FFX_API_CREATE_CONTEXT_DESC_TYPE_UPSCALE_VERSION;
    version.version = FFX_UPSCALER_VERSION;
    ffxCreateBackendDX12Desc backend{};
    backend.header.type = FFX_API_CREATE_CONTEXT_DESC_TYPE_BACKEND_DX12;
    backend.header.pNext = &version.header;
    backend.device = device_.Get();
    ffxCreateContextDescUpscale wanted{};
    wanted.header.type = FFX_API_CREATE_CONTEXT_DESC_TYPE_UPSCALE;
    wanted.header.pNext = &backend.header;
    wanted.flags = static_cast<std::uint32_t>(FFX_UPSCALE_ENABLE_DEPTH_INVERTED) |
                   static_cast<std::uint32_t>(FFX_UPSCALE_ENABLE_NON_LINEAR_COLORSPACE) |
                   (infinite_ ? static_cast<std::uint32_t>(FFX_UPSCALE_ENABLE_DEPTH_INFINITE) : 0U);
    wanted.maxRenderSize = {.width = picture.drawn.width, .height = picture.drawn.height};
    wanted.maxUpscaleSize = {.width = picture.shown.width, .height = picture.shown.height};
    wanted.fpMessage = logMessage;
    ffxContext context = nullptr;
    const ffxReturnCode_t result =
        functionOf<PfnFfxCreateContext>(functions_.create)(&context, &wanted.header, nullptr);
    if (result != FFX_API_RETURN_OK || context == nullptr) {
        log::info("fsr: no FSR for pictures of {} x {} shown at {} x {}: error {}", picture.drawn.width,
                  picture.drawn.height, picture.shown.width, picture.shown.height, result);
        return false;
    }
    contexts_.at(eye) = context;
    ffxQueryGetProviderVersion provider{};
    provider.header.type = FFX_API_QUERY_DESC_TYPE_GET_PROVIDER_VERSION;
    if (functionOf<PfnFfxQuery>(functions_.query)(&contexts_.at(eye), &provider.header) == FFX_API_RETURN_OK &&
        provider.versionName != nullptr) {
        version_ = provider.versionName;
    }
    return true;
}

bool Fsr::smooth(ID3D12GraphicsCommandList *list, std::size_t eye, const UpscalePicture &picture) {
    if (!device_ || eye >= contexts_.size()) {
        return false;
    }
    // A change of mode or of size comes after the frame smoothing waited for the graphics card (its prepare), so the
    // contexts can go. A change of the far plane alone does not, and FSR's resources could still be in use: the
    // contexts keep the depth's kind they were made with, and the far plane is given each frame (review of
    // 2026-12-23).
    const bool infinite = picture.farPlane <= 0.0;
    if (picture.mode != mode_ || picture.drawn != drawn_ || picture.shown != shown_) {
        releaseContexts();
        mode_ = picture.mode;
        drawn_ = picture.drawn;
        shown_ = picture.shown;
        infinite_ = infinite;
    }
    if (contexts_.at(eye) == nullptr && !create(eye, picture)) {
        return false;
    }
    constexpr double kFrameMs = 1000.0 / 90.0;  // when the eye has no picture before: one at 90 Hz
    constexpr float kFarthest = 1e6f;           // metres, for a depth without a far plane
    ffxDispatchDescUpscale call{};
    call.header.type = FFX_API_DISPATCH_DESC_TYPE_UPSCALE;
    call.commandList = list;
    call.color = resourceOf(picture.picture, FFX_API_RESOURCE_STATE_COMPUTE_READ);
    call.depth = resourceOf(picture.depth, FFX_API_RESOURCE_STATE_COMPUTE_READ);
    call.motionVectors = resourceOf(picture.motion, FFX_API_RESOURCE_STATE_COMPUTE_READ);
    call.output = resourceOf(picture.smoothed, FFX_API_RESOURCE_STATE_UNORDERED_ACCESS);
    // As the picture's content was moved, in pixels of the size drawn, x to the right and y down: AMD's jitter is the
    // shift its samples put into the projection, in pixels, with y negated there, the same as DLSS's.
    call.jitterOffset = {.x = static_cast<float>(picture.shift.x), .y = static_cast<float>(picture.shift.y)};
    call.motionVectorScale = {.x = 1.0f, .y = 1.0f};  // the motion is in pixels of the size drawn already
    call.renderSize = {.width = picture.drawn.width, .height = picture.drawn.height};
    call.upscaleSize = {.width = picture.shown.width, .height = picture.shown.height};
    call.enableSharpening = false;
    call.frameTimeDelta = static_cast<float>(picture.frameMs > 0.0 ? picture.frameMs : kFrameMs);
    call.preExposure = 1.0f;
    call.reset = picture.fresh;
    call.cameraNear = static_cast<float>(picture.nearPlane);
    call.cameraFar = infinite ? kFarthest : static_cast<float>(picture.farPlane);
    call.cameraFovAngleVertical = static_cast<float>(picture.fovUpright);
    call.viewSpaceToMetersFactor = 1.0f;
    call.flags = static_cast<std::uint32_t>(FFX_UPSCALE_FLAG_NON_LINEAR_COLOR_SRGB);
    const ffxReturnCode_t result = functionOf<PfnFfxDispatch>(functions_.dispatch)(&contexts_.at(eye), &call.header);
    if (result != FFX_API_RETURN_OK) {
        log::info("fsr: the picture of eye {} could not be smoothed: error {}", eye, result);
        return false;
    }
    return true;
}

std::uint64_t Fsr::memory() const {
    std::uint64_t bytes = 0;
    for (void *const &context : contexts_) {
        if (context == nullptr) {
            continue;
        }
        FfxApiEffectMemoryUsage usage{};
        ffxQueryDescUpscaleGetGPUMemoryUsage asked{};
        asked.header.type = FFX_API_QUERY_DESC_TYPE_UPSCALE_GPU_MEMORY_USAGE;
        asked.gpuMemoryUsageUpscaler = &usage;
        // NOLINTNEXTLINE(cppcoreguidelines-pro-type-const-cast): AMD's query takes the context it only reads
        if (functionOf<PfnFfxQuery>(functions_.query)(const_cast<void **>(&context), &asked.header) ==
            FFX_API_RETURN_OK) {
            bytes += usage.totalUsageInBytes;
        }
    }
    return bytes;
}

void Fsr::releaseContexts() {
    for (void *&context : contexts_) {
        if (context != nullptr) {
            functionOf<PfnFfxDestroyContext>(functions_.destroy)(&context, nullptr);
            context = nullptr;
        }
    }
}

void Fsr::stop() {
    if (functions_.destroy != nullptr) {
        releaseContexts();
    }
    functions_ = {};
    if (loader_ != nullptr) {
        FreeLibrary(static_cast<HMODULE>(loader_));
        loader_ = nullptr;
    }
    if (upscaler_ != nullptr) {
        FreeLibrary(static_cast<HMODULE>(upscaler_));
        upscaler_ = nullptr;
    }
    device_.Reset();
    drawn_ = {};
    shown_ = {};
    version_.clear();
}

}  // namespace dtvr::stereo
